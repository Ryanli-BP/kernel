#pragma once

#include <stdint.h>

inline void cli() {
    asm volatile("cli");
}

inline void sti() {
    asm volatile("sti");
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

inline uint64_t read_cr3() {
    uint64_t value;
    asm volatile("mov %%cr3, %0" : "=r"(value));
    return value;
}

inline void write_cr3(uint64_t value) {
    asm volatile("mov %0, %%cr3" : : "r"(value) : "memory");
}

inline void invlpg(uint64_t virt) {
    asm volatile("invlpg (%0)" : : "r"(virt) : "memory");
}
