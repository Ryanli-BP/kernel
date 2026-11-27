#pragma once

#include <stdint.h>

inline void cli() {
    asm volatile("cli");
}

[[noreturn]] inline void halt() {
    cli();
    while (true) {
        asm volatile("hlt");
    }
}

inline uint64_t read_cr2() {
    uint64_t value;
    asm volatile("mov %%cr2, %0" : "=r"(value));
    return value;
}
