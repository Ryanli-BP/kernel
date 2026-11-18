# my-kernel

A small x86-64 kernel written from scratch in C++, built one step at a time
while learning how operating systems work.

The long-term goal: replace the kernel's page-replacement policy (which page
to evict when memory is full) with a small **learned model**, and measure
whether it beats classic policies like LRU and Clock on real workloads.

It boots with the [Limine](https://github.com/limine-bootloader/limine)
bootloader and runs in QEMU.

## Status

**Stage 1 of 10 done.** The kernel boots, talks over the serial port, and
reads the memory map from the bootloader.

```
0x1000  380 KiB  LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE
0x60000  252 KiB  LIMINE_MEMMAP_USABLE
...
0x100000  260368 KiB  LIMINE_MEMMAP_USABLE
...
Total length: 254MiB
```

| Stage | What | Status |
| --- | --- | --- |
| 0. Setup | Toolchain, Limine, Makefile, booting in QEMU, debugging with GDB | ✅ |
| 1. Hello kernel | Serial driver (COM1), `kprintf`, memory map, `panic()` | ✅ |
| 2. Interrupts | GDT, IDT, exception handlers, timer | |
| 3. Memory | Physical frame allocator, paging, kernel heap | |
| 4. Processes | User mode, system calls, context switching, scheduler | |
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

The kernel's serial output appears in the terminal. In QEMU:
`Ctrl-A` then `X` quits, and `Ctrl-A` then `C` switches to the QEMU monitor
and back.

| Command | What it does |
| --- | --- |
| `make` | Build `build/kernel.elf` and the bootable `build/kernel.iso` |
| `make run` | Boot it in QEMU (BIOS) |
| `make run-uefi` | Boot it in QEMU with UEFI firmware |
| `make debug` + `make gdb` | Start QEMU paused, then attach GDB from a second terminal |
| `make clean` | Delete the build output |

## Layout

```
kernel/
  main.cpp       entry point (kmain), Limine requests, memory map printing
  serial.*       COM1 serial port driver
  print.*        number printing, kprintf / vkprintf
  panic.*        panic(): print an error and stop the machine
  cpu.h          wrappers for CPU instructions (cli, hlt)
  io.h           inb / outb (I/O port access)
  limine.h       the Limine boot protocol header
linker.ld        where each part of the kernel goes in memory
limine.conf      bootloader menu entry
Makefile         build, ISO, QEMU and GDB targets
```

## Optional: the Limine spec

To read the boot protocol specification:

```sh
git clone https://github.com/limine-bootloader/limine-protocol.git --depth=1
```
