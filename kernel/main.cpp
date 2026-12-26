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
#ifdef KERNEL_TESTS
#include "tests.h"
#endif
#include "threads.h"
#include "percpu.h"
#include "syscall.h"
#include "process.h"
#include "elf.h"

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

volatile limine_module_request module_request {
    .id = LIMINE_MODULE_REQUEST_ID,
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

    constexpr uint64_t SHARED_ADDRESS{0x400000};

    // A new address space where SHARED_ADDRESS holds value.
    uint64_t space_with_value(uint64_t hhdm, uint64_t value) {
        uint64_t pml4{paging::new_address_space()};
        uint64_t phys{frames::alloc()};
        *reinterpret_cast<uint64_t*>(phys + hhdm) = value;   // write it through the HHDM
        paging::map_page(pml4, SHARED_ADDRESS, phys, paging::WRITABLE | paging::NX);
        return pml4;
    }

    // Once a second, print the value at SHARED_ADDRESS.
    void show(const char* name) {
        uint64_t next{timer::ticks() + timer::HZ};
        while (true) {
            if (timer::ticks() >= next) {
                next += timer::HZ;
                uint64_t value{*reinterpret_cast<volatile uint64_t*>(SHARED_ADDRESS)};
                kprintf("%s sees %lu at %lx\n", name, value, SHARED_ADDRESS);
            }
        }
    }

    void show_a() { show("A"); }
    void show_b() { show("B"); }

    extern "C" const uint8_t user_count[], user_count_end[];
    extern "C" const uint8_t user_hello[], user_hello_end[];

    constexpr uint64_t USER_CODE_ADDRESS{0x400000};
    constexpr uint64_t USER_DATA_ADDRESS{0x401000};
    constexpr uint64_t USER_STACK_TOP{0x800000};

    // A new address space holding the program from start to end: its code at
    // 0x400000, a data page at 0x401000 (first 8 bytes 0) and a stack page
    // just below 0x800000.
    uint64_t load_program(uint64_t hhdm, const uint8_t* start, const uint8_t* end) {
        uint64_t pml4 = paging::new_address_space();

        uint64_t codeFrame = frames::alloc();
        volatile uint8_t* code = reinterpret_cast<volatile uint8_t*>(codeFrame + hhdm);
        for (int i{}; i < end - start; ++i) {
            code[i] = start[i];
        }
        paging::map_page(pml4, USER_CODE_ADDRESS, codeFrame, paging::USER);

        uint64_t dataFrame = frames::alloc();
        volatile uint64_t* data = reinterpret_cast<volatile uint64_t*>(dataFrame + hhdm);
        *data = 0;
        paging::map_page(pml4, USER_DATA_ADDRESS, dataFrame, paging::USER | paging::NX | paging::WRITABLE);

        uint64_t stackFrame = frames::alloc();
        paging::map_page(pml4, USER_STACK_TOP - frames::SIZE, stackFrame, paging::USER | paging::NX | paging::WRITABLE);

        return pml4;
    }
}

extern "C" void kmain() {
    serial::init();
    gdt::init();
    percpu::init();
    syscall::init();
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

    if (module_request.response) {
        for (uint64_t i{}; i < module_request.response->module_count; ++i) {
            limine_file* module = module_request.response->modules[i];
            kprintf("path: %s, address: %lu\n", module->path, module->address);
        }
    }

    frames::init(memmap_request.response, hhdm);
    kprintf("free frames: %lu (%lu MiB)\n", frames::free_count(),
            frames::free_count() * frames::SIZE / (1024 * 1024));

    paging::init(hhdm);
    paging::prepare_kernel_half();
    process::init();
    threads::init();

#ifdef KERNEL_TESTS
    tests::run_all(hhdm, module_request.response);
#endif

    if (module_request.response && module_request.response->module_count > 0) {
        limine_file* mod{module_request.response->modules[0]};
        LoadedElf prog{elf::load(mod->address, mod->size, hhdm)};
        if (!prog.proc) {
            panic("failed to load ELF module %s", mod->path);
        }
        threads::create_user(prog.entry, prog.stack_top, prog.proc);
    }

    sti();

    while (true) {
        asm volatile("hlt");
    }
}