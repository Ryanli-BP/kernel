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
    print_dec(0);
    serial::write("\n");
    print_dec(7);
    serial::write("\n");
    print_dec(1234);
    serial::write("\n");
    print_dec(18446744073709551615ull);
    serial::write("\n");
    print_hex(0);
    serial::write("\n");
    print_hex(255);
    serial::write("\n");
    print_hex(limine_base_revision[0]);
    serial::write("\n");
    print_hex(reinterpret_cast<uint64_t>(&kmain));
    serial::write("\n");

    const char* msg = "hello from my kernel\n";
    serial::write(msg);

    const char* msg2 = "this is the 2nd message\n";
    serial::write(msg2);

    while (true) {
        asm volatile("hlt");
    }
}