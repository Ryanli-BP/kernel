#include <stdint.h>
#include "elf.h"
#include "frames.h"
#include "paging.h"

namespace {
    struct Elf64Ehdr {
        uint8_t  e_ident[16];
        uint16_t e_type;       // 2 = ET_EXEC (executable)
        uint16_t e_machine;    // 62 = EM_X86_64
        uint32_t e_version;
        uint64_t e_entry;      // virtual address of _start
        uint64_t e_phoff;      // byte offset of program header array
        uint64_t e_shoff;
        uint32_t e_flags;
        uint16_t e_ehsize;
        uint16_t e_phentsize;  // byte size of one Elf64Phdr (56)
        uint16_t e_phnum;      // number of program headers
        uint16_t e_shentsize;
        uint16_t e_shnum;
        uint16_t e_shstrndx;
    };
    static_assert(sizeof(Elf64Ehdr) == 64);

    struct Elf64Phdr {
        uint32_t p_type;       // 1 = PT_LOAD
        uint32_t p_flags;      // bit 0: PF_X, bit 1: PF_W, bit 2: PF_R
        uint64_t p_offset;     // byte offset in the ELF file
        uint64_t p_vaddr;      // virtual address in user space
        uint64_t p_paddr;
        uint64_t p_filesz;     // bytes to copy from the file
        uint64_t p_memsz;      // total bytes in memory (>= p_filesz; extra is zeroed .bss)
        uint64_t p_align;
    };
    static_assert(sizeof(Elf64Phdr) == 56);

    constexpr uint16_t ET_EXEC{2};
    constexpr uint16_t EM_X86_64{62};
    constexpr uint32_t PT_LOAD{1};
    constexpr uint32_t PF_X{1};
    constexpr uint32_t PF_W{2};
    constexpr uint64_t USER_END{0x0000800000000000};
    constexpr uint64_t STACK_TOP{0x800000};
    constexpr uint64_t STACK_SIZE{64 * 1024};

    bool valid_header(const Elf64Ehdr* ehdr, uint64_t size) {
        if (size < sizeof(Elf64Ehdr)) return false;
        if (ehdr->e_ident[0] != 0x7f || ehdr->e_ident[1] != 'E' ||
            ehdr->e_ident[2] != 'L'  || ehdr->e_ident[3] != 'F') return false;
        if (ehdr->e_ident[4] != 2 || ehdr->e_ident[5] != 1) return false;   // 64-bit, little-endian
        if (ehdr->e_type != ET_EXEC || ehdr->e_machine != EM_X86_64) return false;
        if (ehdr->e_phentsize != sizeof(Elf64Phdr)) return false;
        if (ehdr->e_phoff > size || ehdr->e_phnum * sizeof(Elf64Phdr) > size - ehdr->e_phoff) return false;
        return true;
    }

    bool valid_segment(const Elf64Phdr& phdr, uint64_t size) {
        if (phdr.p_filesz > phdr.p_memsz) return false;
        if (phdr.p_offset > size || phdr.p_filesz > size - phdr.p_offset) return false;
        if (phdr.p_vaddr >= USER_END || phdr.p_memsz > USER_END - phdr.p_vaddr) return false;
        return true;
    }

    void load_segment(uint64_t pml4, const uint8_t* bytes, const Elf64Phdr& phdr, uint64_t hhdm) {
        uint64_t flags{paging::USER};
        if (phdr.p_flags & PF_W) flags |= paging::WRITABLE;
        if (!(phdr.p_flags & PF_X)) flags |= paging::NX;

        uint64_t seg_start{phdr.p_vaddr & ~(frames::SIZE - 1)};
        uint64_t seg_end{(phdr.p_vaddr + phdr.p_memsz + frames::SIZE - 1) & ~(frames::SIZE - 1)};
        uint64_t file_end{phdr.p_vaddr + phdr.p_filesz};

        for (uint64_t page{seg_start}; page < seg_end; page += frames::SIZE) {
            uint64_t phys{frames::alloc()};
            paging::zero_frame(phys);

            uint64_t copy_start{page > phdr.p_vaddr ? page : phdr.p_vaddr};
            uint64_t copy_end{page + frames::SIZE < file_end ? page + frames::SIZE : file_end};
            if (copy_start < copy_end) {
                const uint8_t* src{bytes + phdr.p_offset + (copy_start - phdr.p_vaddr)};
                volatile uint8_t* dst{reinterpret_cast<volatile uint8_t*>(phys + hhdm + (copy_start - page))};
                for (uint64_t i{}; i < copy_end - copy_start; ++i) {
                    dst[i] = src[i];
                }
            }

            paging::map_page(pml4, page, phys, flags);
        }
    }
}

LoadedElf elf::load(const void* data, uint64_t size, uint64_t hhdm) {
    const uint8_t* bytes{reinterpret_cast<const uint8_t*>(data)};
    const Elf64Ehdr* ehdr{reinterpret_cast<const Elf64Ehdr*>(data)};
    if (!valid_header(ehdr, size)) {
        return {};
    }

    uint64_t pml4{paging::new_address_space()};
    const Elf64Phdr* phdrs{reinterpret_cast<const Elf64Phdr*>(bytes + ehdr->e_phoff)};

    for (uint16_t i{}; i < ehdr->e_phnum; ++i) {
        const Elf64Phdr& phdr{phdrs[i]};
        if (phdr.p_type != PT_LOAD || phdr.p_memsz == 0) {
            continue;
        }
        if (!valid_segment(phdr, size)) {
            paging::destroy_address_space(pml4);
            return {};
        }
        load_segment(pml4, bytes, phdr, hhdm);
    }

    Process* proc{process::create(pml4)};
    process::add_region(proc, STACK_TOP - STACK_SIZE, STACK_TOP,
                        paging::USER | paging::WRITABLE | paging::NX);
    return LoadedElf{.proc = proc, .entry = ehdr->e_entry, .stack_top = STACK_TOP};
}
