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
        uint64_t pml4;
    };

    Thread main_thread{nullptr, &main_thread, 0};
    Thread* current{&main_thread};

    InterruptFrame* frame_at(uint64_t addr) {
        return reinterpret_cast<InterruptFrame*>(addr);
    }
}

void threads::create(void (*entry)(), uint64_t pml4) {
    if (pml4 == paging::current()) {

    }
    uint64_t newStack = reinterpret_cast<uint64_t>(heap::alloc(STACK_SIZE));
    uint64_t top = newStack + STACK_SIZE;
    InterruptFrame* frame = frame_at(top - sizeof(InterruptFrame));
    frame->rip = reinterpret_cast<uint64_t>(entry);
    frame->cs = gdt::KERNEL_CODE;
    frame->rflags = 0x202;
    frame->rsp = top;
    frame->ss = gdt::KERNEL_DATA;

    Thread* newThread {new Thread{frame, current->next, pml4}};
    current->next = newThread;
}

InterruptFrame* threads::switch_to_next(InterruptFrame* frame) { //frame is the updated version of the current frame running
    current->frame = frame;
    current->pml4 = paging::current(); //this is for first thread(main_thread)
    current = current->next;
    paging::switch_to(current->pml4);
    return current->frame;
}

