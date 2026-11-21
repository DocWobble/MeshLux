#pragma once
// Test-only PE image adapter. Does not execute startup, TLS callbacks or DLLs.
#include <sys/mman.h>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include <unordered_set>
namespace original_test {
inline std::unordered_set<void*> allocations;
inline void* __attribute__((ms_abi)) allocate(std::size_t n) {
    void* p=std::malloc(n?n:1);
    if(!p)std::abort();
    allocations.insert(p);return p;
}
inline void __attribute__((ms_abi)) release(void* p) {
    if(p){if(!allocations.erase(p)){std::fprintf(stderr,"untracked original free %p\n",p);std::abort();}std::free(p);}
}
inline void* __attribute__((ms_abi)) copy(void* d,const void* s,std::size_t n){return std::memcpy(d,s,n);}
inline void* __attribute__((ms_abi)) move(void* d,const void* s,std::size_t n){return std::memmove(d,s,n);}
inline void* __attribute__((ms_abi)) fill(void* d,int value,std::size_t n){return std::memset(d,value,n);}
[[noreturn]] inline void __attribute__((ms_abi)) unsupported() {
    std::fprintf(stderr,"unsupported original import from %p\n",__builtin_return_address(0));std::abort();
}
class Image {
    void* image_=nullptr;std::size_t size_=0;
    std::vector<std::pair<std::string,std::uintptr_t>> imports_;
public:
    explicit Image(const std::string& directory) {
        std::ifstream input(directory+"/image.bin",std::ios::binary);
        std::vector<char> data((std::istreambuf_iterator<char>(input)),{});
        std::ifstream layout(directory+"/layout.txt");
        std::uintptr_t base;layout>>std::hex>>base>>size_;
        if(!layout || data.size()!=size_)throw std::runtime_error("invalid PE oracle fixture");
        image_=mmap(reinterpret_cast<void*>(base),size_,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
        if(image_==MAP_FAILED){image_=nullptr;throw std::runtime_error("preferred PE base unavailable");}
        std::memcpy(image_,data.data(),size_);
        std::ifstream imports(directory+"/imports.tsv");std::string line;
        while(std::getline(imports,line)) {
            std::istringstream fields(line);std::uintptr_t rva;std::string dll,name;
            fields>>std::hex>>rva>>dll>>name;
            if(!fields || rva+8>size_)throw std::runtime_error("invalid import fixture");
            imports_.push_back({name,rva});
            std::uintptr_t target=reinterpret_cast<std::uintptr_t>(&unsupported);
            if(name=="memcpy")target=reinterpret_cast<std::uintptr_t>(&copy);
            if(name=="memmove")target=reinterpret_cast<std::uintptr_t>(&move);
            if(name=="memset")target=reinterpret_cast<std::uintptr_t>(&fill);
            if(name=="malloc" || (dll=="mfc140u.dll" && (name=="ordinal:1489" || name=="ordinal:265")))target=reinterpret_cast<std::uintptr_t>(&allocate);
            if(name=="free" || (dll=="mfc140u.dll" && (name=="ordinal:1491" || name=="ordinal:266")))target=reinterpret_cast<std::uintptr_t>(&release);
            std::memcpy(static_cast<char*>(image_)+rva,&target,8);
        }
        if(mprotect(image_,size_,PROT_READ))throw std::runtime_error("PE base protection failed");
        std::size_t rva,len;std::uint32_t flags;
        while(layout>>std::hex>>rva>>len>>flags) {
            int protection=0;
            if(flags&0x40000000)protection|=PROT_READ;
            if(flags&0x80000000)protection|=PROT_WRITE;
            if(flags&0x20000000)protection|=PROT_EXEC;
            if(mprotect(static_cast<char*>(image_)+rva,(len+4095)&~std::size_t(4095),protection))
                throw std::runtime_error("PE section protection failed");
        }
    }
    // Optional platform oracle profiles. Only the inspected file-stream / debug
    // output helpers and the single-thread CRT initialization notification may
    // be replaced; geometry routines and initialization mathematics stay unchanged.
    template<class Fn> void replace_platform_helper(std::size_t rva,Fn function) {
        if(rva!=0x3eca30 && rva!=0x0f2740 && rva!=0x3ee170 && rva!=0x595b20 && rva!=0x596520 && rva!=0x5ae620 && rva!=0xacbbc0 && rva!=0x0cde70 && rva!=0x74cbe0)
            throw std::runtime_error("not an inspected platform helper");
        auto page=rva&~std::size_t(4095);
        auto bytes=((rva+12-page+4095)&~std::size_t(4095));
        if(mprotect(static_cast<char*>(image_)+page,bytes,PROT_READ|PROT_WRITE))throw std::runtime_error("stream patch protection failed");
        unsigned char patch[12]={0x48,0xb8};
        auto target=reinterpret_cast<std::uintptr_t>(function);
        std::memcpy(patch+2,&target,8);patch[10]=0xff;patch[11]=0xe0;
        std::memcpy(static_cast<char*>(image_)+rva,patch,12);
        if(mprotect(static_cast<char*>(image_)+page,bytes,PROT_READ|PROT_EXEC))throw std::runtime_error("stream patch restoration failed");
    }
    template<class Fn> void bind_import(const std::string& name,Fn function) {
        unsigned count=0;
        for(auto& entry:imports_)if(entry.first==name) {
            auto page=entry.second&~std::uintptr_t(4095);
            if(mprotect(static_cast<char*>(image_)+page,4096,PROT_READ|PROT_WRITE))throw std::runtime_error("import protection failed");
            auto target=reinterpret_cast<std::uintptr_t>(function);
            std::memcpy(static_cast<char*>(image_)+entry.second,&target,8);
            if(mprotect(static_cast<char*>(image_)+page,4096,PROT_READ))throw std::runtime_error("import restoration failed");
            ++count;
        }
        if(!count)throw std::runtime_error("requested import absent: "+name);
    }
    Image(const Image&)=delete;
    ~Image(){for(void* p:allocations)std::free(p);allocations.clear();if(image_)munmap(image_,size_);}
    template<class Fn> Fn function(std::size_t rva) const {
        if(rva>=size_)throw std::runtime_error("original function out of range");
        return reinterpret_cast<Fn>(static_cast<char*>(image_)+rva);
    }
};
}
