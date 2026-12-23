#pragma once
#include "idt.h"
#include "paging.h"

namespace threads {
    void create(void (*entry)(), uint64_t pml4 = paging::current());                    // make a thread that runs the function entry
    void create_user(uint64_t rip, uint64_t rsp, uint64_t pml4);
    InterruptFrame* switch_to_next(InterruptFrame* frame);   // called on every timer tick
    void exit(uint64_t code);
}
