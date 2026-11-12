#include "io.h"
#include "serial.h"

namespace {
constexpr uint16_t COM1 = 0x3F8;
}

void serial::init() {
    outb(COM1 + 1, 0x00);  // no UART interrupts: we poll instead
    outb(COM1 + 3, 0x80);  // DLAB on: +0/+1 become the speed divisor
    outb(COM1 + 0, 0x01);  // divisor = 1 → 115200 baud
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);  // DLAB off; 8 data bits, no parity, 1 stop bit
    outb(COM1 + 2, 0xC7);  // turn on + empty the 16-byte queues
    outb(COM1 + 4, 0x03);  // "ready" signals
}

void serial::putc(char c) {
    if (c == '\n') {
        putc('\r');
    }
    while ((inb(COM1 + 5) & 0x20) == 0) {
        // not ready yet; check again
    }
    outb(COM1 + 0, c);
    
}

void serial::write(const char* s) {
    for (int i{}; s[i] != '\0'; ++i) {
        serial::putc(s[i]);
    }
}