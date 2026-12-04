#include "frames.h"
#include "panic.h"

namespace {
    uint64_t hhdm{};
    uint64_t head{};
    uint64_t count{};

    uint64_t* phys_to_virt(uint64_t physical) {
        return reinterpret_cast<uint64_t*>(physical + hhdm);
    }
}

void frames::init(limine_memmap_response* memmap, uint64_t hhdm_offset) {
    hhdm = hhdm_offset;
    for (uint64_t i{}; i < memmap->entry_count; ++i) {
        limine_memmap_entry* entry{memmap->entries[i]};

        if (entry->type == LIMINE_MEMMAP_USABLE) {
            for (uint64_t frame{entry->base}; frame < (entry->base + entry->length); frame += frames::SIZE) {
                if (frame == 0) {
                    continue;
                }

                free(frame);
            }
        }
    }
}

uint64_t frames::alloc() {
    if (head == 0) {
        panic("out of physical memory");
    } 
    
    uint64_t frame{head};
    head = *phys_to_virt(frame);
    --count;
    return frame;
}

void frames::free(uint64_t frame) {
    *phys_to_virt(frame) = head;
    head = frame;
    ++count;
}

uint64_t frames::free_count() {
    return count;
}

