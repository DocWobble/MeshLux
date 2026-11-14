#include "original_image.hpp"
#include "record_pool.hpp"
#include <array>
#include <iostream>
#include <random>
using namespace meshmixer::recovered;
template<class Record> using Allocate=std::uint64_t(__attribute__((ms_abi)) *)(PoolState<Record>*,const void*);
template<class Record> void run(original_test::Image& image,std::size_t address,std::size_t& comparisons) {
    auto original=image.function<Allocate<Record>>(address);
    std::mt19937 random(0x3504+sizeof(Record));
    for(unsigned block_size:{1,2,3,7,16,127}) {
        RecordPool<Record> native(block_size);
        PoolState<Record> reference;reference.block_size=block_size;
        auto refrecord=[&](unsigned id)->Record& {return const_cast<Record*>(reference.begin[id/block_size].records)[id%block_size];};
        auto compare=[&] {
            const auto& n=native.state();
            if(n.last_block!=reference.last_block || n.live_count!=reference.live_count || n.free_head!=reference.free_head)
                throw std::runtime_error("pool header differs");
            if(n.end-n.begin!=reference.end-reference.begin || n.capacity-n.begin!=reference.capacity-reference.begin)
                throw std::runtime_error("pool descriptor vector differs");
            for(unsigned block=0;block<static_cast<unsigned>(n.end-n.begin);++block)
                if(n.begin[block].used!=reference.begin[block].used || n.begin[block].capacity!=reference.begin[block].capacity)
                    throw std::runtime_error("pool block metadata differs");
            for(unsigned id=0;id<native.extent();++id) {
                const auto& a=native.record(id);const auto& b=refrecord(id);
                if(a.reference_count!=b.reference_count || std::memcmp(reinterpret_cast<const char*>(&a)+RecordPool<Record>::payload_offset,
                    reinterpret_cast<const char*>(&b)+RecordPool<Record>::payload_offset,RecordPool<Record>::payload_size))
                    throw std::runtime_error("pool record differs");
            }
            ++comparisons;
        };
        std::array<unsigned char,RecordPool<Record>::payload_size> payload{};
        auto allocate=[&] {
            for(auto& c:payload)c=random();
            auto expected=original(&reference,payload.data());auto actual=native.allocate(payload.data());
            if constexpr(std::is_same_v<Record,VertexRecord>)expected=static_cast<std::uint32_t>(expected);
            if(expected!=actual)throw std::runtime_error("allocated ID differs");
            compare();++comparisons;
        };
        for(unsigned i=0;i<block_size*5+9;++i)allocate();
        // Establish matching valid free-list fixtures; deletion itself is not
        // under test. Negative reference counts encode complement(next ID).
        for(unsigned round=0;round<5;++round) {
            std::vector<unsigned> free;
            for(unsigned id=round%3;id<native.extent();id+=3)free.push_back(id);
            for(unsigned id:free) {
                auto& n=native.state();
                auto encoded=~n.free_head;
                std::memcpy(&native.record(id).reference_count,&encoded,4);
                std::memcpy(&refrecord(id).reference_count,&encoded,4);
                n.free_head=id;reference.free_head=id;--n.live_count;--reference.live_count;
            }
            compare();
            for(unsigned i=0;i<free.size()+3;++i)allocate();
        }
    }
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    original_test::Image image(argv[1]);std::size_t comparisons=0;
    run<VertexRecord>(image,0x5d89c0,comparisons);
    run<TriangleRecord>(image,0x5d8870,comparisons);
    run<EdgeRecord>(image,0x5d8730,comparisons);
    std::cout<<comparisons<<" original/native pool allocation state comparisons passed\n";
}
