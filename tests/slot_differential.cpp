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
using Live = bool(__attribute__((ms_abi)) *)(const void*,std::uint32_t);
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<char> code((std::istreambuf_iterator<char>(in)),{});
    if(code.size()!=0xf9)throw std::runtime_error("invalid oracle fixture");
    void* memory=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)throw std::runtime_error("mmap failed");
    std::memcpy(memory,code.data(),code.size());
    if(mprotect(memory,4096,PROT_READ|PROT_EXEC))throw std::runtime_error("mprotect failed");
    auto triangle_original=reinterpret_cast<Live>(memory);
    auto vertex_original=reinterpret_cast<Live>(static_cast<char*>(memory)+0x80);
    std::mt19937 random(0x3503);
    std::size_t comparisons=0;
    const std::int32_t refs[]={-2147483647-1,-1,0,1,2,0x7ffffffe,0x7fffffff};
    for(unsigned block_size:{1,2,3,7,16,127}) {
        std::vector<std::vector<VertexRecord>> vertices(4,std::vector<VertexRecord>(block_size));
        std::vector<std::vector<TriangleRecord>> triangles(4,std::vector<TriangleRecord>(block_size));
        std::vector<VertexBlock> vb;std::vector<TriangleBlock> tb;
        for(unsigned block=0;block<4;++block) {
            vb.push_back({vertices[block].data(),block_size,block_size});
            tb.push_back({triangles[block].data(),block_size,block_size});
            for(unsigned i=0;i<block_size;++i) {
                vertices[block][i].reference_count=refs[(block*block_size+i)%7];
                triangles[block][i].reference_count=refs[(block*block_size+i+3)%7];
            }
        }
        VertexStorageHeader mesh{};mesh.block_size=block_size;mesh.triangle_block_size=block_size;
        mesh.blocks=vb.data();mesh.triangle_blocks=tb.data();
        for(int last=-1;last<4;++last) {
            mesh.last_vertex_block=last;mesh.last_triangle_block=last;
            for(unsigned used=0;used<=block_size;++used) {
                if(last>=0){vb[last].used=used;tb[last].used=block_size-used;}
                for(std::uint32_t id=0;id<=4*block_size+2;++id) {
                    const char* raw=reinterpret_cast<const char*>(&mesh);
                    if(vertex_slot_is_live(mesh,id)!=vertex_original(raw+0xe0,id))throw std::runtime_error("vertex liveness differs");
                    if(triangle_slot_is_live(mesh,id)!=triangle_original(raw+0x148,id))throw std::runtime_error("triangle liveness differs");
                    comparisons+=2;
                }
            }
        }
        const char* raw=reinterpret_cast<const char*>(&mesh);
        for(std::uint32_t id:{0x7fffffffu,0x80000000u,0xffffffffu}) {
            if(vertex_slot_is_live(mesh,id)!=vertex_original(raw+0xe0,id) || triangle_slot_is_live(mesh,id)!=triangle_original(raw+0x148,id))
                throw std::runtime_error("large ID liveness differs");
            comparisons+=2;
        }
    }
    VertexStorageHeader empty{};empty.last_vertex_block=-1;empty.last_triangle_block=-1;
    const char* raw=reinterpret_cast<const char*>(&empty);
    if(vertex_slot_is_live(empty,0)!=vertex_original(raw+0xe0,0) || triangle_slot_is_live(empty,0)!=triangle_original(raw+0x148,0))
        throw std::runtime_error("empty pool differs");
    comparisons+=2;
    munmap(memory,4096);
    std::cout<<comparisons<<" original/native slot-liveness comparisons passed\n";
}
