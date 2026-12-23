# the-kernel

A small x86-64 operating system kernel written from scratch in freestanding C++,
built step by step to understand how computers run code under the hood and serve
as a hands-on foundation for systems and Linux kernel work.

It boots in the higher half with the
[Limine](https://github.com/limine-bootloader/limine) bootloader and runs in
QEMU.

## Status

The kernel boots, handles hardware and software interrupts, manages physical and
virtual memory, allocates kernel memory on a heap, runs preemptive threads in
ring 3, isolates user programs in separate processes, and handles `syscall` /
`sysretq` (`write`, `getpid`, `exit`).

### Completed

| Area | What works |
| --- | --- |
| Boot & I/O | Limine higher-half boot, COM1 serial driver, `kprintf`, memory map, `panic()` |
| Interrupts | Own GDT and TSS (with IST double-fault stack), IDT, register-saving entry stubs, fault dumps, PIC + 100 Hz PIT timer |
| Memory | 4 KiB physical frame allocator, 4-level paging (`translate`, `map_page`, `unmap_page`), isolated address spaces (`CR3`), kernel heap (`new`/`delete`) |
| Threads & User mode | Preemptive round-robin scheduling on the timer, ring-3 GDT segments, per-thread kernel stacks (`tss.rsp[0]` + `PerCpu`), loading and running user programs |
| Syscalls | `PerCpu` (`KERNEL_GS_BASE` / `swapgs`), `syscall` / `sysretq` entry (`syscall.S`), `SyscallFrame`, `write`, `getpid`, `exit` |
| Processes | `Process` owning `pid` and `pml4`, threads attached to `Process*`, kernel process (PID `0`) |

### Roadmap

| # | Step | Goal |
| --- | --- | --- |
| 1 | Exit cleanup & fault isolation | Reclaim memory/frames on exit; kill faulting user processes instead of panicking the kernel |
| 2 | Demand paging & stack growth | Handle page faults on first touch, grow user stacks, catch overflow with guard pages |
| 3 | Loading ELF programs | Load real standalone binaries via Limine modules instead of embedded test bytes |
| 4 | `fork`, `exec`, copy-on-write | Share pages read-only across `fork` and copy on write |
| 5 | Sleeping, blocking, `wait` | Park waiting threads without burning CPU; parent waits for child exit status |
| 6 | Keyboard input | First interactive device driver beyond the timer |
| 7 | Multiple CPU cores (SMP) | Spinlocks, atomics, and per-core state (TSS / scheduler) across cores |

## Building and running

Tested on Ubuntu 24.04 (under WSL2).

**1. Install the tools:**

```sh
sudo apt install clang lld make xorriso qemu-system-x86 gdb ovmf git
```

| Tool | Used for |
| --- | --- |
| `clang`, `lld` | Compiling and linking for bare-metal x86-64 (`-ffreestanding -nostdlib`) |
| `make` | Building |
| `xorriso` | Packing the bootable ISO image |
| `qemu-system-x86` | Running the kernel in a virtual machine |
| `gdb` | Debugging (optional) |
| `ovmf` | UEFI firmware for QEMU (optional, for `make run-uefi`) |

**2. Download Limine** (prebuilt bootloader binaries, not stored in this repo):

```sh
git clone https://github.com/limine-bootloader/limine.git --branch=v10.x-binary --depth=1
```

**3. Build, run, and test:**

```sh
make run    # boot the kernel in QEMU
make test   # run the headless kernel test suite in QEMU (exits 0 on all pass)
```

In QEMU (`make run`), serial output appears directly in your terminal:
`Ctrl-A` then `X` quits, and `Ctrl-A` then `C` toggles the QEMU monitor.

| Command | What it does |
| --- | --- |
| `make` | Build `build/kernel.elf` and bootable `build/kernel.iso` |
| `make run` | Boot the kernel in QEMU (BIOS) |
| `make test` | Build with `-DKERNEL_TESTS`, run all kernel tests headlessly, and exit QEMU automatically |
| `make run-uefi` | Boot in QEMU with UEFI firmware |
| `make run-log` | Boot and log interrupts/resets to `build/qemu.log` |
| `make debug` + `make gdb` | Start QEMU paused on port 1234, then attach GDB from a second terminal |
| `make clean` | Delete `build/` |

## Layout

```
kernel/
  main.cpp         entry point (kmain): initializes subsystems, runs tests (make test) or starts user code
  serial.*         COM1 serial port driver
  print.*          number formatting, kprintf / vkprintf
  panic.*          panic(): print an error and halt the machine
  cpu.h            inline wrappers for CPU instructions (cli, sti, hlt, CR2/CR3, invlpg, rdmsr/wrmsr)
  io.h             inb / outb (x86 I/O ports)
  gdt.*            GDT (kernel + ring-3 segments) and TSS (ist1 double-fault stack, rsp0 kernel stack)
  idt.*            IDT, exception handlers, interrupt_dispatch, and handler table
  interrupts.S     interrupt/exception entry stubs (save/restore InterruptFrame)
  pic.*            remaps hardware IRQs to vectors 32-47
  timer.*          PIT at 100 Hz, tick counter
  frames.*         physical frame allocator (free list of 4 KiB frames)
  paging.*         4-level page tables: translate, map/unmap, address spaces, CR3 switching
  heap.*           kernel heap at 0xffffd00000000000: first-fit, splitting, coalescing
  new.cpp          operator new / delete backed by the kernel heap
  percpu.*         per-CPU struct (kernel stack top + syscall scratch slot) via KERNEL_GS_BASE
  process.*        Process struct (pid, pml4), kernel process (PID 0), process creation
  threads.*        threads attached to Process*, round-robin switching, thread exit
  syscall.*        SyscallFrame, MSR setup (EFER/STAR/LSTAR/SFMASK), syscall_handler (write, getpid, exit)
  syscall.S        syscall / sysretq entry stub
  user_programs.S  small ring-3 test programs
  tests.*          automated kernel test suite (run via make test)
  limine.h         Limine boot protocol header
linker.ld          higher-half memory layout
limine.conf        bootloader configuration
Makefile           build (.cpp and .S), ISO, QEMU, test, and GDB targets
```

## Optional: the Limine spec

To read the boot protocol specification locally:

```sh
git clone https://github.com/limine-bootloader/limine-protocol.git --depth=1
```
