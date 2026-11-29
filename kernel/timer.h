#pragma once
#include <stdint.h>

// The PIT (Programmable Interval Timer) on IRQ 0, ticking HZ times a second.
// Written by Claude as hardware plumbing (lesson 20 was skipped).
namespace timer {
    constexpr uint32_t HZ = 100;
    void init();         // needs idt::init() and pic::init() first
    uint64_t ticks();    // ticks since init()
}
