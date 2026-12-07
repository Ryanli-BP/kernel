#include "paging.h"
#include "cpu.h"
#include "print.h"

namespace {
    uint64_t hhdm{};

    constexpr uint64_t PRESENT{1ull};
    constexpr uint64_t WRITABLE{1ull << 1};
    constexpr uint64_t USER{1ull << 2};
    constexpr uint64_t ACCESSED{1ull << 5};
    constexpr uint64_t DIRTY{1ull << 6};
    constexpr uint64_t HUGE{1ull << 7};
    constexpr uint64_t NX{1ull << 63};
    constexpr uint64_t ADDR_MASK{0x000ffffffffff000};

    uint64_t* phys_to_virt(uint64_t physical) {
        return reinterpret_cast<uint64_t*>(physical + hhdm);
    }

    int index(uint64_t virt, int level) {
        return (virt >> (12 + 9 * (level - 1))) & 0x1ff;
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
}

void paging::init(uint64_t hhdm_offset) {
    hhdm = hhdm_offset;
}

uint64_t paging::translate(uint64_t virt) {
    uint64_t table = read_cr3() & ADDR_MASK;

    for (int level{4}; level >= 1; --level) {
        uint64_t entry = phys_to_virt(table)[index(virt, level)];

        if (entry & PRESENT) {
            if (entry & HUGE) {
                if (level == 3) {
                    return (entry & ADDR_MASK) + (virt & ((1ull << 30) - 1));
                }
                if (level == 2) {
                    return (entry & ADDR_MASK) + (virt & ((1ull << 21) - 1));
                }
            }
            table = (entry & ADDR_MASK);
        }
        else {
            return paging::NOT_MAPPED;
        }
    }

    return table + (virt & ((1ull << 12) - 1));
}

// Same walk as translate(), step for step, printing each level on the way.
void paging::dump(uint64_t virt) {
    kprintf("walk %lx\n", virt);
    uint64_t table = read_cr3() & ADDR_MASK;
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
                    uint64_t phys = (entry & ADDR_MASK) + (virt & ((1ull << 30) - 1));
                    kprintf("  -> 1 GiB page, phys %lx\n", phys);
                    return;
                }
                if (level == 2) {
                    uint64_t phys = (entry & ADDR_MASK) + (virt & ((1ull << 21) - 1));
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

    uint64_t phys = table + (virt & ((1ull << 12) - 1));
    kprintf("  -> 4 KiB page, phys %lx\n", phys);
}
