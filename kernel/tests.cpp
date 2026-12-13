#include "tests.h"
#include "frames.h"
#include "paging.h"
#include "print.h"
#include "heap.h"
#include "idt.h"
#include "timer.h"
#include "cpu.h"

extern "C" void kmain();

namespace {
    // Prints PASS/FAIL with both values so a failure shows what went wrong.
    void check_eq(const char* what, uint64_t got, uint64_t expected) {
        kprintf("[%s] %s: got %lx, expected %lx\n",
                got == expected ? "PASS" : "FAIL", what, got, expected);
    }

    volatile uint64_t* at(uint64_t virt) {
        return reinterpret_cast<volatile uint64_t*>(virt);
    }
}

void tests::map_unmap(uint64_t hhdm) {
    kprintf("--- lesson 23: map_page / unmap_page ---\n");
    constexpr uint64_t V{0xffffc00000000000};
    constexpr uint64_t PAGE{frames::SIZE};
    uint64_t pml4{paging::current()};

    // 1. Nothing is mapped at V yet.
    check_eq("1. translate(V) before mapping", paging::translate(pml4, V), paging::NOT_MAPPED);

    // 2. Map V; the first page costs 1 frame + 3 new tables.
    uint64_t before{frames::free_count()};
    uint64_t phys{frames::alloc()};
    paging::map_page(pml4, V, phys, paging::WRITABLE | paging::NX);
    check_eq("2. translate(V)", paging::translate(pml4, V), phys);
    check_eq("2. frames used by first map", before - frames::free_count(), 4);

    // 3. One frame, two virtual addresses.
    *at(V) = 0xdeadbeef;
    check_eq("3. write via V, read via HHDM", *at(phys + hhdm), 0xdeadbeef);

    // 4. The next page reuses all three tables.
    before = frames::free_count();
    uint64_t phys2{frames::alloc()};
    paging::map_page(pml4, V + PAGE, phys2, paging::WRITABLE | paging::NX);
    check_eq("4. translate(V + 0x1000)", paging::translate(pml4, V + PAGE), phys2);
    check_eq("4. translate(V) unchanged", paging::translate(pml4, V), phys);
    check_eq("4. frames used by second map", before - frames::free_count(), 1);

    // 5. Upper levels P W, last level P W ... NX.
    paging::dump(V);

    // 6. Mapping V twice should panic. Uncomment to see it once.
    // paging::map_page(pml4, V, phys, paging::WRITABLE);

    // 7. Unmap V.
    check_eq("7. unmap_page(V) returns", paging::unmap_page(pml4, V), phys);
    check_eq("7. translate(V) after unmap", paging::translate(pml4, V), paging::NOT_MAPPED);
    check_eq("7. translate(V + 0x1000) still mapped", paging::translate(pml4, V + PAGE), phys2);

    // 8. Reading V should now page-fault and panic, which stops the kernel.
    //    Uncomment to see it once.
    // kprintf("8. reading V after unmap, expecting a page fault...\n");
    // kprintf("[FAIL] 8. read succeeded and returned %lx\n", *at(V));
}

void tests::address_spaces(uint64_t hhdm) {
    kprintf("--- lesson 24: address spaces ---\n");
    constexpr uint64_t W{0xffffc80000000000};    // PML4 index 400
    constexpr uint64_t LOW{0x400000};            // lower half
    const uint64_t kmain_addr{reinterpret_cast<uint64_t>(&kmain)};
    uint64_t limine{paging::current()};

    // 1. prepare_kernel_half() fills every empty upper-half PML4 entry, one frame each.
    uint64_t* limine_pml4{reinterpret_cast<uint64_t*>(limine + hhdm)};
    uint64_t present_before{};
    for (int i{256}; i < 512; ++i) {
        if (limine_pml4[i] & paging::PRESENT) ++present_before;
    }
    uint64_t before{frames::free_count()};
    paging::prepare_kernel_half();
    check_eq("1. frames used by prepare_kernel_half", before - frames::free_count(), 256 - present_before);
    uint64_t present_after{};
    for (int i{256}; i < 512; ++i) {
        if (limine_pml4[i] & paging::PRESENT) ++present_after;
    }
    check_eq("1. upper-half PML4 entries present", present_after, 256);

    // 3 (before switching): what the kernel half should look like.
    uint64_t kmain_phys{paging::translate(limine, kmain_addr)};

    // 2. Switch to a fresh address space. If this resets QEMU, see "If it goes wrong".
    uint64_t a{paging::new_address_space()};
    kprintf("2. switching to a = %lx...\n", a);
    paging::switch_to(a);
    kprintf("2. still alive\n");
    check_eq("2. current() == a", paging::current(), a);

    // 3. The kernel half looks the same.
    check_eq("3. translate(a, &kmain)", paging::translate(a, kmain_addr), kmain_phys);
    check_eq("3. translate(a, hhdm + 0x12345)", paging::translate(a, hhdm + 0x12345), 0x12345);
    check_eq("3. translate(a, 0x1000)", paging::translate(a, 0x1000), paging::NOT_MAPPED);

    // 4. Shared upper half: map W in a only, read it from b.
    uint64_t b{paging::new_address_space()};
    uint64_t fw{frames::alloc()};
    paging::map_page(a, W, fw, paging::WRITABLE | paging::NX);
    *at(W) = 0x1111;
    paging::switch_to(b);
    check_eq("4. read W while in b", *at(W), 0x1111);
    paging::switch_to(a);

    // 5 + 6. Separate lower halves: same address, different frames.
    uint64_t f1{frames::alloc()};
    uint64_t f2{frames::alloc()};
    paging::map_page(a, LOW, f1, paging::WRITABLE | paging::NX);
    paging::map_page(b, LOW, f2, paging::WRITABLE | paging::NX);   // b is not active
    check_eq("6. translate(a, 0x400000)", paging::translate(a, LOW), f1);
    check_eq("6. translate(b, 0x400000)", paging::translate(b, LOW), f2);

    *at(LOW) = 0xAAAA;                  // in a
    paging::switch_to(b);
    *at(LOW) = 0xBBBB;                  // in b
    check_eq("5. read 0x400000 in b", *at(LOW), 0xBBBB);
    paging::switch_to(a);
    check_eq("5. read 0x400000 back in a", *at(LOW), 0xAAAA);
}


