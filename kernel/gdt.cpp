#include <stdint.h>
#include "gdt.h"

namespace {
    struct __attribute__((packed)) Gdtr {
        uint16_t limit;
        uint64_t base;
    };
    static_assert(sizeof(Gdtr) == 10);

    uint64_t table[3] = {
        0,                    // entry 0: must be zero
        0x00209b0000000000,   // entry 1 (selector 0x08): kernel code
        0x0000930000000000,   // entry 2 (selector 0x10): kernel data
    };

}

void gdt::init() {
    Gdtr gdtr = {sizeof(table) - 1, reinterpret_cast<uint64_t>(&table)};
    asm volatile("lgdt %0" : : "m"(gdtr));

    asm volatile(
        "pushq %0\n"               // push the new CS (0x08)
        "leaq 1f(%%rip), %%rax\n"  // rax = address of the line labelled 1 below
        "pushq %%rax\n"            // push it
        "lretq\n"                  // far return: jump to label 1 with CS = 0x08
        "1:\n"
        "mov %1, %%ds\n"           // the data registers: plain moves of 0x10
        "mov %1, %%es\n"
        "mov %1, %%fs\n"
        "mov %1, %%gs\n"
        "mov %1, %%ss\n"
        :
        : "i"(static_cast<uint64_t>(KERNEL_CODE)), "r"(static_cast<uint64_t>(KERNEL_DATA))
        : "rax", "memory");

}