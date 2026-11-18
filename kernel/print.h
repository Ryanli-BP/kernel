#pragma once
#include <stdint.h>
#include <stdarg.h>

// Send `value` written in `base` (10 or 16) through the serial port.
void print_unsigned(uint64_t value, unsigned base);
void print_signed(int64_t value);

void print_dec(uint64_t value);   // e.g. 1234
void print_hex(uint64_t value);   // e.g. 0x4d2

__attribute__((format(printf, 1, 0)))
void vkprintf(const char* fmt, va_list args);

__attribute__((format(printf, 1, 2)))
void kprintf(const char* fmt, ...);