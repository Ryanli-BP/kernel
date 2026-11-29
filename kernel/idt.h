#pragma once
#include <stdint.h>

struct InterruptFrame {
    uint64_t rip;     // frame + 0
    uint64_t cs;      // frame + 8
    uint64_t rflags;  // frame + 16
    uint64_t rsp;     // frame + 24
    uint64_t ss;      // frame + 32
};

namespace idt {
    void init();
    void set_gate(uint8_t vector, uint64_t handler, uint8_t ist = 0);
}