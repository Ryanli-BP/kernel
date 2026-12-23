#include <stdint.h>

#include "threads.h"
#include "heap.h"
#include "idt.h"
#include "gdt.h"
#include "percpu.h"
#include "print.h"

namespace {
    constexpr uint64_t STACK_SIZE {1024 * 16};

    struct Thread {
        InterruptFrame* frame;   // where its registers were saved, while it's stopped
        Thread* next;            // the thread that runs after it
        uint64_t pml4;
        uint64_t stack_top;
        bool dead{false};
    };

    Thread main_thread{nullptr, &main_thread, 0, 0};
    Thread* current{&main_thread};

    InterruptFrame* frame_at(uint64_t addr) {
        return reinterpret_cast<InterruptFrame*>(addr);
    }

    void add_thread(uint64_t rip, uint16_t cs, uint64_t rsp, uint16_t ss, uint64_t pml4) {
        uint64_t newStack = reinterpret_cast<uint64_t>(heap::alloc(STACK_SIZE));
        uint64_t top = newStack + STACK_SIZE;
        InterruptFrame* frame = frame_at(top - sizeof(InterruptFrame));
        frame->rip = rip;
        frame->cs = cs;
        frame->rflags = 0x202;
        frame->rsp = rsp ? rsp : top;
        frame->ss = ss;

        Thread* newThread {new Thread{frame, current->next, pml4, top}};
        current->next = newThread;
    }
}

void threads::create(void (*entry)(), uint64_t pml4) {
    add_thread(reinterpret_cast<uint64_t>(entry), gdt::KERNEL_CODE, 0, gdt::KERNEL_DATA, pml4);
}

void threads::create_user(uint64_t rip, uint64_t rsp, uint64_t pml4) {
    add_thread(rip, gdt::USER_CODE, rsp, gdt::USER_DATA, pml4);
}

InterruptFrame* threads::switch_to_next(InterruptFrame* frame) { //frame is the updated version of the current frame running
    current->frame = frame;
    current->pml4 = paging::current(); //this is for first thread(main_thread)
    do {
        current = current->next;
    } while (current->dead);
    paging::switch_to(current->pml4);
    gdt::set_kernel_stack(current->stack_top);
    percpu::set_kernel_stack(current->stack_top);
    return current->frame;
}

void threads::exit(uint64_t code) {
    kprintf("exited with code: %ld\n", code);
    current->dead = true;
    while (true) {
        asm volatile("hlt");
    }
}

