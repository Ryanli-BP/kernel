#pragma once

#include <stdint.h>

struct Process {
    uint64_t pid;
    uint64_t pml4;
    uint64_t thread_count{0};
};

namespace process {
    void init();
    Process* kernel();
    Process* create(uint64_t pml4);
    void destroy(Process* proc);
}