# my-kernel

A small x86-64 kernel written from scratch in C++, built one step at a time
while learning how operating systems work.

The long-term goal: replace the kernel's page-replacement policy (which page
to evict when memory is full) with a small **learned model**, and measure
whether it beats classic policies like LRU and Clock on real workloads.

It boots with the [Limine](https://github.com/limine-bootloader/limine)
bootloader and runs in QEMU.

## Status

**Stages 0–3 done, stage 4 in progress.** The kernel handles interrupts, manages
physical and virtual memory, has a heap, and switches between threads 100 times
a second. Each thread can have its own page tables, so two threads can use the
same address for different memory:

```
[PASS] 3. thread C reads 0x600000: got 0xc0c0, expected 0xc0c0
[PASS] 3. thread D reads 0x600000: got 0xd0d0, expected 0xd0d0
...
B sees 222 at 0x400000
A sees 111 at 0x400000
```

| Stage | What | Status |
| --- | --- | --- |
| 0. Setup | Toolchain, Limine, Makefile, booting in QEMU, debugging with GDB | ✅ |
| 1. Hello kernel | Serial driver (COM1), `kprintf`, memory map, `panic()` | ✅ |
| 2. Interrupts | GDT, IDT, exception handlers, TSS and a double-fault stack, PIT timer through the PIC | ✅ |
| 3. Memory | Physical frame allocator, page table walking, mapping pages, an address space per PML4 table, kernel heap with `new`/`delete` | ✅ |
| 4. Processes | Assembly interrupt entry that saves every register ✅, kernel threads with round-robin switching ✅, page tables per thread ✅, user mode, system calls, loading programs | in progress |
| 5. Demand paging | Page-fault handling, swapping to a simulated slow device | |
| 6. Tracing | Recording memory access patterns from real workloads | |
| 7. Offline model | Train a model on the recorded traces and compare it with LRU and Clock | |
| 8. In-kernel AI | Try the model inside the kernel as the replacement policy | |
| 9–10. More | Other learned kernel policies; stretch goals | |

## Building and running

Tested on Ubuntu 24.04 (under WSL2).

**1. Install the tools:**

```sh
sudo apt install clang lld make xorriso qemu-system-x86 gdb ovmf git
```

| Tool | Used for |
| --- | --- |
| `clang`, `lld` | Compiling and linking for a bare x86-64 machine (no OS) |
| `make` | Building |
| `xorriso` | Making the bootable ISO image |
| `qemu-system-x86` | Running the kernel in a virtual machine |
| `gdb` | Debugging (optional) |
| `ovmf` | UEFI firmware for QEMU (optional, for `make run-uefi`) |

**2. Download Limine** (prebuilt bootloader files, not stored in this repo):

```sh
git clone https://github.com/limine-bootloader/limine.git --branch=v10.x-binary --depth=1
```

**3. Build and run:**

```sh
make run
```

The kernel's serial output appears in the terminal: first the test results,
then the threads' output. In QEMU:
`Ctrl-A` then `X` quits, and `Ctrl-A` then `C` switches to the QEMU monitor
and back.

| Command | What it does |
| --- | --- |
| `make` | Build `build/kernel.elf` and the bootable `build/kernel.iso` |
| `make run` | Boot it in QEMU (BIOS) |
| `make run-uefi` | Boot it in QEMU with UEFI firmware |
| `make run-log` | Boot it and log every interrupt to `build/qemu.log` |
| `make debug` + `make gdb` | Start QEMU paused, then attach GDB from a second terminal |
| `make clean` | Delete the build output |

## Layout

```
kernel/
  main.cpp       entry point (kmain): sets everything up, runs the tests, starts threads
  serial.*       COM1 serial port driver
  print.*        number printing, kprintf / vkprintf
  panic.*        panic(): print an error and stop the machine
  cpu.h          wrappers for CPU instructions (cli, sti, hlt, CR2/CR3, invlpg)
  io.h           inb / outb (I/O port access)
  gdt.*          segment table and TSS (with a separate double-fault stack)
  idt.*          interrupt table, exception handlers, interrupt_dispatch and the handler table
  interrupts.S   entry stubs: save every register, call interrupt_dispatch, restore
  pic.*          remaps hardware interrupts to vectors 32-47
  timer.*        PIT at 100 Hz, tick counter
  frames.*       physical frame allocator (a free list of 4 KiB frames)
  paging.*       page tables: translate, map/unmap, new address spaces, switching CR3
  heap.*         kernel heap at 0xffffd00000000000: first fit, splitting, merging
  new.cpp        operator new / delete on top of the heap
  threads.*      kernel threads: a stack each, round-robin switch on every timer tick
  tests.*        checks for each lesson, run at boot (PASS/FAIL over serial)
  limine.h       the Limine boot protocol header
linker.ld        where each part of the kernel goes in memory
limine.conf      bootloader menu entry
Makefile         build (.cpp and .S), ISO, QEMU and GDB targets
```

## Optional: the Limine spec

To read the boot protocol specification:

```sh
git clone https://github.com/limine-bootloader/limine-protocol.git --depth=1
```
