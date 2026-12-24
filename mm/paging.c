/* mm/paging.c — Vraie pagination x86 (CR3 + CR0.PG) + MMIO materiel */
#include "types.h"

#define PAGE_PRESENT   0x001U
#define PAGE_RW        0x002U
#define PAGE_PCD       0x010U /* Cache Disable (obligatoire pour registres materiels MMIO) */
#define PAGE_SIZE      4096U

static uint32_t page_dir[1024]      __attribute__((aligned(4096)));
static uint32_t low_tables[8][1024] __attribute__((aligned(4096)));
static uint32_t fb_tables[4][1024]  __attribute__((aligned(4096)));
static uint32_t mmio_tables[4][1024] __attribute__((aligned(4096)));
static uint32_t mmio_used = 0;

static void map_4mb_table(uint32_t dir_idx, uint32_t* table, uint32_t phys_base, uint32_t flags) {
    for (uint32_t i = 0; i < 1024U; i++) {
        table[i] = (phys_base + i * PAGE_SIZE) | PAGE_PRESENT | PAGE_RW | flags;
    }
    page_dir[dir_idx] = ((uint32_t)table) | PAGE_PRESENT | PAGE_RW | flags;
}

void paging_map_mmio(uint32_t phys_addr) {
    uint32_t dir_idx = phys_addr >> 22;
    if (page_dir[dir_idx] & PAGE_PRESENT) return; /* Deja mappe */
    if (mmio_used >= 4U) return;
    map_4mb_table(dir_idx, mmio_tables[mmio_used++], dir_idx << 22, PAGE_PCD);
    __asm__ volatile ("mov %%cr3, %%eax; mov %%eax, %%cr3" : : : "eax", "memory");
}

void paging_init(uint32_t fb_phys_addr, uint32_t fb_size_bytes) {
    kmemset(page_dir, 0, sizeof(page_dir));
    mmio_used = 0;
    for (uint32_t t = 0; t < 8U; t++) map_4mb_table(t, low_tables[t], t * 0x00400000U, 0);
    if (fb_phys_addr >= 0x02000000U && fb_size_bytes > 0) {
        uint32_t first_dir = fb_phys_addr >> 22;
        uint32_t last_dir  = (fb_phys_addr + fb_size_bytes - 1U) >> 22;
        for (uint32_t d = first_dir, u = 0; d <= last_dir && u < 4U; d++, u++) {
            map_4mb_table(d, fb_tables[u], d << 22, 0);
        }
    }
    __asm__ volatile (
        "mov %0, %%cr3\n\t"
        "mov %%cr0, %%eax\n\t"
        "or $0x80000000, %%eax\n\t"
        "mov %%eax, %%cr0\n\t"
        : : "r"(page_dir) : "eax", "memory"
    );
}
