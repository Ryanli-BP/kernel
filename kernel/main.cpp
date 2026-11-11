#include "limine.h"

__attribute__((used))
volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(3);

extern "C" void kmain() {
    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        while (true) {
            asm volatile("hlt");
        }     
    }

    while (true) {
        asm volatile("hlt");
    }
}