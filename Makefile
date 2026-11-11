# Build the kernel and boot it.
#
#   make          build build/kernel.iso
#   make run      boot it in QEMU (BIOS), with the QEMU monitor in this terminal
#   make run-uefi same, but with UEFI firmware
#   make clean    delete build/
#
# Each rule is "target: prerequisites", then the recipe (TAB-indented).
# make reruns a recipe only if the target is missing or a prerequisite is
# newer (lesson 7).

CXX      := clang++
LD       := ld.lld

# Compiler flags, explained in lesson 5, idea 3.
CXXFLAGS := --target=x86_64-unknown-none-elf -ffreestanding -nostdlibinc \
            -fno-exceptions -fno-rtti -fno-stack-protector \
            -mcmodel=kernel -fno-pic -mgeneral-regs-only -g

LDFLAGS  := -T linker.ld -nostdlib -static

QEMU     := qemu-system-x86_64 -M q35 -m 256M -monitor stdio

# The Limine files that go on the CD (lesson 4's "Yes" rows).
LIMINE_FILES := limine/limine-bios-cd.bin limine/limine-bios.sys limine/limine-uefi-cd.bin

all: build/kernel.iso

# --- Compile and link (lesson 5) ---

build/main.o: kernel/main.cpp kernel/limine.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) -c kernel/main.cpp -o build/main.o

build/kernel.elf: build/main.o linker.ld
	$(LD) $(LDFLAGS) build/main.o -o build/kernel.elf

# --- Pack the ISO (lesson 6) ---

build/kernel.iso: build/kernel.elf limine.conf $(LIMINE_FILES) limine/BOOTX64.EFI
	rm -rf build/iso_root
	mkdir -p build/iso_root/boot/limine build/iso_root/EFI/BOOT
	cp build/kernel.elf build/iso_root/boot/
	cp limine.conf $(LIMINE_FILES) build/iso_root/boot/limine/
	cp limine/BOOTX64.EFI build/iso_root/EFI/BOOT/
	xorriso -as mkisofs \
	    -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
	    --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image \
	    --protective-msdos-label \
	    build/iso_root -o build/kernel.iso

# --- Run ---

run: build/kernel.iso
	$(QEMU) -cdrom build/kernel.iso

run-uefi: build/kernel.iso
	$(QEMU) -bios /usr/share/ovmf/OVMF.fd -cdrom build/kernel.iso

clean:
	rm -rf build

.PHONY: all run run-uefi clean