namespace {
    uint64_t addr(void* p) { return reinterpret_cast<uint64_t>(p); }

    // Byte loops go through volatile so clang can't turn them into memset
    // calls (we have no memset).
    void fill(void* p, uint64_t n, uint8_t value) {
        volatile uint8_t* b = static_cast<volatile uint8_t*>(p);
        for (uint64_t i{}; i < n; ++i) b[i] = static_cast<uint8_t>(value + i);
    }

    bool holds(void* p, uint64_t n, uint8_t value) {
        volatile uint8_t* b = static_cast<volatile uint8_t*>(p);
        for (uint64_t i{}; i < n; ++i)
            if (b[i] != static_cast<uint8_t>(value + i)) return false;
        return true;
    }

    // xorshift64: a tiny deterministic random generator for the stress test.
    uint64_t rng_state{0x2545f4914f6cdd1d};
    uint64_t rng() {
        rng_state ^= rng_state << 13;
        rng_state ^= rng_state >> 7;
        rng_state ^= rng_state << 17;
        return rng_state;
    }

    struct Point { uint64_t x, y, z; };

    // Stress-test state. Global (so zeroed in .bss): zeroing a local array
    // makes clang call memset, which the kernel doesn't have yet.
    constexpr int SLOTS{64};
    void* slot[SLOTS];
    uint64_t len[SLOTS];
    uint8_t pat[SLOTS];
}

void tests::heap() {
    kprintf("--- lesson 25: kernel heap ---\n");
    constexpr uint64_t HEAP_START{0xffffd00000000000};

    // 1. First allocation: non-null, 16-aligned, inside the heap, writable.
    void* a{heap::alloc(24)};
    check_eq("1. alloc(24) non-null", a != nullptr, 1);
    check_eq("1. alloc(24) 16-aligned", addr(a) % 16, 0);
    check_eq("1. alloc(24) >= HEAP_START", addr(a) >= HEAP_START, 1);
    fill(a, 24, 0x11);
    check_eq("1. all 24 bytes writable", holds(a, 24, 0x11), 1);

    // 2. A second block doesn't overlap: at least 16 header + 32 data further.
    void* b{heap::alloc(24)};
    check_eq("2. second alloc(24) >= first + 48", addr(b) >= addr(a) + 48, 1);
    fill(b, 24, 0x22);
    check_eq("2. first block untouched", holds(a, 24, 0x11), 1);

    // 3. First fit: freeing a and asking again gives a back.
    heap::free(a);
    void* a2{heap::alloc(24)};
    check_eq("3. realloc after free returns same pointer", addr(a2), addr(a));
    heap::free(a2);
    heap::free(b);

    // 4. Merging: x and y free side by side make room for 128 bytes at x.
    void* x{heap::alloc(64)};
    void* y{heap::alloc(64)};
    void* z{heap::alloc(64)};
    heap::free(x);
    heap::free(y);
    void* xy{heap::alloc(128)};
    check_eq("4. alloc(128) reuses merged x+y", addr(xy), addr(x));
    heap::free(xy);
    heap::free(z);

    // 5. Growing: 10000 bytes needs 16 + 10000 = 10016 -> 3 new pages
    //    (the page table covering the heap already exists).
    uint64_t before{frames::free_count()};
    void* big{heap::alloc(10000)};
    check_eq("5. frames used by alloc(10000)", before - frames::free_count(), 3);
    fill(big, 10000, 0x55);
    check_eq("5. all 10000 bytes writable", holds(big, 10000, 0x55), 1);
    heap::free(big);

    // 6. new / delete for a struct and an array.
    Point* p{new Point{1, 2, 3}};
    check_eq("6. new Point in heap", addr(p) >= HEAP_START, 1);
    check_eq("6. new Point fields", p->x + p->y * 10 + p->z * 100, 321);
    uint64_t* arr{new uint64_t[100]};
    for (uint64_t i{}; i < 100; ++i) arr[i] = i * i;
    uint64_t sum{};
    for (uint64_t i{}; i < 100; ++i) sum += arr[i];
    check_eq("6. new[] array sum of squares 0..99", sum, 328350);
    delete p;
    delete[] arr;

    // 7. Double free panics. Uncomment to see it, then comment it out again.
    // void* d{heap::alloc(8)};
    // heap::free(d);
    // heap::free(d);

    // 8. Stress: random allocs/frees, each block filled with its own pattern.
    //    Checked on every free and once more at the end.
    uint64_t bad{};
    for (int i{}; i < 5000; ++i) {
        int s{static_cast<int>(rng() % SLOTS)};
        if (slot[s]) {
            if (!holds(slot[s], len[s], pat[s])) ++bad;
            heap::free(slot[s]);
            slot[s] = nullptr;
        } else {
            len[s] = 1 + rng() % 3000;
            pat[s] = static_cast<uint8_t>(rng());
            slot[s] = heap::alloc(len[s]);
            if (addr(slot[s]) % 16 != 0) ++bad;
            fill(slot[s], len[s], pat[s]);
        }
    }
    for (int s{}; s < SLOTS; ++s) {
        if (!slot[s]) continue;
        if (!holds(slot[s], len[s], pat[s])) ++bad;
        heap::free(slot[s]);
    }
    check_eq("8. stress: corrupted or misaligned blocks", bad, 0);
}

