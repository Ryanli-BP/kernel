#include "limine.h"
#include "serial.h"
#include "print.h"
#include "panic.h"
#include "idt.h"
#include "gdt.h"
#include "pic.h"
#include "timer.h"
#include "cpu.h"

__attribute__((used))
volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(3);

__attribute__((used))
volatile limine_memmap_request memmap_request = {
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0,
    .response = nullptr
};

namespace {
    const char* typeName(uint64_t num) {
        switch(num) {
            case 0:
                return "LIMINE_MEMMAP_USABLE";
            case 1:
                return "LIMINE_MEMMAP_RESERVED";
            case 2:
                return "LIMINE_MEMMAP_ACPI_RECLAIMABLE";
            case 3:
                return "LIMINE_MEMMAP_ACPI_NVS";
            case 4:
                return "LIMINE_MEMMAP_BAD_MEMORY";
            case 5:
                return "LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE";
            case 6:
                return "LIMINE_MEMMAP_EXECUTABLE_AND_MODULES";
            case 7:
                return "LIMINE_MEMMAP_FRAMEBUFFER";
            case 8:
                return "LIMINE_MEMMAP_RESERVED_MAPPED";
            default:
                return "INVALID_TYPE";
        }
    }

    void print_memmap() {
        limine_memmap_response* response = memmap_request.response;
        if (!response) {
            panic("response not available");
        }
        
        uint64_t totalLength{};
        for (int i{}; i < response->entry_count; ++i) {
            limine_memmap_entry* entry = response->entries[i];
            
            if (entry->type == LIMINE_MEMMAP_USABLE) {
                totalLength += entry->length;
            }

            kprintf("%lx  %lu KiB  %s\n", entry->base, entry->length / 1024, typeName(entry->type));
        }
        kprintf("Total length: %luMiB\n", totalLength / (1024 * 1024));
    }
}

extern "C" void kmain() {
    serial::init();
    gdt::init();
    idt::init();
    pic::init();
    timer::init();

    if (!LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision)) {
        panic("base revision not supported");    
    }

    print_memmap();

    // Interrupts on: from here the timer ticks HZ times a second.
    sti();
    while (timer::ticks() < timer::HZ) {
        asm volatile("hlt");    // sleep until the next tick
    }
    kprintf("timer: 1 second passed (%lu ticks)\n", timer::ticks());

    while (true) {
        asm volatile("hlt");
    }
}