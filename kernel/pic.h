#pragma once
#include <stdint.h>

// The PIC (Programmable Interrupt Controller): turns device IRQ lines into CPU vectors.
namespace pic {
    constexpr uint8_t VECTOR_BASE = 32;   // IRQ line n arrives as vector 32 + n
    void init();                          // move IRQs to vectors 32-47, mask them all
    void unmask(uint8_t irq);             // let one IRQ line through
    void end_of_interrupt(uint8_t irq);   // tell the PIC a handler finished
}
