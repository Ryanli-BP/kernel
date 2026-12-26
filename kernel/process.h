#pragma once

#include <stdint.h>



struct Region {
    uint64_t start;
    uint64_t end;
    uint64_t flags;
};

struct Process {
    uint64_t pid;
    uint64_t pml4;
    uint64_t thread_count{0};
    static constexpr uint64_t MAX_REGIONS{16};
    Region regions[MAX_REGIONS]{};
    uint64_t region_count{0};
};

namespace process {
    void init();
    Process* kernel();
    Process* create(uint64_t pml4);
    void destroy(Process* proc);

    void add_region(Process* proc, uint64_t start, uint64_t end, uint64_t flags);
    const Region* find_region(const Process* proc, uint64_t addr);
}