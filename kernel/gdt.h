#pragma once
#include <stdint.h>

namespace gdt {
    constexpr uint16_t KERNEL_CODE = 0x08;
    constexpr uint16_t KERNEL_DATA = 0x10;

    void init();   // load our GDT and switch the segment registers to it
}
