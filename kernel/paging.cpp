#include "paging.h"
#include "cpu.h"
#include "print.h"
#include "panic.h"
#include "frames.h"

using namespace paging;

namespace {
    uint64_t hhdm{};
    constexpr uint64_t ADDR_MASK{0x000ffffffffff000};

    // The low bits of an address that are the offset inside a page of each size.
    constexpr uint64_t OFFSET_4KIB{(1ull << 12) - 1};
    constexpr uint64_t OFFSET_2MIB{(1ull << 21) - 1};
    constexpr uint64_t OFFSET_1GIB{(1ull << 30) - 1};

    uint64_t* phys_to_virt(uint64_t physical) {
        return reinterpret_cast<uint64_t*>(physical + hhdm);
    }

    int index(uint64_t virt, int level) {
        return (virt >> (12 + 9 * (level - 1))) & 0x1ff;
    }

    void zero_frame(uint64_t frame) {
        for (uint64_t i{}; i < 512; ++i) {
            phys_to_virt(frame)[i] = 0;
        }
    }

    // Prints one letter per flag that is set, '-' where it isn't, e.g. "P W - A D - NX".
    void print_flags(uint64_t entry) {
        kprintf("%c %c %c %c %c %c %s",
                entry & PRESENT  ? 'P' : '-',
                entry & WRITABLE ? 'W' : '-',
                entry & USER     ? 'U' : '-',
                entry & ACCESSED ? 'A' : '-',
                entry & DIRTY    ? 'D' : '-',
                entry & HUGE     ? 'H' : '-',
                entry & NX       ? "NX" : "-");
    }

    const char* level_name(int level) {
        switch (level) {
            case 4: return "PML4";
            case 3: return "PDPT";
            case 2: return "PD  ";
            case 1: return "PT  ";
            default: return "????";
        }
    }

    uint64_t* next_table(uint64_t& entry) {
        if (entry & PRESENT) {
            if (entry & HUGE) {
                panic("entry is HUGE: cannot map");
            }
        }
        else {
            uint64_t frame = frames::alloc();
            zero_frame(frame);
            entry = frame | PRESENT | WRITABLE | USER;
        }

        return phys_to_virt(entry & ADDR_MASK);
    }

    void free_table(uint64_t table_phys, int level) { //HUGE pages ignored for now
        if (level == 4) {
            for (int i{}; i < 256; ++i) {
                uint64_t entry = phys_to_virt(table_phys)[i];
                if (entry & PRESENT) {
                    free_table(entry & ADDR_MASK, level - 1);
                }
            }
        }
        else {
            for (int i{}; i < 512; ++i) {
                uint64_t entry = phys_to_virt(table_phys)[i];
                if (entry & PRESENT) {
                    if (level == 1) {
                        frames::free(entry & ADDR_MASK);
                    }
                    else {
                        free_table(entry & ADDR_MASK, level - 1);
                    }
                }
            }
        }

        frames::free(table_phys);
    }
}

void paging::init(uint64_t hhdm_offset) {
    hhdm = hhdm_offset;
}

uint64_t paging::translate(uint64_t pml4, uint64_t virt) {
    uint64_t table = pml4;

    for (int level{4}; level >= 1; --level) {
        uint64_t entry = phys_to_virt(table)[index(virt, level)];

        if (entry & PRESENT) {
            if (entry & HUGE) {
                if (level == 3) {
                    return (entry & ADDR_MASK) + (virt & OFFSET_1GIB);
                }
                if (level == 2) {
                    return (entry & ADDR_MASK) + (virt & OFFSET_2MIB);
                }
            }
            table = (entry & ADDR_MASK);
        }
        else {
            return paging::NOT_MAPPED;
        }
    }

    return table + (virt & OFFSET_4KIB);
}

// Same walk as translate(), step for step, printing each level on the way.
void paging::dump(uint64_t virt) {
    kprintf("walk %lx\n", virt);
    uint64_t table = current();
    kprintf("  CR3 table at %lx\n", table);

    for (int level{4}; level >= 1; --level) {
        int i{index(virt, level)};
        uint64_t entry = phys_to_virt(table)[i];

        kprintf("  %s[%d] = %lx  ", level_name(level), i, entry);
        print_flags(entry);
        kprintf("\n");

        if (entry & PRESENT) {
            if (entry & HUGE) {
                if (level == 3) {
                    uint64_t phys = (entry & ADDR_MASK) + (virt & OFFSET_1GIB);
                    kprintf("  -> 1 GiB page, phys %lx\n", phys);
                    return; 
                }
                if (level == 2) {
                    uint64_t phys = (entry & ADDR_MASK) + (virt & OFFSET_2MIB);
                    kprintf("  -> 2 MiB page, phys %lx\n", phys);
                    return;
                }
            }
            table = (entry & ADDR_MASK);
        }
        else {
            kprintf("  -> not present, stop\n");
            return;
        }
    }

    uint64_t phys = table + (virt & OFFSET_4KIB);
    kprintf("  -> 4 KiB page, phys %lx\n", phys);
}

void paging::map_page(uint64_t pml4, uint64_t virt, uint64_t phys, uint64_t flags) {
    uint64_t* table = phys_to_virt(pml4);

    for (int level{4}; level >= 2; --level) {
        table = next_table(table[index(virt, level)]);
    }

    table = &table[index(virt, 1)];
    if (*table & PRESENT) {
        panic("page already mapped");
    }

    *table = phys | PRESENT | flags;
}

uint64_t paging::unmap_page(uint64_t pml4, uint64_t virt) {
    uint64_t table = pml4;

    for (int level{4}; level >= 2; --level) {
        uint64_t entry = phys_to_virt(table)[index(virt, level)];

        if (entry & PRESENT) {
            table = (entry & ADDR_MASK);
        }
        else {
            panic("page already unmapped");
        }
    }

    uint64_t* entry = &phys_to_virt(table)[index(virt, 1)];
    if (!(*entry & PRESENT)) {
        panic("page does not exist: cannot unmap");
    }
    uint64_t phys = *entry;
    *entry = 0;
    invlpg(virt);
    return phys & ADDR_MASK;
}

uint64_t paging::current() {
    return read_cr3() & ADDR_MASK;
}

void paging::prepare_kernel_half() {
    uint64_t* table = phys_to_virt(current());
    for (int entry{256}; entry < 512; ++entry) {
        next_table(table[entry]);
    }
}

uint64_t paging::new_address_space() {
    uint64_t frame = frames::alloc();
    zero_frame(frame);

    for (uint64_t entry{256}; entry < 512; ++entry) {
        phys_to_virt(frame)[entry] = phys_to_virt(current())[entry];
    }

    return frame;
}

void paging::destroy_address_space(uint64_t pml4) {
    free_table(pml4, 4);
}

void paging::switch_to(uint64_t pml4) {
    write_cr3(pml4);
}