namespace {
    // What the test handlers saw, for the checks to read afterwards.
    volatile uint64_t seen_vector, seen_error, seen_rip;

    void record(InterruptFrame* frame) {
        seen_vector = frame->vector;
        seen_error = frame->error_code;
        seen_rip = frame->rip;
    }

    void set_rax(InterruptFrame* frame) {
        frame->rax = 0x99;
    }

    // "mov %ax, %ds" is 2 bytes long: skip it so execution carries on.
    void skip_bad_ds(InterruptFrame* frame) {
        record(frame);
        frame->rip += 2;
    }
}

void tests::interrupts() {
    kprintf("--- lesson 26: interrupt stubs ---\n");

    // 1. int3 arrives as vector 3, fake error code 0, rip just after int3.
    idt::Handler old_breakpoint{idt::set_handler(3, record)};
    uint64_t after_int3;
    asm volatile("int3\n"
                 "1: lea 1b(%%rip), %0" : "=r"(after_int3) : : "memory");
    check_eq("1. vector", seen_vector, 3);
    check_eq("1. error code", seen_error, 0);
    check_eq("1. rip is just after int3", seen_rip, after_int3);

    // 2. r8-r15 survive an interrupt.
    uint64_t regs[8];
    for (uint64_t i{}; i < 8; ++i) regs[i] = 0x1111111111111111 * (i + 1);
    asm volatile("mov 0(%0), %%r8\n   mov 8(%0), %%r9\n   mov 16(%0), %%r10\n mov 24(%0), %%r11\n"
                 "mov 32(%0), %%r12\n mov 40(%0), %%r13\n mov 48(%0), %%r14\n mov 56(%0), %%r15\n"
                 "int3\n"
                 "mov %%r8, 0(%0)\n   mov %%r9, 8(%0)\n   mov %%r10, 16(%0)\n mov %%r11, 24(%0)\n"
                 "mov %%r12, 32(%0)\n mov %%r13, 40(%0)\n mov %%r14, 48(%0)\n mov %%r15, 56(%0)\n"
                 : : "D"(regs)
                 : "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15", "memory");
    uint64_t changed{};
    for (uint64_t i{}; i < 8; ++i) {
        if (regs[i] != 0x1111111111111111 * (i + 1)) ++changed;
    }
    check_eq("2. r8-r15 changed by an interrupt", changed, 0);

    // 3. Writing frame->rax changes rax in the interrupted code.
    idt::set_handler(3, set_rax);
    uint64_t rax{7};
    asm volatile("int3" : "+a"(rax) : : "memory");
    check_eq("3. rax after the handler set frame->rax", rax, 0x99);
    idt::set_handler(3, old_breakpoint);

    // 4. A real error code: segment 0x1230 is past the end of the GDT, so
    //    loading it causes a general protection fault with that error code.
    idt::Handler old_gp{idt::set_handler(13, skip_bad_ds)};
    asm volatile("mov $0x1230, %%ax\n"
                 "mov %%ax, %%ds" : : : "rax", "memory");
    idt::set_handler(13, old_gp);
    check_eq("4. general protection vector", seen_vector, 13);
    check_eq("4. general protection error code", seen_error, 0x1230);

    // 5. The timer ticks through the new path.
    uint64_t start{timer::ticks()};
    sti();
    while (timer::ticks() < start + 3) asm volatile("hlt");
    cli();
    check_eq("5. timer ticked 3 times", timer::ticks() >= start + 3, 1);
}
