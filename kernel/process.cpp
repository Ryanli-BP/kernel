#include "process.h"
#include "paging.h"
#include "panic.h"

namespace {
    Process kernel_proc{.pid = 0, .pml4 = 0, .thread_count = 1};
    uint64_t next_pid{1};
}

void process::init() {
    kernel_proc.pml4 = paging::current();
}

Process* process::kernel() {
    return &kernel_proc;
}

Process* process::create(uint64_t pml4) {
    return new Process{.pid = next_pid++, .pml4 = pml4};
}

void process::destroy(Process* proc) {
    paging::destroy_address_space(proc->pml4);
    delete proc;
}

void process::add_region(Process* proc, uint64_t start, uint64_t end, uint64_t flags) {
    if (proc->region_count >= Process::MAX_REGIONS) {
        panic("Regions exceeded for process %ld", proc->pid);
    }
    proc->regions[proc->region_count++] = Region{.start = start, .end = end, .flags = flags};
}

const Region* process::find_region(const Process* proc, uint64_t addr) {
    for (int i{}; i < proc->region_count; ++i) {
        if (addr >= proc->regions[i].start && addr < proc->regions[i].end) {
            return &proc->regions[i];
        } 
    }

    return nullptr;
}