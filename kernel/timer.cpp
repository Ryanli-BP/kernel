#include "timer.h"
#include "idt.h"
#include "io.h"
#include "pic.h"

namespace {
    // The PIT's input clock, fixed on every PC.
    constexpr uint32_t PIT_FREQUENCY = 1193182;

    // volatile: changed by the interrupt handler, so code reading it in a
    // loop must re-read memory every time.
    volatile uint64_t tick_count = 0;

    __attribute__((interrupt)) void timer_interrupt(InterruptFrame*) {
        tick_count = tick_count + 1;
        pic::end_of_interrupt(0);
    }
}

void timer::init() {
    // The PIT counts down from `divisor` at PIT_FREQUENCY and fires at zero.
    uint16_t divisor = PIT_FREQUENCY / HZ;
    outb(0x43, 0x36);                 // channel 0, low byte then high byte, repeat
    outb(0x40, divisor & 0xff);
    outb(0x40, divisor >> 8);

    idt::set_gate(pic::VECTOR_BASE + 0, reinterpret_cast<uint64_t>(&timer_interrupt));
    pic::unmask(0);
}

uint64_t timer::ticks() {
    return tick_count;
}
