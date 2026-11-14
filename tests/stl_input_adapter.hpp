#pragma once
#include "stl_stream_adapter.hpp"
#include <chrono>
#include <mutex>
#include <memory>
#include <unordered_map>
namespace original_test::stl_input {
inline std::unordered_map<void*,std::unique_ptr<std::recursive_mutex>> mutexes;
inline void __attribute__((ms_abi)) initialize_mutex(void* p){mutexes[p]=std::make_unique<std::recursive_mutex>();}
inline void __attribute__((ms_abi)) enter_mutex(void* p){mutexes.at(p)->lock();}
inline void __attribute__((ms_abi)) leave_mutex(void* p){mutexes.at(p)->unlock();}
inline void __attribute__((ms_abi)) delete_mutex(void* p){mutexes.erase(p);}
inline std::vector<unsigned char> input;
inline std::size_t cursor=0;
inline bool fail=false,eof=false;
inline void* __attribute__((ms_abi)) open(void* self,const void*,unsigned,unsigned,int){cursor=0;fail=false;eof=false;return self;}
inline bool __attribute__((ms_abi)) failed(const void*){return fail;}
inline bool __attribute__((ms_abi)) valid(const void*){return !fail;}
inline int __attribute__((ms_abi)) peek(const void*){if(cursor==input.size()){eof=true;return -1;}return input[cursor];}
inline void* __attribute__((ms_abi)) read(void* self,unsigned char* dest,std::int64_t n) {
    if(n<0 || n>1000000000)std::abort();auto amount=std::min<std::size_t>(n,input.size()-cursor);
    std::memcpy(dest,input.data()+cursor,amount);cursor+=amount;
    if(amount<static_cast<std::uint64_t>(n)){eof=true;fail=true;}return self;
}
inline void* __attribute__((ms_abi)) position(const void*,void* result) {std::memset(result,0,16);std::memcpy(result,&cursor,8);return result;}
inline int __attribute__((ms_abi)) attributes(const void*,int,void* result) {
    std::memset(result,0,36);std::uint32_t flags=0x80,hi=input.size()>>32,lo=input.size();
    auto* bytes=static_cast<char*>(result);std::memcpy(bytes,&flags,4);std::memcpy(bytes+28,&hi,4);std::memcpy(bytes+32,&lo,4);return 1;
}
inline std::uint64_t __attribute__((ms_abi)) debug_message(const void*,std::uint64_t,std::uint64_t,std::uint64_t){return 0;}
inline int __attribute__((ms_abi)) counter(std::uint64_t* result){*result=std::chrono::steady_clock::now().time_since_epoch().count();return 1;}
inline double __attribute__((ms_abi)) floor_value(double value){return std::floor(value);}
inline void install(Image& image,std::vector<unsigned char> bytes) {
    stl_stream::install(image);input=std::move(bytes);
    image.replace_platform_helper(0x595b20,&open);
    image.replace_platform_helper(0x596520,&stl_stream::destroy);
    image.replace_platform_helper(0x5ae620,&debug_message);
    image.bind_import("??7ios_base@std@@QEBA_NXZ",&failed);
    image.bind_import("??Bios_base@std@@QEBA_NXZ",&valid);
    image.bind_import("?read@?$basic_istream@DU?$char_traits@D@std@@@std@@QEAAAEAV12@PEAD_J@Z",&read);
    image.bind_import("?peek@?$basic_istream@DU?$char_traits@D@std@@@std@@QEAAHXZ",&peek);
    image.bind_import("?tellg@?$basic_istream@DU?$char_traits@D@std@@@std@@QEAA?AV?$fpos@U_Mbstatet@@@2@XZ",&position);
    image.bind_import("GetFileAttributesExW",&attributes);
    image.bind_import("QueryPerformanceCounter",&counter);
    image.bind_import("floor",&floor_value);
    image.bind_import("InitializeCriticalSection",&initialize_mutex);
    image.bind_import("EnterCriticalSection",&enter_mutex);
    image.bind_import("LeaveCriticalSection",&leave_mutex);
    image.bind_import("DeleteCriticalSection",&delete_mutex);
}
}
