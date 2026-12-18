#include "limine.h"
#include "serial.h"
#include "print.h"
#include "panic.h"
#include "idt.h"
#include "gdt.h"
#include "pic.h"
#include "timer.h"
#include "cpu.h"
#include "frames.h"
#include "paging.h"
#include "tests.h"
#include "threads.h"

__attribute__((used))
volatile uint64_t limine_base_revision[] = LIMINE_BASE_REVISION(3);

__attribute__((used))
volatile limine_memmap_request memmap_request{
    .id = LIMINE_MEMMAP_REQUEST_ID,
    .revision = 0,
    .response = nullptr
};

__attribute__((used))
volatile limine_hhdm_request hhdm_request{
    .id = LIMINE_HHDM_REQUEST_ID,
    .revision = 0,
    .response = nullptr
};


namespace {
    const char* type_name(uint64_t num) {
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
        limine_memmap_response* response{memmap_request.response};
        if (!response) {
            panic("response not available");
        }
        
        uint64_t total_length{};
        for (int i{}; i < response->entry_count; ++i) {
            limine_memmap_entry* entry{response->entries[i]};
            
            if (entry->type == LIMINE_MEMMAP_USABLE) {
                total_length += entry->length;
            }

            kprintf("%lx  %lu KiB  %s\n", entry->base, entry->length / 1024, type_name(entry->type));
        }
        kprintf("Total length: %luMiB\n", total_length / (1024 * 1024));
    }

    void count(const char* name) {
        uint64_t seconds{};
        uint64_t next{timer::ticks() + timer::HZ};
        while (true) {
            if (timer::ticks() >= next) {
                ++seconds;
                next += timer::HZ;
                kprintf("%s: %lu\n", name, seconds);
            }
        }
    }

    void count_a() { count("A"); }
    void count_b() { count("B"); }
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

    if (!hhdm_request.response) {
        panic("no HHDM from Limine");
    }
    uint64_t hhdm{hhdm_request.response->offset};
    kprintf("HHDM offset: %lx\n", hhdm);

    frames::init(memmap_request.response, hhdm);
    kprintf("free frames: %lu (%lu MiB)\n", frames::free_count(),
            frames::free_count() * frames::SIZE / (1024 * 1024));

    paging::init(hhdm);

    tests::map_unmap(hhdm);
    tests::address_spaces(hhdm);
    tests::heap();
    tests::interrupts();
    tests::threads();

    threads::create(count_a);   // thread A
    threads::create(count_b);   // thread B

    sti();

    while (true) {
        asm volatile("hlt");
    }
}