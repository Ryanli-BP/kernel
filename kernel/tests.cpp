#include "tests.h"
#include "frames.h"
#include "paging.h"
#include "print.h"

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
