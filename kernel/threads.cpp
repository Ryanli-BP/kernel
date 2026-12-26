#include <stdint.h>

#include "threads.h"
#include "heap.h"
#include "idt.h"
#include "gdt.h"
#include "percpu.h"
#include "print.h"
#include "process.h"
#include "cpu.h"

namespace {
    constexpr uint64_t STACK_SIZE {1024 * 16};

    struct Thread {
        InterruptFrame* frame{};   // where its registers were saved, while it's stopped
        Thread* next{};            // the thread that runs after it
        Process* proc{};
        uint64_t stack_top{};
        bool dead{false};
    };

    Thread main_thread{.next = &main_thread};
    Thread* current{&main_thread};
    Thread* to_reap{nullptr};

    InterruptFrame* frame_at(uint64_t addr) {
        return reinterpret_cast<InterruptFrame*>(addr);
    }

    void add_thread(uint64_t rip, uint16_t cs, uint64_t rsp, uint16_t ss, Process* proc) {
        uint64_t newStack = reinterpret_cast<uint64_t>(heap::alloc(STACK_SIZE));
        uint64_t top = newStack + STACK_SIZE;
        InterruptFrame* frame = frame_at(top - sizeof(InterruptFrame));
        frame->rip = rip;
        frame->cs = cs;
        frame->rflags = 0x202;
        frame->rsp = rsp ? rsp : top;
        frame->ss = ss;

        Thread* newThread {new Thread{.frame = frame, .next = current->next, .proc = proc, .stack_top = top}};
        proc->thread_count++;
        current->next = newThread;
    }
}

void threads::init() {
    main_thread.proc = process::kernel();
}

void threads::create(void (*entry)(), Process* proc) {
    add_thread(reinterpret_cast<uint64_t>(entry), gdt::KERNEL_CODE, 0, gdt::KERNEL_DATA, proc);
}

void threads::create_user(uint64_t rip, uint64_t rsp, Process* proc) {
    add_thread(rip, gdt::USER_CODE, rsp, gdt::USER_DATA, proc);
}

InterruptFrame* threads::switch_to_next(InterruptFrame* frame) { //frame is the updated version of the current frame running
    if (to_reap) { //delete process->stack, either order is fine
        if (--to_reap->proc->thread_count == 0 && to_reap->proc != process::kernel()) {
            process::destroy(to_reap->proc);
        }
        heap::free(reinterpret_cast<void*>(to_reap->stack_top - STACK_SIZE));
        delete to_reap;
        to_reap = nullptr;
    }
    current->frame = frame;
    Thread* next{current->next};
    if (current->dead) {
        to_reap = current;

        Thread* prev{next};
        while (prev->next != current) {
            prev = prev->next;
        }
        prev->next = current->next;
    }
    current = next;
    paging::switch_to(current->proc->pml4);
    gdt::set_kernel_stack(current->stack_top);
    percpu::set_kernel_stack(current->stack_top);
    return current->frame;
}

void threads::exit(uint64_t code) {
    kprintf("exited with code: %ld\n", code);
    current->dead = true;
    sti();
    while (true) {
        asm volatile("hlt");
    }
}

Process* threads::current_process() {
    return current->proc;
}

