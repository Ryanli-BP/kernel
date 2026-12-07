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
}

namespace {
    // Lesson 23 checks. Prints PASS/FAIL with both values so a failure shows what went wrong.
    void check_eq(const char* what, uint64_t got, uint64_t expected) {
        kprintf("[%s] %s: got %lx, expected %lx\n",
                got == expected ? "PASS" : "FAIL", what, got, expected);
    }

    void test_paging(uint64_t hhdm) {
        constexpr uint64_t V{0xffffc00000000000};
        constexpr uint64_t PAGE{frames::SIZE};

        // 1. Nothing is mapped at V yet.
        check_eq("1. translate(V) before mapping", paging::translate(V), paging::NOT_MAPPED);

        // 2. Map V; the first page costs 1 frame + 3 new tables.
        uint64_t before{frames::free_count()};
        uint64_t phys{frames::alloc()};
        paging::map_page(V, phys, paging::WRITABLE | paging::NX);
        check_eq("2. translate(V)", paging::translate(V), phys);
        check_eq("2. frames used by first map", before - frames::free_count(), 4);

        // 3. One frame, two virtual addresses.
        volatile uint64_t* through_v{reinterpret_cast<volatile uint64_t*>(V)};
        volatile uint64_t* through_hhdm{reinterpret_cast<volatile uint64_t*>(phys + hhdm)};
        *through_v = 0xdeadbeef;
        check_eq("3. write via V, read via HHDM", *through_hhdm, 0xdeadbeef);

        // 4. The next page reuses all three tables.
        before = frames::free_count();
        uint64_t phys2{frames::alloc()};
        paging::map_page(V + PAGE, phys2, paging::WRITABLE | paging::NX);
        check_eq("4. translate(V + 0x1000)", paging::translate(V + PAGE), phys2);
        check_eq("4. translate(V) unchanged", paging::translate(V), phys);
        check_eq("4. frames used by second map", before - frames::free_count(), 1);

        // 5. Upper levels P W, last level P W ... NX.
        paging::dump(V);

        // 6. Mapping V twice should panic. Uncomment to see it once.
        // paging::map_page(V, phys, paging::WRITABLE);

        // 7. Unmap V.
        check_eq("7. unmap_page(V) returns", paging::unmap_page(V), phys);
        check_eq("7. translate(V) after unmap", paging::translate(V), paging::NOT_MAPPED);
        check_eq("7. translate(V + 0x1000) still mapped", paging::translate(V + PAGE), phys2);

        // 8. Last: reading V should now page-fault and panic.
        kprintf("8. reading V after unmap, expecting a page fault...\n");
        uint64_t value{*through_v};
        kprintf("[FAIL] 8. read succeeded and returned %lx\n", value);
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

    if (!hhdm_request.response) {
        panic("no HHDM from Limine");
    }
    uint64_t hhdm{hhdm_request.response->offset};
    kprintf("HHDM offset: %lx\n", hhdm);

    frames::init(memmap_request.response, hhdm);
    kprintf("free frames: %lu (%lu MiB)\n", frames::free_count(),
            frames::free_count() * frames::SIZE / (1024 * 1024));

    paging::init(hhdm);

    test_paging(hhdm);

    sti();

    while (true) {
        asm volatile("hlt");
    }
}