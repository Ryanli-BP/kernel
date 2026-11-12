#include "print.h"
#include "serial.h"

void print_unsigned(uint64_t value, unsigned base) {
    const char* digits = "0123456789abcdef";
    char buf[20];
    int index{};

    do {
        int digit = value % base;
        value /= base;

        char c = digits[digit]; 
        buf[index++] = c;
    }
    while (value != 0);

    for (int i{index - 1}; i >= 0; --i) {
        serial::putc(buf[i]);
    }
}

void print_dec(uint64_t value) {
    print_unsigned(value, 10);
}

void print_hex(uint64_t value) {
    serial::putc('0');
    serial::putc('x');
    print_unsigned(value, 16);
}