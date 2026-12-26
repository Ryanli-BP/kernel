#pragma once
#include <stdint.h>

namespace sys {
    inline uint64_t write(const char* buf, uint64_t len) {
        uint64_t ret;
        asm volatile("syscall"
                     : "=a"(ret)
                     : "a"(1ull), "D"(buf), "S"(len)
                     : "rcx", "r11", "memory");
        return ret;
    }

    inline uint64_t getpid() {
        uint64_t ret;
        asm volatile("syscall"
                     : "=a"(ret)
                     : "a"(39ull)
                     : "rcx", "r11", "memory");
        return ret;
    }

    [[noreturn]] inline void exit(uint64_t code) {
        asm volatile("syscall"
                     :
                     : "a"(60ull), "D"(code)
                     : "rcx", "r11", "memory");
        __builtin_unreachable();
    }
}