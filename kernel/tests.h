#pragma once
#include <stdint.h>
#include "limine.h"

// Checks from the lessons. Each prints [PASS]/[FAIL] lines over serial.
namespace tests {
    void map_unmap(uint64_t hhdm);       // lesson 23: map_page / unmap_page
    void address_spaces(uint64_t hhdm);  // lesson 24: own PML4s, switching CR3
    void heap();                         // lesson 25: heap::alloc/free, new/delete
    void interrupts();                   // lesson 26: stubs, InterruptFrame, interrupt_dispatch
    void threads();                      // lesson 27: create, switch_to_next
    void thread_address_spaces(uint64_t hhdm);  // lesson 28: a PML4 table per thread
    void user_mode(uint64_t hhdm);              // lesson 29: threads in ring 3
    void syscalls(uint64_t hhdm);               // lesson 30: write and exit syscalls
    void processes(uint64_t hhdm);              // step 2: Process, Thread->proc, getpid
    void fault_isolation(uint64_t hhdm);        // step 3: kill faulting user programs & reclaim frames
    void demand_paging(uint64_t hhdm);          // step 4: demand-zero pages, stack growth, guard page
    void elf(uint64_t hhdm, const limine_module_response* modules);  // step 5: ELF loader
    [[noreturn]] void run_all(uint64_t hhdm, const limine_module_response* modules);   // run all tests and exit QEMU (make test)
}
