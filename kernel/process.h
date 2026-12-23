#pragma once

#include <stdint.h>

struct Process {
    uint64_t pid;
    uint64_t pml4;
};

namespace process {
    void init();
    Process* kernel();
    Process* create(uint64_t pml4);
}