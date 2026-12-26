#include "tests.h"
#include "frames.h"
#include "paging.h"
#include "print.h"
#include "heap.h"
#include "idt.h"
#include "timer.h"
#include "cpu.h"
#include "threads.h"
#include "process.h"
#include "elf.h"
#include "gdt.h"
#include "io.h"

extern "C" void kmain();

namespace {
    uint64_t passed{}, failed{};

    // Prints PASS/FAIL with both values so a failure shows what went wrong.
    void check_eq(const char* what, uint64_t got, uint64_t expected) {
        bool ok{got == expected};
        if (ok) ++passed; else ++failed;
        kprintf("[%s] %s: got %lx, expected %lx\n",
                ok ? "PASS" : "FAIL", what, got, expected);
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
    check_eq("2. frames used by first map", before - frames::free_count(), 3);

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
    paging::switch_to(limine);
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

namespace {
    // Each test thread fills rbx and r12-r15 with its own value, spins long
    // enough to be switched out, and checks the registers still hold it.
    struct Worker {
        volatile uint64_t rounds;   // how many times it checked
        volatile uint64_t bad;      // how often a register or local had changed
        volatile uint64_t local;    // address of one of its local variables
        uint64_t top;               // where its stack should start: right above its first frame
    };
    Worker workers[2];
    volatile bool workers_stop;

    void work(Worker& w, uint64_t value) {
        uint64_t local{value};
        w.local = addr(&local);
        while (!workers_stop) {
            uint64_t wrong{};
            asm volatile("mov %1, %%rbx\n mov %1, %%r12\n mov %1, %%r13\n mov %1, %%r14\n mov %1, %%r15\n"
                         "mov $200000, %%ecx\n"
                         "1: dec %%ecx\n jnz 1b\n"
                         "xor %1, %%rbx\n xor %1, %%r12\n xor %1, %%r13\n xor %1, %%r14\n xor %1, %%r15\n"
                         "or %%rbx, %0\n or %%r12, %0\n or %%r13, %0\n or %%r14, %0\n or %%r15, %0\n"
                         : "+a"(wrong) : "d"(value)
                         : "rbx", "rcx", "r12", "r13", "r14", "r15", "cc");
            if (wrong || local != value) w.bad = w.bad + 1;
            w.rounds = w.rounds + 1;
        }
        // A thread's function can't return yet, so a finished test thread
        // just waits out its turns.
        while (true) asm volatile("hlt");
    }

    void worker_a() { work(workers[0], 0xaaaaaaaaaaaaaaaa); }
    void worker_b() { work(workers[1], 0xbbbbbbbbbbbbbbbb); }

    // Create a thread, then peek at the frame create wrote for it. The new
    // thread goes right after the main thread, so one switch returns its
    // frame. Then keep switching (each thread keeps its frame) until the
    // circle is back at the main thread.
    InterruptFrame* create_and_peek(void (*entry)()) {
        ::threads::create(entry);
        InterruptFrame main_frame;
        InterruptFrame* first{::threads::switch_to_next(&main_frame)};
        InterruptFrame* f{first};
        while (f != &main_frame) f = ::threads::switch_to_next(f);
        return first;
    }

    void check_first_frame(const char* name, InterruptFrame* frame, void (*entry)()) {
        kprintf("%s's first frame:\n", name);
        check_eq("   rip = its function", frame->rip, addr(reinterpret_cast<void*>(entry)));
        check_eq("   rsp = right above the frame", frame->rsp, addr(frame) + sizeof(InterruptFrame));
        check_eq("   interrupts on in rflags", frame->rflags & 0x200, 0x200);
    }
}

void tests::threads() {
    kprintf("--- lesson 27: threads ---\n");

    // 1. With only the main thread, switch_to_next has nobody else to pick.
    InterruptFrame fake;
    check_eq("1. alone, switch_to_next returns the same frame",
             addr(::threads::switch_to_next(&fake)), addr(&fake));

    // 2. Two new threads run, and the main thread comes back.
    uint64_t mine{0x1234};
    InterruptFrame* first_a{create_and_peek(worker_a)};
    InterruptFrame* first_b{create_and_peek(worker_b)};
    workers[0].top = addr(first_a) + sizeof(InterruptFrame);
    workers[1].top = addr(first_b) + sizeof(InterruptFrame);
    check_first_frame("2. thread A", first_a, worker_a);
    check_first_frame("2. thread B", first_b, worker_b);
    uint64_t start{timer::ticks()};
    sti();
    while (timer::ticks() < start + 60) asm volatile("hlt");
    workers_stop = true;
    cli();
    check_eq("2. thread A ran", workers[0].rounds > 0, 1);
    check_eq("2. thread B ran", workers[1].rounds > 0, 1);
    check_eq("2. main thread came back with its local variable", mine, 0x1234);

    // 3. Being switched out never changed a thread's registers or locals.
    check_eq("3. thread A registers/locals changed", workers[0].bad, 0);
    check_eq("3. thread B registers/locals changed", workers[1].bad, 0);

    // 4. Each thread's local variable is inside its own 16 KiB stack.
    for (int i{}; i < 2; ++i) {
        const char* what{i == 0 ? "4. thread A's local inside its own stack"
                                : "4. thread B's local inside its own stack"};
        uint64_t local{workers[i].local}, top{workers[i].top};
        check_eq(what, local < top && local >= top - 16 * 1024, 1);
    }
}

namespace {
    // Each test thread records what it sees, once, then waits out its turns.
    struct Viewer {
        volatile uint64_t cr3;     // the page tables it ran with
        volatile uint64_t value;   // what it read at VIEW_ADDRESS
        volatile bool done;
    };
    Viewer viewers[3];
    constexpr uint64_t VIEW_ADDRESS{0x600000};

    void view(Viewer& v, bool read) {
        v.cr3 = paging::current();
        if (read) v.value = *reinterpret_cast<volatile uint64_t*>(VIEW_ADDRESS);
        v.done = true;
        while (true) asm volatile("hlt");
    }

    void viewer_default() { view(viewers[0], false); }
    void viewer_c() { view(viewers[1], true); }
    void viewer_d() { view(viewers[2], true); }

    // A new address space with one page at VIEW_ADDRESS holding value.
    uint64_t space_holding(uint64_t hhdm, uint64_t value) {
        uint64_t pml4{paging::new_address_space()};
        uint64_t phys{frames::alloc()};
        *at(phys + hhdm) = value;
        paging::map_page(pml4, VIEW_ADDRESS, phys, paging::WRITABLE | paging::NX);
        return pml4;
    }
}

void tests::thread_address_spaces(uint64_t hhdm) {
    kprintf("--- lesson 28: an address space per thread ---\n");
    uint64_t mine{paging::current()};
    uint64_t space_c{space_holding(hhdm, 0xc0c0)};
    uint64_t space_d{space_holding(hhdm, 0xd0d0)};

    ::threads::create(viewer_default);
    ::threads::create(viewer_c, process::create(space_c));
    ::threads::create(viewer_d, process::create(space_d));
    uint64_t start{timer::ticks()};
    sti();
    while (!(viewers[0].done && viewers[1].done && viewers[2].done) &&
           timer::ticks() < start + 100) {
        asm volatile("hlt");
    }
    cli();

    // 1. Without a pml4 argument, a thread uses the creator's page tables.
    check_eq("1. default: runs on the main thread's page tables", viewers[0].cr3, mine);

    // 2. Each thread runs on the page tables it was given...
    check_eq("2. thread C's CR3", viewers[1].cr3, space_c);
    check_eq("2. thread D's CR3", viewers[2].cr3, space_d);

    // 3. ...so the same address holds different values.
    check_eq("3. thread C reads 0x600000", viewers[1].value, 0xc0c0);
    check_eq("3. thread D reads 0x600000", viewers[2].value, 0xd0d0);

    // 4. The main thread came back on its own page tables, where nothing is
    //    mapped at that address.
    check_eq("4. main thread's CR3 after switching", paging::current(), mine);
    check_eq("4. 0x600000 in the main thread's tables",
             paging::translate(mine, VIEW_ADDRESS), paging::NOT_MAPPED);
}

namespace {
    extern "C" const uint8_t user_count[], user_count_end[];
    extern "C" const uint8_t user_bad[], user_bad_end[];
    extern "C" const uint8_t user_syscall_test[], user_syscall_test_end[];
    extern "C" const uint8_t user_getpid[], user_getpid_2[], user_getpid_end[];
    extern "C" const uint8_t user_demand_test[], user_demand_test_end[];
    extern "C" const uint8_t user_stack_overflow[], user_stack_overflow_end[];

    constexpr uint64_t U_CODE{0x400000}, U_DATA{0x401000}, U_STACK_TOP{0x800000};

    // The tests' own loader (main.cpp's load_program is private to main.cpp):
    // code page, data page with its first 8 bytes 0, stack page.
    uint64_t load_test_program(uint64_t hhdm, const uint8_t* start, const uint8_t* end) {
        uint64_t pml4{paging::new_address_space()};
        uint64_t code{frames::alloc()};
        volatile uint8_t* dest{reinterpret_cast<volatile uint8_t*>(code + hhdm)};
        for (const uint8_t* p{start}; p < end; ++p) *dest++ = *p;
        paging::map_page(pml4, U_CODE, code, paging::USER);
        uint64_t data{frames::alloc()};
        *at(data + hhdm) = 0;
        paging::map_page(pml4, U_DATA, data, paging::USER | paging::WRITABLE | paging::NX);
        paging::map_page(pml4, U_STACK_TOP - frames::SIZE, frames::alloc(),
                         paging::USER | paging::WRITABLE | paging::NX);
        return pml4;
    }

    // Creates a user thread and returns its first frame, by switching to it
    // and on around the list until the main thread is current again.
    InterruptFrame* create_user_and_peek(uint64_t pml4) {
        ::threads::create_user(U_CODE, U_STACK_TOP, process::create(pml4));
        InterruptFrame main_frame;
        InterruptFrame* first{::threads::switch_to_next(&main_frame)};
        InterruptFrame* f{first};
        while (f != &main_frame) f = ::threads::switch_to_next(f);
        return first;
    }

    // Wraps the timer handler and records the first frame that came from ring 3.
    idt::Handler real_timer;
    volatile uint64_t ring3_frame, ring3_cs, ring3_ss, ring3_rsp;
    void watch_timer(InterruptFrame* frame) {
        if ((frame->cs & 3) == 3 && !ring3_frame) {
            ring3_frame = addr(frame);
            ring3_cs = frame->cs;
            ring3_ss = frame->ss;
            ring3_rsp = frame->rsp;
        }
        real_timer(frame);
    }
}

void tests::user_mode(uint64_t hhdm) {
    kprintf("--- lesson 29: user mode ---\n");

    // 1. The PML4, PDPT and PD entries above a user page have USER.
    uint64_t space{load_test_program(hhdm, user_count, user_count_end)};
    uint64_t* pml4{reinterpret_cast<uint64_t*>(space + hhdm)};
    uint64_t* pdpt{reinterpret_cast<uint64_t*>((pml4[0] & 0x000ffffffffff000) + hhdm)};
    uint64_t* pd{reinterpret_cast<uint64_t*>((pdpt[0] & 0x000ffffffffff000) + hhdm)};
    check_eq("1. PML4 entry above 0x400000 has USER", pml4[0] & paging::USER, paging::USER);
    check_eq("1. PDPT entry above 0x400000 has USER", pdpt[0] & paging::USER, paging::USER);
    check_eq("1. PD entry above 0x400000 has USER", pd[2] & paging::USER, paging::USER);

    // 2. A user thread's first frame is for ring 3, and the program runs.
    InterruptFrame* first{create_user_and_peek(space)};
    check_eq("2. first frame: cs = USER_CODE", first->cs, gdt::USER_CODE);
    check_eq("2. first frame: ss = USER_DATA", first->ss, gdt::USER_DATA);

    real_timer = idt::set_handler(32, watch_timer);
    uint64_t start{timer::ticks()};
    sti();
    while (timer::ticks() < start + 30) asm volatile("hlt");
    cli();
    idt::set_handler(32, real_timer);
    uint64_t count{*at(paging::translate(space, U_DATA) + hhdm)};
    check_eq("2. the user program counted", count > 0, 1);

    // 3. Interrupted in ring 3: the CPU switched to the thread's kernel stack
    //    (tss.rsp[0] = its stack_top), so the frame lands just below stack_top,
    //    which is where its first frame was. The saved rsp is on its user stack.
    check_eq("3. interrupted frame: cs = USER_CODE", ring3_cs, gdt::USER_CODE);
    check_eq("3. interrupted frame: ss = USER_DATA", ring3_ss, gdt::USER_DATA);
    check_eq("3. frame just below the thread's stack_top", ring3_frame, addr(first));
    check_eq("3. saved rsp is on the user stack",
             ring3_rsp <= U_STACK_TOP && ring3_rsp > U_STACK_TOP - frames::SIZE, 1);
}

void tests::syscalls(uint64_t hhdm) {
    kprintf("--- lesson 30: syscalls ---\n");
    uint64_t before_load{frames::free_count()};
    uint64_t space{load_test_program(hhdm, user_syscall_test, user_syscall_test_end)};
    uint64_t user_frames{before_load - frames::free_count()};
    volatile uint64_t* results{reinterpret_cast<volatile uint64_t*>(
        paging::translate(space, U_DATA) + hhdm)};
    for (int i{}; i < 8; ++i) results[i] = 0;

    ::threads::create_user(U_CODE, U_STACK_TOP, process::create(space));
    uint64_t target_frames{frames::free_count() + user_frames};
    uint64_t start{timer::ticks()};
    sti();
    while (!results[6] && timer::ticks() < start + 100) asm volatile("hlt");
    // Read results while the process is still alive (before exit frees U_DATA).
    uint64_t r0{results[0]}, r1{results[1]}, r2{results[2]}, r3{results[3]}, r4{results[4]};
    uint64_t done{results[6]};
    results[7] = 1;   // release the thread to call exit(0)
    uint64_t after_exit{timer::ticks()};
    while (frames::free_count() != target_frames && timer::ticks() < after_exit + 50) {
        asm volatile("hlt");
    }
    cli();

    constexpr uint64_t ERR{static_cast<uint64_t>(-1)};
    check_eq("1. write returned byte count (13)", r0, 13);
    check_eq("2. write rejected kernel address", r1, ERR);
    check_eq("3. write rejected boundary-crossing range", r2, ERR);
    check_eq("4. unknown syscall returned -1", r3, ERR);
    check_eq("5. register rbx survived syscalls", r4, 0x12345678);
    check_eq("6. exit ran and all frames reclaimed", done == 1 && frames::free_count() == target_frames, 1);
}

void tests::processes(uint64_t hhdm) {
    kprintf("--- step 2: processes & getpid ---\n");
    check_eq("1. kernel process has pid 0", process::kernel()->pid, 0);
    check_eq("1. main thread belongs to kernel process",
             addr(::threads::current_process()), addr(process::kernel()));

    uint64_t before_load{frames::free_count()};
    uint64_t space_a{load_test_program(hhdm, user_getpid, user_getpid_end)};
    // Second stack page for a second thread inside process A.
    paging::map_page(space_a, U_STACK_TOP - 2 * frames::SIZE, frames::alloc(),
                     paging::USER | paging::WRITABLE | paging::NX);
    uint64_t space_b{load_test_program(hhdm, user_getpid, user_getpid_end)};
    uint64_t user_frames{before_load - frames::free_count()};

    volatile uint64_t* data_a{reinterpret_cast<volatile uint64_t*>(
        paging::translate(space_a, U_DATA) + hhdm)};
    volatile uint64_t* data_b{reinterpret_cast<volatile uint64_t*>(
        paging::translate(space_b, U_DATA) + hhdm)};
    for (int i{}; i < 5; ++i) data_a[i] = 0;
    for (int i{}; i < 5; ++i) data_b[i] = 0;

    Process* proc_a{process::create(space_a)};
    Process* proc_b{process::create(space_b)};
    uint64_t pid_a{proc_a->pid}, pid_b{proc_b->pid};
    check_eq("2. distinct sequential PIDs", pid_b, pid_a + 1);

    uint64_t entry2{U_CODE + static_cast<uint64_t>(user_getpid_2 - user_getpid)};
    ::threads::create_user(U_CODE, U_STACK_TOP, proc_a);
    ::threads::create_user(entry2, U_STACK_TOP - frames::SIZE, proc_a);
    ::threads::create_user(U_CODE, U_STACK_TOP, proc_b);
    uint64_t target_frames{frames::free_count() + user_frames};

    uint64_t start{timer::ticks()};
    sti();
    while (!(data_a[1] && data_a[3] && data_b[1]) && timer::ticks() < start + 100) {
        asm volatile("hlt");
    }
    uint64_t got_a1{data_a[0]}, got_a2{data_a[2]}, got_b{data_b[0]};
    data_a[4] = 1;   // release both threads in proc A to exit
    data_b[4] = 1;   // release proc B to exit
    uint64_t after_exit{timer::ticks()};
    while (frames::free_count() != target_frames && timer::ticks() < after_exit + 50) {
        asm volatile("hlt");
    }
    cli();

    check_eq("3. proc A thread 1 getpid", got_a1, pid_a);
    check_eq("4. proc A thread 2 shares same pid", got_a2, pid_a);
    check_eq("5. proc B thread getpid", got_b, pid_b);
    check_eq("6. all frames reclaimed after processes exited", frames::free_count(), target_frames);
}

void tests::fault_isolation(uint64_t hhdm) {
    kprintf("--- step 3: fault isolation & cleanup ---\n");
    uint64_t before_load{frames::free_count()};
    uint64_t space{load_test_program(hhdm, user_bad, user_bad_end)};
    uint64_t user_frames{before_load - frames::free_count()};
    check_eq("1. load_test_program allocated frames", user_frames > 0, 1);

    ::threads::create_user(U_CODE, U_STACK_TOP, process::create(space));
    uint64_t target_frames{frames::free_count() + user_frames};
    uint64_t start{timer::ticks()};
    sti();
    while (frames::free_count() != target_frames && timer::ticks() < start + 100) {
        asm volatile("hlt");
    }
    cli();

    check_eq("2. kernel survived user_bad page fault & reclaimed all frames",
             frames::free_count(), target_frames);
}

void tests::demand_paging(uint64_t hhdm) {
    kprintf("--- step 4: demand paging & stack growth ---\n");
    constexpr uint64_t STACK_BOTTOM{0x7f0000};
    constexpr uint64_t DATA_REGION{0x600000};
    constexpr uint64_t DATA_END{0x604000};
    constexpr uint64_t RW_USER{paging::USER | paging::WRITABLE | paging::NX};

    // Build an address space with ONLY code and results page (no stack mapped up front!).
    uint64_t before_load{frames::free_count()};
    uint64_t space{paging::new_address_space()};
    uint64_t code{frames::alloc()};
    volatile uint8_t* dest{reinterpret_cast<volatile uint8_t*>(code + hhdm)};
    for (const uint8_t* p{user_demand_test}; p < user_demand_test_end; ++p) *dest++ = *p;
    paging::map_page(space, U_CODE, code, paging::USER);
    uint64_t data{frames::alloc()};
    paging::zero_frame(data);
    paging::map_page(space, U_DATA, data, RW_USER);
    uint64_t initial_frames{before_load - frames::free_count()};

    volatile uint64_t* results{reinterpret_cast<volatile uint64_t*>(data + hhdm)};
    Process* proc{process::create(space)};
    process::add_region(proc, STACK_BOTTOM, U_STACK_TOP, RW_USER);
    process::add_region(proc, DATA_REGION, DATA_END, RW_USER);
    ::threads::create_user(U_CODE, U_STACK_TOP, proc);
    uint64_t target_frames{frames::free_count() + initial_frames};

    uint64_t start{timer::ticks()};
    sti();
    while (!results[3] && timer::ticks() < start + 100) asm volatile("hlt");
    uint64_t r0{results[0]}, r1{results[1]}, r2{results[2]};
    uint64_t mapped_stack{paging::translate(space, 0x7fd000) != paging::NOT_MAPPED};
    results[4] = 1;   // release to exit(0)
    uint64_t after_exit{timer::ticks()};
    while (frames::free_count() != target_frames && timer::ticks() < after_exit + 50) {
        asm volatile("hlt");
    }
    cli();

    check_eq("1. stack grew across 3 unmapped pages", r0, 0x2222);
    check_eq("1. deep stack page 0x7fd000 was mapped on demand", mapped_stack, 1);
    check_eq("2. demand-paged read returned zeroed memory", r1, 0);
    check_eq("3. demand-paged write/read persisted", r2, 0xcafebabe);
    check_eq("4. all initial + demand-paged frames reclaimed on exit", frames::free_count(), target_frames);

    // 5. Guard page: writing below STACK_BOTTOM kills the process without panicking.
    uint64_t before_guard{frames::free_count()};
    uint64_t guard_space{load_test_program(hhdm, user_stack_overflow, user_stack_overflow_end)};
    uint64_t guard_frames{before_guard - frames::free_count()};
    Process* guard_proc{process::create(guard_space)};
    process::add_region(guard_proc, STACK_BOTTOM, U_STACK_TOP, RW_USER);
    ::threads::create_user(U_CODE, U_STACK_TOP, guard_proc);
    uint64_t guard_target{frames::free_count() + guard_frames};

    start = timer::ticks();
    sti();
    while (frames::free_count() != guard_target && timer::ticks() < start + 100) {
        asm volatile("hlt");
    }
    cli();
    check_eq("5. guard page overflow killed process & reclaimed frames", frames::free_count(), guard_target);
}

void tests::elf(uint64_t hhdm, const limine_module_response* modules) {
    kprintf("--- step 5: ELF loader ---\n");
    const char bogus[] = "not an elf";
    check_eq("1. invalid ELF rejected", elf::load(bogus, sizeof(bogus), hhdm).proc == nullptr, 1);
    check_eq("2. Limine provided boot module", modules != nullptr && modules->module_count >= 1, 1);
    if (!modules || modules->module_count == 0) return;

    limine_file* mod{modules->modules[0]};
    uint64_t before_load{frames::free_count()};
    LoadedElf loaded{elf::load(mod->address, mod->size, hhdm)};
    check_eq("3. hello.elf loaded", loaded.proc != nullptr, 1);
    check_eq("3. entry point in user space", loaded.entry >= 0x400000 && loaded.entry < 0x800000, 1);
    if (!loaded.proc) return;

    ::threads::create_user(loaded.entry, loaded.stack_top, loaded.proc);
    uint64_t start{timer::ticks()};
    sti();
    while (frames::free_count() != before_load && timer::ticks() < start + 100) {
        asm volatile("hlt");
    }
    cli();
    check_eq("4. hello.elf ran, exited, and reclaimed all frames", frames::free_count(), before_load);
}

[[noreturn]] void tests::run_all(uint64_t hhdm, const limine_module_response* modules) {
    passed = 0;
    failed = 0;
    map_unmap(hhdm);
    address_spaces(hhdm);
    heap();
    interrupts();
    threads();
    thread_address_spaces(hhdm);
    user_mode(hhdm);
    syscalls(hhdm);
    processes(hhdm);
    fault_isolation(hhdm);
    demand_paging(hhdm);
    elf(hhdm, modules);
    kprintf("\n=== tests: %lu passed, %lu failed ===\n", passed, failed);
    outb(0xf4, failed == 0 ? 0x10 : 0x11);   // QEMU isa-debug-exit: 0x10 -> status 33 (pass)
    halt();
}
