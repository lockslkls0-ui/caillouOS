/* mm/pmm.c — Physical Memory Manager (bitmap 4 Ko) */
#include "types.h"

#define PAGE_SIZE    4096U
#define MAX_FRAMES   32768U
#define BITMAP_BYTES (MAX_FRAMES / 8U)

static uint8_t  pmm_bitmap[BITMAP_BYTES];
static uint32_t total_frames = 0;
static uint32_t used_frames  = 0;

static inline void bm_set(uint32_t f)   { pmm_bitmap[f >> 3] |=  (uint8_t)(1U << (f & 7U)); }
static inline void bm_clear(uint32_t f) { pmm_bitmap[f >> 3] &= (uint8_t)~(1U << (f & 7U)); }
static inline int  bm_test(uint32_t f)  { return (pmm_bitmap[f >> 3] & (uint8_t)(1U << (f & 7U))) != 0; }

void pmm_init(uint32_t total_kb, uint32_t kernel_end_addr) {
    uint32_t frames = (total_kb * 1024U) / PAGE_SIZE;
    if (frames > MAX_FRAMES) frames = MAX_FRAMES;
    if (frames < 4096U) frames = 4096U;
    total_frames = frames;
    kmemset(pmm_bitmap, 0, sizeof(pmm_bitmap));
    used_frames = 0;
    uint32_t reserve_end = (kernel_end_addr + PAGE_SIZE - 1U) & ~(PAGE_SIZE - 1U);
    if (reserve_end < 0x00200000U) reserve_end = 0x00200000U;
    uint32_t reserve_frames = reserve_end / PAGE_SIZE;
    if (reserve_frames > total_frames) reserve_frames = total_frames;
    for (uint32_t i = 0; i < reserve_frames; i++) { bm_set(i); used_frames++; }
}

uint32_t pmm_alloc_frame(void) {
    for (uint32_t i = 0; i < total_frames; i++) {
        if (!bm_test(i)) { bm_set(i); used_frames++; return i * PAGE_SIZE; }
    }
    return 0;
}

void pmm_free_frame(uint32_t phys_addr) {
    uint32_t f = phys_addr / PAGE_SIZE;
    if (f < total_frames && bm_test(f)) { bm_clear(f); used_frames--; }
}

uint32_t pmm_used_frames(void)  { return used_frames; }
uint32_t pmm_total_frames(void) { return total_frames; }
