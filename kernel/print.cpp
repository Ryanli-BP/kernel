#include <stdarg.h>

#include "print.h"
#include "serial.h"

void print_unsigned(uint64_t value, unsigned base) {
    const char* digits{"0123456789abcdef"};
    char buf[20];
    int index{};

    do {
        int digit{static_cast<int>(value % base)};
        value /= base;

        char c{digits[digit]}; 
        buf[index++] = c;
    }
    while (value != 0);

    for (int i{index - 1}; i >= 0; --i) {
        serial::putc(buf[i]);
    }
}

void print_signed(int64_t value) {
    if (value >= 0) {
        print_dec(static_cast<uint64_t>(value));
        return;
    }

    uint64_t ul{- static_cast<uint64_t>(value)};
    serial::putc('-');
    print_dec(ul);
}

void print_dec(uint64_t value) {
    print_unsigned(value, 10);
}

void print_hex(uint64_t value) {
    serial::putc('0');
    serial::putc('x');
    print_unsigned(value, 16);
}

void vkprintf(const char* fmt, va_list args) {
    for (int i{}; fmt[i] != '\0'; ++i) {
        if (fmt[i] != '%') {
            serial::putc(fmt[i]);
        }
        else {
            ++i;
            if (fmt[i] == '\0') {
                break;  // '%' was the last character: stop, don't step past the end
            }

            bool is_long{};
            if (fmt[i] == 'l') {
                ++i;
                is_long = true;
                if (fmt[i] == '\0') {
                    break;  // "%l" at the very end
                }
            }

            switch (fmt[i]) {
                case 'd':
                    if (is_long) {
                        print_signed(va_arg(args, long));
                    } else {
                        print_signed(va_arg(args, int));
                    }
                    break;

                case 'u':
                    if (is_long) {
                        print_dec(va_arg(args, unsigned long));
                    } else {
                        print_dec(va_arg(args, unsigned int));
                    }
                    break;
                     
                case 'x':
                    if (is_long) {
                        print_hex(va_arg(args, unsigned long));
                    } else {
                        print_hex(va_arg(args, unsigned int));
                    }
                    break;

                case 'p':
                    print_hex(reinterpret_cast<uint64_t>(va_arg(args, void*)));
                    break;

                case 's':
                    serial::write(va_arg(args, const char*));
                    break;

                case 'c':
                    serial::putc(static_cast<char>(va_arg(args, int)));
                    break;
                case '%':
                    serial::putc('%');
                    break;
                default:
                    // Unsupported letter: print it as written so the mistake is visible.
                    serial::putc('%');
                    if (is_long) {
                        serial::putc('l');
                    }
                    serial::putc(fmt[i]);
                    break;
            }
        }
    }
}

void kprintf(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vkprintf(fmt, args);
    va_end(args);
}