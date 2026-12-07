#pragma once

#include <stdint.h>

namespace paging{
    constexpr uint64_t NOT_MAPPED{~0ull};
    void init(uint64_t hhdm_offset);
    uint64_t translate(uint64_t virt);
    void dump(uint64_t virt);
}