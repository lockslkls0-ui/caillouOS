/* kernel/elf.c — Chargeur et executeur de binaires ELF32 (x86) */
#include "types.h"

#define ELF_MAGIC 0x464C457FU
#define PT_LOAD   1U

typedef struct {
    uint32_t magic;
    uint8_t  elf_class, endian, version, os_abi, abi_ver;
    uint8_t  pad[7];
    uint16_t type, machine;
    uint32_t ver2, entry, phoff, shoff, flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} __attribute__((packed)) elf32_ehdr_t;

typedef struct {
    uint32_t type, offset, vaddr, paddr, filesz, memsz, flags, align;
} __attribute__((packed)) elf32_phdr_t;

int elf_exec_buffer(const uint8_t* data, size_t size) {
    if (!data || size < sizeof(elf32_ehdr_t)) return -1;

    const elf32_ehdr_t* eh = (const elf32_ehdr_t*)data;
    if (eh->magic != ELF_MAGIC) return -2;   /* Pas un fichier ELF valide */
    if (eh->elf_class != 1 || eh->machine != 3) return -3; /* Doit etre x86 32-bit */

    const elf32_phdr_t* ph = (const elf32_phdr_t*)(data + eh->phoff);
    for (uint16_t i = 0; i < eh->phnum; i++) {
        if (ph[i].type != PT_LOAD) continue;
        if (ph[i].vaddr < 0x00400000U || (ph[i].vaddr + ph[i].memsz) >= 0x02000000U) {
            return -4; /* Adresse hors zone utilisateur securisee (4 Mo - 32 Mo) */
        }
        uint8_t* dst = (uint8_t*)ph[i].vaddr;
        kmemset(dst, 0, ph[i].memsz);
        if (ph[i].filesz > 0 && (ph[i].offset + ph[i].filesz) <= size) {
            kmemcpy(dst, data + ph[i].offset, ph[i].filesz);
        }
    }

    typedef int (*elf_entry_fn)(void);
    elf_entry_fn entry = (elf_entry_fn)eh->entry;
    return entry();
}
