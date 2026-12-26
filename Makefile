# Build the kernel and boot it.
#
#   make          build build/kernel.iso
#   make run      boot it in QEMU (BIOS); serial output + monitor in this terminal
#   make test     build and run the kernel test suite headlessly in QEMU
#   make run-uefi same, but with UEFI firmware
#   make debug    boot paused, waiting for GDB (terminal 1)
#   make gdb      connect GDB to it (terminal 2)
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

USER_CXXFLAGS := --target=x86_64-unknown-none-elf -ffreestanding -nostdlibinc \
                 -fno-exceptions -fno-rtti -fno-stack-protector \
                 -fno-pic -mgeneral-regs-only -g

LDFLAGS  := -T linker.ld -nostdlib -static
USER_LDFLAGS := -T user/linker.ld -nostdlib -static

# -serial mon:stdio: the serial port (COM1) AND the QEMU monitor share this
# terminal (lesson 9). You see serial output by default.
#   Ctrl-A then C   switch between serial output and the (qemu) monitor
#   Ctrl-A then X   quit QEMU
QEMU     := qemu-system-x86_64 -M q35 -m 256M -serial mon:stdio

# The Limine files that go on the CD (lesson 4's "Yes" rows).
LIMINE_FILES := limine/limine-bios-cd.bin limine/limine-bios.sys limine/limine-uefi-cd.bin

all: build/kernel.iso

# --- Compile and link (lesson 5) ---

# Every .cpp in kernel/ (lesson 10), and every .S (assembly, lesson 26).
# Adding a new file needs no Makefile change.
SRCS     := $(wildcard kernel/*.cpp)
ASM_SRCS := $(wildcard kernel/*.S)
OBJS     := $(patsubst kernel/%.cpp,build/%.o,$(SRCS)) \
            $(patsubst kernel/%.S,build/%.asm.o,$(ASM_SRCS))
TEST_OBJS := $(filter-out build/main.o,$(OBJS)) build/main_test.o

# A "pattern rule": one rule for all of them. % matches the name, so
# build/serial.o is made from kernel/serial.cpp.  $< = the .cpp, $@ = the .o.
# -MMD -MP: the compiler also writes build/NAME.d, listing every header that
# file #includes; the -include line below feeds those back to make, so
# editing any header rebuilds exactly the files that use it.
build/%.o: kernel/%.cpp Makefile
	mkdir -p build
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

build/main_test.o: kernel/main.cpp Makefile
	mkdir -p build
	$(CXX) $(CXXFLAGS) -DKERNEL_TESTS -MMD -MP -c $< -o $@

# Assembly files. Capital .S means "run the C preprocessor first", so
# #include/#define work in them. clang assembles them with its built-in
# assembler (AT&T syntax, like our inline asm). The object is NAME.asm.o so
# kernel/foo.S and kernel/foo.cpp could both exist without clashing.
build/%.asm.o: kernel/%.S Makefile
	mkdir -p build
	$(CXX) --target=x86_64-unknown-none-elf -g -MMD -MP -c $< -o $@

-include $(OBJS:.o=.d) build/main_test.d

build/kernel.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) $(OBJS) -o build/kernel.elf

build/kernel_test.elf: $(TEST_OBJS) linker.ld
	$(LD) $(LDFLAGS) $(TEST_OBJS) -o $@

# --- User programs (step 5) ---

USER_ELFS := build/user/hello.elf

build/user/%.o: user/%.cpp user/syscall.h Makefile
	mkdir -p build/user
	$(CXX) $(USER_CXXFLAGS) -c $< -o $@

build/user/%.elf: build/user/%.o user/linker.ld
	$(LD) $(USER_LDFLAGS) $< -o $@

# --- Pack the ISO (lesson 6) ---

build/kernel.iso: build/kernel.elf $(USER_ELFS) limine.conf $(LIMINE_FILES) limine/BOOTX64.EFI
	rm -rf build/iso_root
	mkdir -p build/iso_root/boot/limine build/iso_root/EFI/BOOT
	cp build/kernel.elf $(USER_ELFS) build/iso_root/boot/
	cp limine.conf $(LIMINE_FILES) build/iso_root/boot/limine/
	cp limine/BOOTX64.EFI build/iso_root/EFI/BOOT/
	xorriso -as mkisofs \
	    -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
	    --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image \
	    --protective-msdos-label \
	    build/iso_root -o build/kernel.iso

build/kernel_test.iso: build/kernel_test.elf $(USER_ELFS) limine.conf $(LIMINE_FILES) limine/BOOTX64.EFI
	rm -rf build/iso_root_test
	mkdir -p build/iso_root_test/boot/limine build/iso_root_test/EFI/BOOT
	cp build/kernel_test.elf build/iso_root_test/boot/kernel.elf
	cp $(USER_ELFS) build/iso_root_test/boot/
	cp limine.conf $(LIMINE_FILES) build/iso_root_test/boot/limine/
	cp limine/BOOTX64.EFI build/iso_root_test/EFI/BOOT/
	xorriso -as mkisofs \
	    -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 -boot-info-table \
	    --efi-boot boot/limine/limine-uefi-cd.bin -efi-boot-part --efi-boot-image \
	    --protective-msdos-label \
	    build/iso_root_test -o $@

# --- Run ---

run: build/kernel.iso
	$(QEMU) -cdrom build/kernel.iso

test: build/kernel_test.iso
	@$(QEMU) -cdrom build/kernel_test.iso -display none -no-reboot \
	    -device isa-debug-exit,iobase=0xf4,iosize=0x04; \
	status=$$?; \
	if [ $$status -eq 33 ]; then exit 0; else exit 1; fi

run-uefi: build/kernel.iso
	$(QEMU) -bios /usr/share/ovmf/OVMF.fd -cdrom build/kernel.iso

# Lesson 15: log every interrupt/exception and CPU reset to build/qemu.log.
# -no-reboot: on a triple fault, QEMU exits instead of restarting the machine.
run-log: build/kernel.iso
	$(QEMU) -cdrom build/kernel.iso -no-reboot -d int,cpu_reset -D build/qemu.log

# --- Debug (lesson 8): run these in two terminals ---

# Terminal 1. -s: GDB server on localhost:1234.  -S: start with the CPU paused.
debug: build/kernel.iso
	$(QEMU) -cdrom build/kernel.iso -s -S

# Terminal 2. Load the kernel's symbols and connect to QEMU.
gdb:
	gdb -q build/kernel.elf -ex "target remote localhost:1234"

clean:
	rm -rf build

.PHONY: all run test run-uefi run-log debug gdb clean
