#include "panic.h"
#include "cpu.h"
#include "print.h"

void panic(const char* fmt, ...) {
    cli();

    kprintf("\n*** KERNEL PANIC: ");

    va_list args;
    va_start(args, fmt);
    vkprintf(fmt, args);
    va_end(args);

    kprintf("\n*** system halted\n");

    halt();
}