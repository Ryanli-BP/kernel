#include <stdint.h>
#include "idt.h"
#include "print.h"
#include "panic.h"
#include "gdt.h"
#include "cpu.h"
#include "pic.h"
#include "threads.h"
#include "process.h"
#include "frames.h"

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

    extern "C" const uint64_t isr_stub_table[48];
    idt::Handler handlers[256];
    IdtEntry table[256];

    constexpr uint64_t CPL_MASK{3};
    constexpr uint64_t RING_USER{3};
    constexpr uint64_t PF_PRESENT{0x1};
    constexpr uint64_t PF_WRITE{0x2};
    constexpr uint64_t PF_USER{0x4};

    void divide_error(InterruptFrame* frame) {
        if ((frame->cs & CPL_MASK) == RING_USER) {
            kprintf("process id %lu divide error at %lx\n", threads::current_process()->pid, frame->rip);
            threads::exit(128 + frame->vector);
        }
        else {
            panic("divide error at %lx", frame->rip);
        }
    }

    void breakpoint(InterruptFrame* frame) {
        kprintf("breakpoint at %lx\n", frame->rip);
    }
    void double_fault(InterruptFrame* frame) {
        panic("double fault at %lx (error code %lu)", frame->rip, frame->error_code);
    }
    void invalid_opcode(InterruptFrame* frame) {
        if ((frame->cs & CPL_MASK) == RING_USER) {
            kprintf("process id %lu invalid opcode at %lx\n", threads::current_process()->pid, frame->rip);
            threads::exit(128 + frame->vector);
        }
        else {
            panic("invalid opcode at %lx", frame->rip);
        }
    }
    void general_protection(InterruptFrame* frame) {
        if ((frame->cs & CPL_MASK) == RING_USER) {
            kprintf("process id %lu general protection fault at %lx (error code %lx)\n",
                    threads::current_process()->pid, frame->rip, frame->error_code);
            threads::exit(128 + frame->vector);
        }
        else {
            panic("general protection fault at %lx (error code %lx)", frame->rip, frame->error_code);
        }
    }
    void page_fault(InterruptFrame* frame) {
        uint64_t address{read_cr2()};
        const char* mode{frame->error_code & PF_USER ? "user" : "kernel"};
        const char* write{frame->error_code & PF_WRITE ? "write" : "read"};
        const char* present{frame->error_code & PF_PRESENT ? "not allowed" : "page not present"};

        if ((frame->cs & CPL_MASK) == RING_USER) {
            if ((frame->error_code & PF_PRESENT) == 0) {
                Process* proc{threads::current_process()};
                const Region* region{process::find_region(proc, address)};
                if (region && (!(frame->error_code & PF_WRITE) || (region->flags & paging::WRITABLE))) {
                    uint64_t virt{address & ~(frames::SIZE - 1)};
                    uint64_t phys{frames::alloc()};
                    paging::zero_frame(phys);
                    paging::map_page(proc->pml4, virt, phys, region->flags);
                    return;
                }
            }

            kprintf("process id %lu page fault at %lx: %s of %lx, %s\n",
                    threads::current_process()->pid, frame->rip, write, address, present);
            threads::exit(128 + frame->vector);
        }

        panic("page fault in %s mode at %lx: %s of %lx, %s", mode, frame->rip, write, address, present);
    }
}

void idt::set_gate(uint8_t vector, uint64_t handler, uint8_t ist) {
    IdtEntry& entry{table[vector]};
    
    entry.selector = gdt::KERNEL_CODE;
    entry.ist = ist;
    entry.type_attr = 0x8E;
    entry.offset_low = handler & 0xffff;
    entry.offset_mid = (handler >> 16) & 0xffff;
    entry.offset_high = handler >> 32; 
}

idt::Handler idt::set_handler(uint8_t vector, Handler handler) {
    Handler old{handlers[vector]};
    handlers[vector] = handler;
    return old;
}

extern "C" InterruptFrame* interrupt_dispatch(InterruptFrame* frame) {
    idt::Handler handler{handlers[frame->vector]};
    if (!handler) {
        panic("unhandled interrupt %lu at %lx", frame->vector, frame->rip);
    }
    handler(frame);

    if (frame->vector == pic::VECTOR_BASE) {
        frame = threads::switch_to_next(frame);
    }
    return frame;
}

void idt::init() {
    set_handler(0,divide_error);
    set_handler(3,breakpoint);
    set_handler(8,double_fault);
    set_handler(6,invalid_opcode);
    set_handler(13,general_protection);
    set_handler(14,page_fault);

    for (int vector{}; vector < 48; ++vector) {
        set_gate(vector, isr_stub_table[vector]);
    }
    set_gate(8, isr_stub_table[8], gdt::DOUBLE_FAULT_IST);

    Idtr idtr{sizeof(table) - 1, reinterpret_cast<uint64_t>(&table)};
    asm volatile("lidt %0" : : "m"(idtr));
}