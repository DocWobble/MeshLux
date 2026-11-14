#pragma once
#include <cstring>
#include <cstdio>
#include <cstdarg>
#include <stdexcept>
inline int memcpy_s(void* dest, size_t capacity, const void* src, size_t count) {
    if (count > capacity) throw std::runtime_error("mm-api copy exceeds capacity");
    std::memcpy(dest, src, count); return 0;
}
inline int sprintf_s(char* dest, size_t capacity, const char* format, ...) {
    va_list args; va_start(args, format);
    int result = std::vsnprintf(dest, capacity, format, args);
    va_end(args);
    if (result < 0 || static_cast<size_t>(result) >= capacity)
        throw std::runtime_error("mm-api formatted string exceeds capacity");
    return result;
}
