#include "original_image.hpp"
#include "mesh.hpp"
#include <iostream>
#include <functional>
#include <cmath>
using namespace meshmixer::recovered;
template<class T> T read(const void* p){T value;std::memcpy(&value,p,sizeof(value));return value;}
std::vector<std::uint32_t> incidents(const VertexAdjacency& adj,bool edge) {
    auto count=edge?adj.edge_count:adj.triangle_count;
    auto& ids=edge?adj.edges:adj.triangles;
    std::vector<std::uint32_t> result(ids.begin(),ids.begin()+std::min(count,7u));
    auto* node=edge?adj.edge_overflow:adj.triangle_overflow;
    for(unsigned i=7;i<count;++i){if(!node)throw std::runtime_error("short adjacency list");result.push_back(node->id);node=node->next;}
    if(node)throw std::runtime_error("long adjacency list");return result;
}
using RawNode=const char*;
void visit_tree(const char* object,const std::function<void(RawNode)>& visit) {
    auto head=read<RawNode>(object);auto root=read<RawNode>(head+8);
    auto count=read<std::uint64_t>(object+8);std::size_t visited=0;
    std::function<void(RawNode)> walk=[&](RawNode node){
        if(static_cast<unsigned char>(node[25]))return;
        if(++visited>count)throw std::runtime_error("invalid original tree");
        walk(read<RawNode>(node));visit(node);walk(read<RawNode>(node+16));
    };
    walk(root);if(visited!=count)throw std::runtime_error("original tree size differs");
}
struct Fixture {
    alignas(16) std::array<std::byte,0x208> raw{};
    Mesh native;
    using AddVertex=std::uint32_t(__attribute__((ms_abi)) *)(void*,const float*,const float*);
    using AddTriangle=std::uint32_t(__attribute__((ms_abi)) *)(void*,std::uint32_t,std::uint32_t,std::uint32_t);
    AddVertex add_vertex;AddTriangle add_triangle;
    using ProblemCount=std::uint32_t(__attribute__((ms_abi)) *)(const void*);
    using GatherLoops=void(__attribute__((ms_abi)) *)(const void*,void*);
    using SplitLoops=void(__attribute__((ms_abi)) *)(const void*,void*,void*);
    ProblemCount problem_count;GatherLoops gather_loops;SplitLoops split_loops;
    std::size_t& comparisons;
    Fixture(original_test::Image& image,unsigned block,std::size_t& count)
      :native(block?block:910,block?block:2340,block?block:3276),comparisons(count) {
        using Construct=void*(__attribute__((ms_abi)) *)(void*);
        image.function<Construct>(0x5bd8d0)(raw.data());
        add_vertex=image.function<AddVertex>(0x5c0210);add_triangle=image.function<AddTriangle>(0x5c0120);
        problem_count=image.function<ProblemCount>(0x5b1550);gather_loops=image.function<GatherLoops>(0x5e5040);
        split_loops=image.function<SplitLoops>(0x7019a0);
        if(block){pool<VertexRecord>(0xe0).block_size=block;pool<TriangleRecord>(0x148).block_size=block;pool<EdgeRecord>(0x1a0).block_size=block;}
    }
    void check_split(const std::vector<std::vector<std::uint32_t>>& walks) {
        struct Vector {std::uint32_t* begin;std::uint32_t* end;std::uint32_t* capacity;};
        struct Output {Vector* begin=nullptr;Vector* end=nullptr;Vector* capacity=nullptr;} input,output;
        input.begin=static_cast<Vector*>(original_test::allocate(walks.size()*sizeof(Vector)));
        input.end=input.capacity=input.begin+walks.size();
        for(std::size_t i=0;i<walks.size();++i) {
            auto* data=static_cast<std::uint32_t*>(original_test::allocate(walks[i].size()*4));
            std::memcpy(data,walks[i].data(),walks[i].size()*4);
            input.begin[i]={data,data+walks[i].size(),data+walks[i].size()};
        }
        split_loops(raw.data(),&input,&output);
        std::vector<std::vector<std::uint32_t>> original;
        for(auto* p=output.begin;p!=output.end;++p)original.emplace_back(p->begin,p->end);
        auto rebuilt=native.split_boundary_loops(walks);
        if(original!=rebuilt) {
            for(auto& loop:original){std::cerr<<"original split:";for(auto id:loop)std::cerr<<" "<<id;std::cerr<<"\n";}
            for(auto& loop:rebuilt){std::cerr<<"native split:";for(auto id:loop)std::cerr<<" "<<id;std::cerr<<"\n";}
            throw std::runtime_error("explicit repeated-vertex split differs");
        }
    }
    template<class Record> PoolState<Record>& pool(std::size_t offset){return *reinterpret_cast<PoolState<Record>*>(raw.data()+offset);}
    template<class Record> const Record& record(const PoolState<Record>& state,unsigned id) {
        return state.begin[id/state.block_size].records[id%state.block_size];
    }
    void vertex(float x,float y,float z,bool custom=false) {
        float p[]={x,y,z},n[]={x+0.5f,y-0.25f,z+0.75f};
        if(add_vertex(raw.data(),p,custom?n:nullptr)!=native.append_vertex(p,custom?n:nullptr))throw std::runtime_error("vertex insertion ID differs");
        compare();
    }
    void triangle(unsigned a,unsigned b,unsigned c) {
        if(add_triangle(raw.data(),a,b,c)!=native.append_triangle(a,b,c))throw std::runtime_error("triangle insertion ID differs");
        compare();
    }
    template<class Record> void compare_pool(const PoolState<Record>& original,const PoolState<Record>& native) {
        if(original.block_size!=native.block_size || original.last_block!=native.last_block || original.live_count!=native.live_count || original.free_head!=native.free_head)
            throw std::runtime_error("mesh pool metadata differs");
        if(original.last_block>=0) {
            auto count=original.end-original.begin;
            if(count!=native.end-native.begin)throw std::runtime_error("mesh block count differs");
            for(std::ptrdiff_t i=0;i<count;++i)
                if(original.begin[i].used!=native.begin[i].used || original.begin[i].capacity!=native.begin[i].capacity)
                    throw std::runtime_error("mesh block state differs");
        }
    }
    void compare() {
        auto& vp=pool<VertexRecord>(0xe0);auto& tp=pool<TriangleRecord>(0x148);auto& ep=pool<EdgeRecord>(0x1a0);
        compare_pool(vp,native.vertex_pool().state());compare_pool(tp,native.triangle_pool().state());compare_pool(ep,native.edge_pool().state());
        if(vp.live_count!=native.vertex_pool().state().live_count || tp.live_count!=native.triangle_pool().state().live_count || ep.live_count!=native.edge_pool().state().live_count)
            throw std::runtime_error("mesh counts differ");
        auto original_view=read<VertexStorageHeader>(raw.data());auto native_view=native.view();
        if(vertex_storage_extent(original_view)!=vertex_storage_extent(native_view) || triangle_storage_extent(original_view)!=triangle_storage_extent(native_view))
            throw std::runtime_error("mesh extents differ");
        for(unsigned i=0;i<vp.live_count;++i) {
            auto& original=record(vp,i);auto& rebuilt=native.vertex_pool().record(i);
            if(original.reference_count!=rebuilt.reference_count || std::memcmp(original.position.data(),rebuilt.position.data(),24) || std::memcmp(original.auxiliary.data(),rebuilt.auxiliary.data(),16) || original.flags!=rebuilt.flags)
                {
                    std::cerr<<"vertex="<<i<<" count="<<vp.live_count<<" original auxiliary:";
                    for(auto x:original.auxiliary)std::cerr<<" "<<std::hex<<read<std::uint32_t>(&x);
                    std::cerr<<" native auxiliary:";for(auto x:rebuilt.auxiliary)std::cerr<<" "<<std::hex<<read<std::uint32_t>(&x);std::cerr<<std::dec<<"\n";
                    throw std::runtime_error("inserted vertex differs");
                }
            if(incidents(*original.adjacency,false)!=incidents(*rebuilt.adjacency,false) || incidents(*original.adjacency,true)!=incidents(*rebuilt.adjacency,true))
                throw std::runtime_error("vertex adjacency differs");
        }
        for(unsigned i=0;i<tp.live_count;++i)
            if(std::memcmp(&record(tp,i),&native.triangle_pool().record(i),sizeof(TriangleRecord)))throw std::runtime_error("inserted triangle differs");
        for(unsigned i=0;i<ep.live_count;++i)
            if(std::memcmp(&record(ep,i),&native.edge_pool().record(i),sizeof(EdgeRecord)))throw std::runtime_error("inserted edge differs");
        std::set<std::uint32_t> simple;
        visit_tree(reinterpret_cast<const char*>(raw.data())+0x1e8,[&](RawNode node){simple.insert(read<std::uint32_t>(node+28));});
        if(simple!=native.nonmanifold_edges()) {
            std::cerr<<"triangles="<<tp.live_count<<" block="<<vp.block_size<<" original set:";
            for(auto x:simple)std::cerr<<" "<<x;
            std::cerr<<" native set:";for(auto x:native.nonmanifold_edges())std::cerr<<" "<<x;std::cerr<<"\n";
            throw std::runtime_error("nonmanifold edge set differs");
        }
        std::map<std::uint32_t,std::vector<std::uint32_t>> extras;
        visit_tree(reinterpret_cast<const char*>(raw.data())+0x1f8,[&](RawNode node){
            auto key=read<std::uint32_t>(node+32);
            auto begin=read<const std::uint32_t*>(node+40),end=read<const std::uint32_t*>(node+48);
            extras[key]=std::vector<std::uint32_t>(begin,end);
        });
        if(extras!=native.extra_edge_triangles())throw std::runtime_error("nonmanifold edge triangles differ");
        if(tp.live_count<=40 || tp.live_count%100==0) {
            if(problem_count(raw.data())!=native.import_problem_edge_count())throw std::runtime_error("import problem edge count differs");
            struct Vector {std::uint32_t* begin;std::uint32_t* end;std::uint32_t* capacity;};
            struct Output {Vector* begin=nullptr;Vector* end=nullptr;Vector* capacity=nullptr;} output;
            gather_loops(raw.data(),&output);
            std::vector<std::vector<std::uint32_t>> original_loops;
            for(auto* p=output.begin;p!=output.end;++p)original_loops.emplace_back(p->begin,p->end);
            auto native_loops=native.boundary_loops();
            if(original_loops!=native_loops) {
                std::cerr<<"boundary mismatch at "<<tp.live_count<<" triangles\n";
                for(auto& loop:original_loops){std::cerr<<"original:";for(auto v:loop)std::cerr<<" "<<v;std::cerr<<"\n";}
                for(auto& loop:native_loops){std::cerr<<"native:";for(auto v:loop)std::cerr<<" "<<v;std::cerr<<"\n";}
                throw std::runtime_error("boundary loops differ");
            }
            Output split;
            split_loops(raw.data(),&output,&split);
            std::vector<std::vector<std::uint32_t>> original_split;
            for(auto* p=split.begin;p!=split.end;++p)original_split.emplace_back(p->begin,p->end);
            if(original_split!=native.split_boundary_loops(native_loops))
                throw std::runtime_error("split boundary loops differ");
        }
        ++comparisons;
    }
};
int main(int argc,char** argv) {
    if(argc!=2)return 2;original_test::Image image(argv[1]);std::size_t comparisons=0;
    for(unsigned block:{1,3,7,0}) {
        Fixture tetra(image,block,comparisons);
        tetra.vertex(0,0,0);tetra.vertex(1,0,0,true);tetra.vertex(0,1,0);tetra.vertex(0,0,1,true);
        tetra.triangle(0,1,2);tetra.triangle(0,3,1);tetra.triangle(1,3,2);tetra.triangle(0,2,3);
        tetra.check_split({{0,1,2},{2,1,0},{0,1,2,0,3,1,0,2,3}});
        tetra.check_split({{0,1,2,0,3,2},{1,2,3,1,0,3},{3,2,0,1}});
        Fixture fan(image,block,comparisons);fan.vertex(0,0,0);
        for(unsigned i=0;i<32;++i)fan.vertex(std::cos(i*0.2f),std::sin(i*0.2f),0,i%2);
        for(unsigned i=0;i<32;++i)fan.triangle(0,i+1,(i+1)%32+1);
        Fixture nonmanifold(image,block,comparisons);nonmanifold.vertex(0,0,0);nonmanifold.vertex(1,0,0);
        for(unsigned i=0;i<20;++i){nonmanifold.vertex(0,1,i);nonmanifold.triangle(i%2?1:0,i%2?0:1,i+2);}
        nonmanifold.triangle(0,1,2);nonmanifold.triangle(2,1,0);
    }
    Fixture grid(image,0,comparisons);constexpr unsigned side=40;
    // Batch initial vertices, but compare every insertion as with other fixtures.
    for(unsigned y=0;y<=side;++y)for(unsigned x=0;x<=side;++x)grid.vertex(x,y,0);
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){unsigned a=y*(side+1)+x;grid.triangle(a,a+1,a+side+2);grid.triangle(a,a+side+2,a+side+1);}
    std::cout<<comparisons<<" original/native mesh insertion snapshots matched, including adjacency overflow and nonmanifold edges\n";
}
