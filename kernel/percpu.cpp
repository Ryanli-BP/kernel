#include "percpu.h"
#include "cpu.h"

namespace {
    constexpr uint32_t KERNEL_GS_BASE{0xC0000102};
    PerCpu per_cpu;   // one copy: one core for now
}

void percpu::init() {
    wrmsr(KERNEL_GS_BASE, reinterpret_cast<uint64_t>(&per_cpu));
}

void percpu::set_kernel_stack(uint64_t top) {
    per_cpu.kernel_stack = top;
}