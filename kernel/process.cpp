#include "process.h"
#include "paging.h"

namespace {
    Process kernel_proc{0, 0};
    uint64_t next_pid{1};
}

void process::init() {
    kernel_proc.pml4 = paging::current();
}

Process* process::kernel() {
    return &kernel_proc;
}

Process* process::create(uint64_t pml4) {
    return new Process{next_pid++, pml4};
}