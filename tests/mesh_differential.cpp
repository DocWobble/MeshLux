#include "vertex_access.hpp"
#include <sys/mman.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#include <random>
#include <cstring>
#include <stdexcept>
using namespace meshmixer::recovered;
using Extent = std::uint64_t(__attribute__((ms_abi)) *)(const VertexStorageHeader*);
using Pointer = const std::uint32_t*(__attribute__((ms_abi)) *)(const VertexStorageHeader*,std::uint32_t);
using Copy = void(__attribute__((ms_abi)) *)(const VertexStorageHeader*,std::uint32_t,std::uint32_t*);
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<char> code((std::istreambuf_iterator<char>(in)),{});
    if(code.size()!=0xc4)throw std::runtime_error("invalid oracle fixture");
    void* memory=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)throw std::runtime_error("mmap failed");
    std::memcpy(memory,code.data(),code.size());
    if(mprotect(memory,4096,PROT_READ|PROT_EXEC))throw std::runtime_error("mprotect failed");
    auto ptr=static_cast<char*>(memory);
    auto original_tri_extent=reinterpret_cast<Extent>(ptr);
    auto original_vertex_extent=reinterpret_cast<Extent>(ptr+0x30);
    auto original_triangle_pointer=reinterpret_cast<Pointer>(ptr+0x60);
    auto original_triangle_copy=reinterpret_cast<Copy>(ptr+0x90);
    std::mt19937 random(0x3502);
    std::size_t comparisons=0;
    for(unsigned block_size:{1,2,3,7,16,127,1024}) {
        std::vector<std::vector<TriangleRecord>> storage(4,std::vector<TriangleRecord>(block_size));
        std::vector<TriangleBlock> blocks;
        for(auto& block:storage) {
            blocks.push_back({block.data(),block_size,block_size});
            for(auto& record:block)for(auto& id:record.vertices)id=random();
        }
        VertexStorageHeader mesh{};mesh.triangle_block_size=block_size;mesh.triangle_blocks=blocks.data();
        for(std::uint32_t id=0;id<4*block_size;++id) {
            if(triangle_vertices(mesh,id)!=original_triangle_pointer(&mesh,id))
                throw std::runtime_error("triangle pointer differs");
            std::uint32_t original[3],native[3];
            original_triangle_copy(&mesh,id,original);read_triangle(mesh,id,native);
            if(std::memcmp(original,native,sizeof(native)))throw std::runtime_error("triangle vertices differ");
            comparisons+=2;
        }
    }
    // Check independent vertex/triangle fields, empty sentinel, partial blocks,
    // 32-bit prefix multiplication and 64-bit addition using raw metadata.
    VertexBlock vb[4]{};TriangleBlock tb[4]{};
    VertexStorageHeader mesh{};mesh.blocks=vb;mesh.triangle_blocks=tb;
    for(unsigned test=0;test<10000;++test) {
        mesh.block_size=random();mesh.triangle_block_size=random();
        mesh.last_vertex_block=static_cast<int>(random()%5)-1;
        mesh.last_triangle_block=static_cast<int>(random()%5)-1;
        for(unsigned i=0;i<4;++i) {
            vb[i].used=(static_cast<std::uint64_t>(random())<<32)|random();
            tb[i].used=(static_cast<std::uint64_t>(random())<<32)|random();
        }
        if(vertex_storage_extent(mesh)!=original_vertex_extent(&mesh))throw std::runtime_error("vertex extent differs");
        if(triangle_storage_extent(mesh)!=original_tri_extent(&mesh))throw std::runtime_error("triangle extent differs");
        comparisons+=2;
    }
    mesh.last_vertex_block=-1;mesh.last_triangle_block=-1;mesh.blocks=nullptr;mesh.triangle_blocks=nullptr;
    if(vertex_storage_extent(mesh)!=original_vertex_extent(&mesh) || triangle_storage_extent(mesh)!=original_tri_extent(&mesh))
        throw std::runtime_error("empty extent differs");
    comparisons+=2;
    munmap(memory,4096);
    std::cout<<comparisons<<" original/native triangle and storage metadata comparisons passed\n";
}
