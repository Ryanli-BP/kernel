#include "heap.h"
#include <stddef.h>

void* operator new(size_t size) {
    return heap::alloc(size);
}
void* operator new[](size_t size) {
   return heap::alloc(size);
}
void operator delete(void* ptr) noexcept {
    heap::free(ptr);
}
void operator delete[](void* ptr) noexcept {
    heap::free(ptr);
}
void operator delete(void* ptr, size_t) noexcept {
    heap::free(ptr);
}
void operator delete[](void* ptr, size_t) noexcept {
    heap::free(ptr);
}