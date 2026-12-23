#include "cpu.h"
#include "gdt.h"
#include "syscall.h"
#include "serial.h"
#include "threads.h"

extern "C" void syscall_entry();   // in syscall.S

namespace {
    constexpr uint32_t EFER{0xC0000080};
    constexpr uint32_t STAR{0xC0000081};
    constexpr uint32_t LSTAR{0xC0000082};
    constexpr uint32_t SFMASK{0xC0000084};

    constexpr uint64_t USER_END{0x800000000000};

    constexpr uint64_t SYS_WRITE{1};
    constexpr uint64_t SYS_GETPID{39};
    constexpr uint64_t SYS_EXIT{60};
    constexpr uint64_t ERROR{static_cast<uint64_t>(-1)};

    uint64_t sys_write(uint64_t text_addr, uint64_t len) {
        if (text_addr >= USER_END || len > USER_END - text_addr) {
            return ERROR;
        }

        const volatile char* str = reinterpret_cast<const volatile char*>(text_addr);
        for (uint64_t i{}; i < len; ++i) {
            serial::putc(str[i]);
        }

        return len;
    }
}

void syscall::init() {
    wrmsr(EFER, rdmsr(EFER) | 1);
    wrmsr(STAR, (static_cast<uint64_t>(0x20) << 48) | (static_cast<uint64_t>(gdt::KERNEL_CODE) << 32));
    wrmsr(LSTAR, reinterpret_cast<uint64_t>(&syscall_entry));
    wrmsr(SFMASK, 0x200 | 0x100 | 0x400);
}

extern "C" void syscall_handler(SyscallFrame* frame) {
    switch(frame->rax) {
        case SYS_WRITE:
            frame->rax = sys_write(frame->rdi, frame->rsi);
            break;
        case SYS_GETPID:
            frame->rax = threads::current_process()->pid;
            break;
        case SYS_EXIT:
            threads::exit(frame->rdi);
            break;
        default:
            frame->rax = ERROR;
    }

}