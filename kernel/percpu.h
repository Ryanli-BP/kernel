#pragma once
#include <stdint.h>
#include <stddef.h>

// Values that are different on each CPU core. syscall_entry reaches them
// through gs (%gs:0, %gs:8), so these offsets must not change.
struct PerCpu {
    uint64_t kernel_stack;  // offset 0: stack_top of the thread running on this core
    uint64_t user_rsp;      // offset 8: syscall_entry saves the user thread's rsp here
};
static_assert(offsetof(PerCpu, kernel_stack) == 0);
static_assert(offsetof(PerCpu, user_rsp) == 8);

namespace percpu {
    void init();                          // put this core's struct address in KERNEL_GS_BASE
    void set_kernel_stack(uint64_t top);  // called on every thread switch
}