#pragma once

inline void cli() {
    asm volatile("cli");
}

[[noreturn]] inline void halt() {
    cli();
    while (true) {
        asm volatile("hlt");
    }
}