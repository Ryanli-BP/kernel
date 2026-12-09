#include "heap.h"
#include "paging.h"
#include "frames.h"
#include "panic.h"
#include <stdint.h>

namespace {
    constexpr uint64_t HEAP_START{0xffffd00000000000};
    constexpr uint64_t HEADER{16};
    constexpr uint64_t PAGE_SIZE{4096};
    uint64_t heap_end{HEAP_START};

    struct Block { 
        uint64_t size; 
        bool free; 
    };
    static_assert(sizeof(Block) == 16);

    Block* block_at(uint64_t addr) {
        return reinterpret_cast<Block*>(addr);
    }

    void grow(uint64_t bytes) {
        uint64_t amount = (bytes + PAGE_SIZE - 1) / PAGE_SIZE;
        uint64_t start{heap_end};

        for (uint64_t i{}; i < amount; ++i) {
            paging::map_page(paging::current(), heap_end, frames::alloc(), paging::WRITABLE | paging::NX);
            heap_end += PAGE_SIZE;
        }

        *block_at(start) = Block{amount * PAGE_SIZE, true};
    }

    void* get_chunk(uint64_t ptr, size_t needed) {
        Block* block = block_at(ptr);
        uint64_t leftover = block->size - needed;

        if (leftover >= 32) {
            block->size = needed;
            *block_at(ptr + needed) = Block{leftover, true};
        }
        block->free = false;

        return reinterpret_cast<void*>(ptr + HEADER);
    }
}

void* heap::alloc(size_t size) {
    if (size == 0) {
        size = 1;
    }
    
    size_t needed = HEADER + ((size + 15) & ~15ull);
    uint64_t ptr{HEAP_START};

    while (ptr < heap_end) {
        Block* block = block_at(ptr);
        if (block->free) {
            uint64_t next = ptr + block->size;
            while (next < heap_end && block_at(next)->free) {
                block->size += block_at(next)->size;
                next = ptr + block->size;
            }
            if (block->size >= needed) {
                return get_chunk(ptr, needed);
            }
        }
        ptr += block->size;
    }

    grow(needed);
    return get_chunk(ptr, needed);
}

void heap::free(void* ptr) {
    if (!ptr) {
        return;
    }

    Block* header = static_cast<Block*>(ptr) - 1;
    if (header->free) {
        panic("heap: double free");
    }
    header->free = true;
   
}