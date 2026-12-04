#include "pic.h"
#include "io.h"

namespace {
    // Master PIC: lines 0-7. Slave PIC: lines 8-15.
    constexpr uint16_t MASTER_COMMAND{0x20}, MASTER_DATA{0x21};
    constexpr uint16_t SLAVE_COMMAND{0xA0}, SLAVE_DATA{0xA1};
    constexpr uint8_t EOI{0x20};

    // Old PICs need a moment between commands; writing to unused port 0x80
    // takes about a microsecond.
    void io_wait() { outb(0x80, 0); }
}

void pic::init() {
    // By default IRQ 0-7 arrive as vectors 8-15, which are CPU exceptions
    // (the timer would look like a double fault). This standard sequence
    // moves them to 32-47.
    outb(MASTER_COMMAND, 0x11); io_wait();       // start setup, both chips
    outb(SLAVE_COMMAND, 0x11); io_wait();
    outb(MASTER_DATA, VECTOR_BASE); io_wait();   // master: lines 0-7  -> 32-39
    outb(SLAVE_DATA, VECTOR_BASE + 8); io_wait();// slave:  lines 8-15 -> 40-47
    outb(MASTER_DATA, 0x04); io_wait();          // how the two chips are chained
    outb(SLAVE_DATA, 0x02); io_wait();
    outb(MASTER_DATA, 0x01); io_wait();          // normal mode
    outb(SLAVE_DATA, 0x01); io_wait();

    // Mask (ignore) every line until a driver asks for one.
    outb(MASTER_DATA, 0xFF);
    outb(SLAVE_DATA, 0xFF);
}

void pic::unmask(uint8_t irq) {
    uint16_t port{irq < 8 ? MASTER_DATA : SLAVE_DATA};
    uint8_t bit{static_cast<uint8_t>(irq % 8)};
    outb(port, inb(port) & ~(1 << bit));
}

void pic::end_of_interrupt(uint8_t irq) {
    // Until it gets this, the PIC won't send that line's interrupt again.
    if (irq >= 8) outb(SLAVE_COMMAND, EOI);
    outb(MASTER_COMMAND, EOI);
}
