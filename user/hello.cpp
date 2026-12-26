#include "syscall.h"

extern "C" void _start() {
    sys::write("hello from ELF!\n", 16);
    sys::exit(0);
}