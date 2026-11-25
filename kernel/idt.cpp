#include <stdint.h>
#include "idt.h"
#include "print.h"
#include "panic.h"
#include "gdt.h"

namespace {
    struct __attribute__((packed)) Idtr {
        uint16_t limit;
        uint64_t base;
    };
    static_assert(sizeof(Idtr) == 10);

    struct IdtEntry {
        uint16_t offset_low;    // bytes 0-1:   handler address, bits 0-15
        uint16_t selector;      // bytes 2-3:   code segment for the handler (part 4)
        uint8_t  ist;           // byte  4:     IST index, 0 for now (below)
        uint8_t  type_attr;     // byte  5:     what kind of entry (below)
        uint16_t offset_mid;    // bytes 6-7:   handler address, bits 16-31
        uint32_t offset_high;   // bytes 8-11:  handler address, bits 32-63
        uint32_t reserved;      // bytes 12-15: must be 0
    };
    static_assert(sizeof(IdtEntry) == 16);

    struct InterruptFrame {
        uint64_t rip;     // frame + 0
        uint64_t cs;      // frame + 8
        uint64_t rflags;  // frame + 16
        uint64_t rsp;     // frame + 24
        uint64_t ss;      // frame + 32
    };

    IdtEntry table[256];

    void set_gate(uint8_t vector, uint64_t handler, uint8_t ist = 0) {
        IdtEntry& entry = table[vector];
        
        entry.selector = gdt::KERNEL_CODE;
        entry.ist = ist;
        entry.type_attr = 0x8E;
        entry.offset_low = handler & 0xffff;
        entry.offset_mid = (handler >> 16) & 0xffff;
        entry.offset_high = handler >> 32; 

    }

    __attribute__((interrupt)) void divide_error(InterruptFrame* frame) {
        panic("divide error at %p", reinterpret_cast<void*>(frame->rip));
    }
    __attribute__((interrupt)) void breakpoint(InterruptFrame* frame) {
        kprintf("breakpoint at %p\n", reinterpret_cast<void*>(frame->rip));
    }
    __attribute__((interrupt)) void double_fault(InterruptFrame* frame, uint64_t error_code) {
        panic("double fault at %p (error code %lu)",
            reinterpret_cast<void*>(frame->rip), error_code);
    }

}

void idt::init() {
    set_gate(0, reinterpret_cast<uint64_t>(&divide_error));
    set_gate(3, reinterpret_cast<uint64_t>(&breakpoint));
    set_gate(8, reinterpret_cast<uint64_t>(&double_fault), gdt::DOUBLE_FAULT_IST);

    Idtr idtr = {sizeof(table) - 1, reinterpret_cast<uint64_t>(&table)};
    asm volatile("lidt %0" : : "m"(idtr));
}