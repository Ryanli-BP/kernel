#pragma once
#include <stdint.h>
#include "limine.h"

namespace frames{
    constexpr uint64_t SIZE{4096};
    void init(limine_memmap_response* memmap, uint64_t hhdm_offset);
    uint64_t alloc();
    void free(uint64_t frame);
    uint64_t free_count();
}