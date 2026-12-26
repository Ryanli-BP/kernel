#pragma once

#include <stdint.h>

namespace paging{
    constexpr uint64_t PRESENT{1ull};
    constexpr uint64_t WRITABLE{1ull << 1};
    constexpr uint64_t USER{1ull << 2};
    constexpr uint64_t ACCESSED{1ull << 5};
    constexpr uint64_t DIRTY{1ull << 6};
    constexpr uint64_t HUGE{1ull << 7};
    constexpr uint64_t NX{1ull << 63};

    constexpr uint64_t NOT_MAPPED{~0ull};
    void init(uint64_t hhdm_offset);
    void zero_frame(uint64_t frame);
    uint64_t translate(uint64_t pml4, uint64_t virt);
    void dump(uint64_t virt);

    void map_page(uint64_t pml4, uint64_t virt, uint64_t phys, uint64_t flags);
    uint64_t unmap_page(uint64_t pml4, uint64_t virt);  // returns the physical address it was mapped to

    uint64_t current();  // the active PML4
    void prepare_kernel_half();
    uint64_t new_address_space();
    void switch_to(uint64_t pml4);
    void destroy_address_space(uint64_t pml4);
}