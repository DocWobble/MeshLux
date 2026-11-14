#pragma once
#include "stl_input_adapter.hpp"
#include "stl.hpp"
#include <filesystem>
#include <iostream>
#include <sstream>
using namespace meshmixer::recovered;
inline std::vector<const char*> reference_read(original_test::Image& image,const std::vector<unsigned char>& bytes,std::uint32_t strategy=0) {
    original_test::stl_input::install(image,bytes);
    alignas(16) std::array<std::byte,0xc0> context{};
    std::uint64_t wide=7,narrow=15;
    std::memcpy(context.data()+0x20,&wide,8);std::memcpy(context.data()+0x40,&wide,8);std::memcpy(context.data()+0x60,&narrow,8);
    std::memcpy(context.data()+0xac,&strategy,4);
    double tolerance=static_cast<double>(1e-6f);std::memcpy(context.data()+0xb0,&tolerance,8);
    using Read=void(__attribute__((ms_abi)) *)(void*);
    image.function<Read>(0x5a4500)(context.data());
    const char* begin;const char* end;std::memcpy(&begin,context.data()+0x90,8);std::memcpy(&end,context.data()+0x98,8);
    std::vector<const char*> meshes;
    for(auto* p=begin;p!=end;p+=48) {
        const char* surface;std::memcpy(&surface,p+32,8);
        const char* mesh;std::memcpy(&mesh,surface+0x38,8);meshes.push_back(mesh);
    }
    return meshes;
}
inline std::vector<unsigned char> reference_export(original_test::Image& image,const std::vector<const char*>& meshes) {
    struct Object{std::array<std::byte,40> name{};const char* mesh;};static_assert(sizeof(Object)==48);
    std::vector<Object> objects;for(auto* mesh:meshes)objects.push_back({{},mesh});
    alignas(16) std::array<std::byte,0xc0> context{};std::uint64_t capacity=15;std::memcpy(context.data()+0x60,&capacity,8);
    auto* begin=objects.data();auto* end=objects.empty()?begin:begin+objects.size();
    std::memcpy(context.data()+0x90,&begin,8);std::memcpy(context.data()+0x98,&end,8);std::memcpy(context.data()+0xa0,&end,8);
    original_test::stl_stream::output.clear();using Write=void(__attribute__((ms_abi)) *)(void*);
    image.function<Write>(0x5ac6a0)(context.data());return original_test::stl_stream::output;
}
inline std::vector<std::uint32_t> incidents(const VertexAdjacency& adj,bool edge) {
    auto count=edge?adj.edge_count:adj.triangle_count;auto& ids=edge?adj.edges:adj.triangles;
    std::vector<std::uint32_t> result(ids.begin(),ids.begin()+std::min(count,7u));auto* node=edge?adj.edge_overflow:adj.triangle_overflow;
    for(unsigned i=7;i<count;++i){if(!node)throw std::runtime_error("short imported adjacency");result.push_back(node->id);node=node->next;}
    if(node)throw std::runtime_error("long imported adjacency");return result;
}
inline void compare_mesh(const char* original,const Mesh& native) {
    const auto& view=*reinterpret_cast<const VertexStorageHeader*>(original);auto n=native.view();
    if(vertex_storage_extent(view)!=vertex_storage_extent(n) || triangle_storage_extent(view)!=triangle_storage_extent(n))throw std::runtime_error("imported extent differs");
    for(unsigned i=0;i<vertex_storage_extent(view);++i) {
        const auto& a=view.blocks[i/view.block_size].records[i%view.block_size];const auto& b=native.vertex_pool().record(i);
        if(a.reference_count!=b.reference_count || std::memcmp(a.position.data(),b.position.data(),24) || std::memcmp(a.auxiliary.data(),b.auxiliary.data(),16) || a.flags!=b.flags)
            throw std::runtime_error("imported vertex differs at "+std::to_string(i));
        if(incidents(*a.adjacency,false)!=incidents(*b.adjacency,false) || incidents(*a.adjacency,true)!=incidents(*b.adjacency,true))throw std::runtime_error("imported adjacency differs");
    }
    for(unsigned i=0;i<triangle_storage_extent(view);++i) {
        const auto& a=view.triangle_blocks[i/view.triangle_block_size].records[i%view.triangle_block_size];const auto& b=native.triangle_pool().record(i);
        if(std::memcmp(&a,&b,sizeof(a)))throw std::runtime_error("imported triangle differs");
    }
    const auto& edges=*reinterpret_cast<const PoolState<EdgeRecord>*>(original+0x1a0);
    if(edges.live_count!=native.edge_pool().state().live_count)throw std::runtime_error("imported edge count differs");
    for(unsigned i=0;i<edges.live_count;++i)if(std::memcmp(&edges.begin[i/edges.block_size].records[i%edges.block_size],&native.edge_pool().record(i),sizeof(EdgeRecord)))throw std::runtime_error("imported edge differs");
}
