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
template<class T> using Original = void(__attribute__((ms_abi)) *)(const VertexStorageHeader*, std::uint32_t, T*, T*);
template<class T> void compare(Original<T> original, const VertexStorageHeader& header, std::uint32_t id, bool normal) {
    T op[3]{}, on[3]{}, np[3]{}, nn[3]{};
    original(&header,id,op,normal?on:nullptr);
    read_vertex(header,id,np,normal?nn:nullptr);
    if (std::memcmp(op,np,sizeof(op)) || (normal && std::memcmp(on,nn,sizeof(on))))
        throw std::runtime_error("original/native accessor mismatch at id "+std::to_string(id));
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<char> code((std::istreambuf_iterator<char>(in)),{});
    if(code.size()!=0xdb)throw std::runtime_error("invalid oracle fixture size");
    void* memory=mmap(nullptr,4096,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)throw std::runtime_error("mmap failed");
    std::memcpy(memory,code.data(),code.size());
    if(mprotect(memory,4096,PROT_READ|PROT_EXEC))throw std::runtime_error("mprotect failed");
    auto original_float=reinterpret_cast<Original<float>>(memory);
    auto original_double=reinterpret_cast<Original<double>>(static_cast<char*>(memory)+0x60);
    std::mt19937 random(0x35);
    std::size_t comparisons=0;
    for(unsigned block_size : {1,2,3,7,16,127,1024}) {
        std::vector<std::vector<VertexRecord>> storage(4,std::vector<VertexRecord>(block_size));
        std::vector<VertexBlock> blocks;
        for(auto& block:storage) {
            blocks.push_back({block.data(),{}});
            for(auto& record:block) {
                for(auto* field : {&record.position,&record.normal})
                    for(float& f:*field) {
                        // Include finite, subnormal, signed zero, infinity and NaN bit patterns.
                        auto bits=static_cast<std::uint32_t>(random());
                        std::memcpy(&f,&bits,sizeof(f));
                    }
            }
        }
        // Explicit edge values in addition to randomized raw floating-point bits.
        const std::uint32_t edges[]={0,0x80000000,1,0x007fffff,0x7f800000,0xff800000,0x7fc12345,0x7f812345};
        for(unsigned k=0;k<8 && k<block_size*4;++k)
            std::memcpy(&storage[k/block_size][k%block_size].position[0],&edges[k],4);
        VertexStorageHeader header{};header.block_size=block_size;header.blocks=blocks.data();
        for(std::uint32_t id=0;id<block_size*4;++id)
            for(bool normal:{false,true}) {
                compare(original_float,header,id,normal);
                compare(original_double,header,id,normal);
                comparisons+=2;
            }
    }
    munmap(memory,4096);
    std::cout<<comparisons<<" original/native vertex accessor comparisons passed\n";
}
