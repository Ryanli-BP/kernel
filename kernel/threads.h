#pragma once
#include "idt.h"
#include "paging.h"
#include "process.h"

namespace threads {
    void init();
    void create(void (*entry)(), Process* proc = process::kernel());                    // make a thread that runs the function entry
    void create_user(uint64_t rip, uint64_t rsp, Process* proc);
    Process* current_process();
    InterruptFrame* switch_to_next(InterruptFrame* frame);   // called on every timer tick
    void exit(uint64_t code);
}
