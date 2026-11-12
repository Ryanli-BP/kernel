#include "limine.h"
#include "serial.h"
#include "io.h"

__attribute__((used))
volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(3);


extern "C" void kmain() {
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        while (true) {
            asm volatile("hlt");
        }     
    }

    serial::init();

    const char* msg = "hello from my kernel\n";
    serial::write(msg);

    const char* msg2 = "this is the 2nd message\n";
    serial::write(msg2);

    while (true) {
        asm volatile("hlt");
    }
}