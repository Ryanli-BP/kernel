#pragma once
#include <stdint.h>

// The registers syscall_entry pushed, lowest address first (reverse push order).
struct SyscallFrame {
    uint64_t r15, r14, r13, r12, r10, r9, r8;   // pushed last
    uint64_t rbp, rdi, rsi, rdx, rbx;
    uint64_t rax;      // syscall number on entry; the handler writes the result here
    uint64_t rflags;   // user rflags (pushed from r11)
    uint64_t rip;      // return address (pushed from rcx)
    uint64_t rsp;      // user rsp (pushed first, from %gs:8)
};
static_assert(sizeof(SyscallFrame) == 128);

namespace syscall {
    extern "C" void syscall_handler(SyscallFrame* frame);   // called by syscall_entry
    void init();
}