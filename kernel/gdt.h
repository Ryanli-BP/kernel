#pragma once
#include <stdint.h>

namespace gdt {
    constexpr uint16_t KERNEL_CODE{0x08};
    constexpr uint16_t KERNEL_DATA{0x10};
    constexpr uint16_t USER_DATA{0x28 | 3};
    constexpr uint16_t USER_CODE{0x30 | 3};
    constexpr uint16_t TSS{0x18};
    constexpr uint8_t DOUBLE_FAULT_IST{1};


    void init();   // load our GDT and switch the segment registers to it
    void set_kernel_stack(uint64_t top);
}
