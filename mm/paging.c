/* mm/paging.c — Vraie pagination x86 (CR3 + CR0.PG) */
#include "types.h"

#define PAGE_PRESENT 0x001U
#define PAGE_RW      0x002U
#define PAGE_SIZE    4096U

static uint32_t page_dir[1024]      __attribute__((aligned(4096)));
static uint32_t low_tables[8][1024] __attribute__((aligned(4096)));
static uint32_t fb_tables[4][1024]  __attribute__((aligned(4096)));

static void map_4mb_table(uint32_t dir_idx, uint32_t* table, uint32_t phys_base) {
    for (uint32_t i = 0; i < 1024U; i++) table[i] = (phys_base + i * PAGE_SIZE) | PAGE_PRESENT | PAGE_RW;
    page_dir[dir_idx] = ((uint32_t)table) | PAGE_PRESENT | PAGE_RW;
}

void paging_init(uint32_t fb_phys_addr, uint32_t fb_size_bytes) {
    kmemset(page_dir, 0, sizeof(page_dir));
    for (uint32_t t = 0; t < 8U; t++) map_4mb_table(t, low_tables[t], t * 0x00400000U);
    if (fb_phys_addr >= 0x02000000U && fb_size_bytes > 0) {
        uint32_t first_dir = fb_phys_addr >> 22;
        uint32_t last_dir  = (fb_phys_addr + fb_size_bytes - 1U) >> 22;
        for (uint32_t d = first_dir, u = 0; d <= last_dir && u < 4U; d++, u++) {
            map_4mb_table(d, fb_tables[u], d << 22);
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
