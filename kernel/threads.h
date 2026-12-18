#pragma once
#include "idt.h"

namespace threads {
    void create(void (*entry)());                      // make a thread that runs the function entry
    InterruptFrame* switch_to_next(InterruptFrame* frame);   // called on every timer tick
}
