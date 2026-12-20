#include <stdint.h>
#include "gdt.h"

namespace {
    struct __attribute__((packed)) Gdtr {
        uint16_t limit;
        uint64_t base;
    };
    static_assert(sizeof(Gdtr) == 10);

    struct __attribute__((packed)) Tss {
        uint32_t reserved0;
        uint64_t rsp[3];       // stacks for coming from a user program (stage 4)
        uint64_t reserved1;
        uint64_t ist[7];       // IST 1-7: ist[0] is IST 1
        uint64_t reserved2;
        uint16_t reserved3;
        uint16_t iopb_offset;  // set to sizeof(Tss): "no I/O port permission table"
    };
    static_assert(sizeof(Tss) == 104);

    Tss tss;
    alignas(16) uint8_t double_fault_stack[16384];

    uint64_t table[7]{
        0,                    // entry 0: must be zero
        0x00209b0000000000,   // entry 1 (selector 0x08): kernel code
        0x0000930000000000,   // entry 2 (selector 0x10): kernel data
    };

}

void gdt::init() {
    uint64_t base{reinterpret_cast<uint64_t>(&tss)};
    uint64_t limit{sizeof(Tss) - 1};
    tss.ist[DOUBLE_FAULT_IST - 1] = reinterpret_cast<uint64_t>(double_fault_stack) + sizeof(double_fault_stack);
    tss.iopb_offset = sizeof(Tss);

    table[3] = (limit & 0xffff)
            | ((base & 0xffff) << 16)
            | (((base >> 16) & 0xff) << 32)
            | (0x89ull << 40)
            | (((base >> 24) & 0xff) << 56);
    table[4] = base >> 32;
    table[5] = 0x0000f30000000000;
    table[6] = 0x0020fb0000000000;

    Gdtr gdtr{sizeof(table) - 1, reinterpret_cast<uint64_t>(&table)};
    asm volatile("lgdt %0" : : "m"(gdtr));
    asm volatile("ltr %0" : : "r"(TSS));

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

void gdt::set_kernel_stack(uint64_t top) {
    tss.rsp[0] = top;
}