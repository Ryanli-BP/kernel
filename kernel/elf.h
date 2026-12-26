#pragma once

#include <stdint.h>
#include "process.h"

struct LoadedElf {
    Process* proc{};
    uint64_t entry{};
    uint64_t stack_top{};
};

namespace elf {
    // Loads an ELF64 executable from memory into a new Process (returns proc == nullptr on error).
    LoadedElf load(const void* data, uint64_t size, uint64_t hhdm);
}