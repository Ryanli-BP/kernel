#include "limine.h"
#include "serial.h"
#include "print.h"

__attribute__((used))
volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(3);

extern "C" void kmain() {
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        while (true) {
            asm volatile("hlt");
        }     
    }

    serial::init();
    kprintf("hello %s!\n", "kprintf");
    kprintf("%d %d %d\n", 0, 42, -42);
    kprintf("%u %x\n", 255u, 255u);
    kprintf("%ld\n", -9223372036854775807L - 1);
    kprintf("%lu\n", 18446744073709551615ul);
    kprintf("%lx\n", limine_base_revision[0]);
    kprintf("kmain is at %p\n", &kmain);
    kprintf("%c%c%c\n", 'a', 'b', 'c');
    kprintf("100%%\n");

    const char* msg = "hello from my kernel\n";
    serial::write(msg);

    const char* msg2 = "this is the 2nd message\n";
    serial::write(msg2);

    while (true) {
        asm volatile("hlt");
    }
}