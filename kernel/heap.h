#pragma once
#include <stddef.h>

namespace heap {
    void* alloc(size_t size);   // size usable bytes, 16-byte aligned; never null
    void free(void* ptr);       // ptr from alloc, or nullptr
}