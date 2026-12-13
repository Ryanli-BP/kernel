#pragma once
#include <stdint.h>

struct InterruptFrame {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;   // isr_common (pushed last)
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;      // isr_common (pushed first)
    uint64_t vector, error_code;                     // the stub
    uint64_t rip, cs, rflags, rsp, ss;               // the CPU (pushed first of all)
};
static_assert(sizeof(InterruptFrame) == 176);

namespace idt {
    using Handler = void (*)(InterruptFrame*);

    void init();
    void set_gate(uint8_t vector, uint64_t handler, uint8_t ist = 0);
    Handler set_handler(uint8_t vector, Handler handler);
    extern "C" InterruptFrame* interrupt_dispatch(InterruptFrame* frame);

}