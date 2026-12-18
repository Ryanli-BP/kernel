#include <stdint.h>

#include "threads.h"
#include "heap.h"
#include "idt.h"
#include "gdt.h"
#include "print.h"

namespace {
    constexpr uint64_t STACK_SIZE {1024 * 16};

    struct Thread {
        InterruptFrame* frame;   // where its registers were saved, while it's stopped
        Thread* next;            // the thread that runs after it
    };

    Thread main_thread{nullptr, &main_thread};
    Thread* current{&main_thread};

    InterruptFrame* frame_at(uint64_t addr) {
        return reinterpret_cast<InterruptFrame*>(addr);
    }
}

void threads::create(void (*entry)()) {
    uint64_t top = reinterpret_cast<uint64_t>(heap::alloc(STACK_SIZE)) + STACK_SIZE;
    InterruptFrame* frame = frame_at(top - sizeof(InterruptFrame));
    frame->rip = reinterpret_cast<uint64_t>(entry);
    frame->cs = gdt::KERNEL_CODE;
    frame->rflags = 0x202;
    frame->rsp = top;
    frame->ss = gdt::KERNEL_DATA;
    kprintf("create: frame %lx rip %lx rsp %lx\n",
        reinterpret_cast<uint64_t>(frame), frame->rip, frame->rsp);

    Thread* newThread {new Thread{frame, current->next}};
    current->next = newThread;
}

InterruptFrame* threads::switch_to_next(InterruptFrame* frame) {
    current->frame = frame;
    current = current->next;
    return current->frame;
}

