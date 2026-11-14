#pragma once
#include "original_image.hpp"
#include <cmath>
namespace original_test::stl_stream {
inline std::vector<unsigned char> output;
inline void* __attribute__((ms_abi)) open(void* self,const void*,unsigned,unsigned,int){return self;}
inline void* __attribute__((ms_abi)) construct(void* self){return self;}
inline void __attribute__((ms_abi)) destroy(void*){}
inline bool __attribute__((ms_abi)) failed(const void*){return false;}
inline void* __attribute__((ms_abi)) close(void* self){return self;}
inline void* __attribute__((ms_abi)) write(void* self,const unsigned char* bytes,std::int64_t length) {
    if(length<0 || length>1000000000)std::abort();
    output.insert(output.end(),bytes,bytes+length);return self;
}
inline double __attribute__((ms_abi)) square_root(double value){return std::sqrt(value);}
inline int __attribute__((ms_abi)) finite(double value){return std::isfinite(value)?1:0;}
inline void install(Image& image) {
    image.replace_platform_helper(0x3eca30,&open);
    image.replace_platform_helper(0x0f2740,&close);
    image.replace_platform_helper(0x3ee170,&destroy);
    image.bind_import("??0?$basic_ios@DU?$char_traits@D@std@@@std@@IEAA@XZ",&construct);
    image.bind_import("??1?$basic_ios@DU?$char_traits@D@std@@@std@@UEAA@XZ",&destroy);
    image.bind_import("??7ios_base@std@@QEBA_NXZ",&failed);
    image.bind_import("?write@?$basic_ostream@DU?$char_traits@D@std@@@std@@QEAAAEAV12@PEBD_J@Z",&write);
    image.bind_import("sqrt",&square_root);
    image.bind_import("_finite",&finite);
}
}
