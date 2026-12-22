/* arch/x86/gdt.c — Isolation Ring 0 / Ring 3 */
#include "types.h"

struct __attribute__((packed)) gdt_entry {
    uint16_t limit_low, base_low;
    uint8_t  base_mid, access, granularity, base_high;
};
struct __attribute__((packed)) gdt_ptr { uint16_t limit; uint32_t base; };

static struct gdt_entry gdt[5];
static struct gdt_ptr   gdtp;

static void gdt_set_gate(int i, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[i].base_low    = (uint16_t)(base & 0xFFFFU);
    gdt[i].base_mid    = (uint8_t)((base >> 16) & 0xFFU);
    gdt[i].base_high   = (uint8_t)((base >> 24) & 0xFFU);
    gdt[i].limit_low   = (uint16_t)(limit & 0xFFFFU);
    gdt[i].granularity = (uint8_t)(((limit >> 16) & 0x0FU) | (gran & 0xF0U));
    gdt[i].access      = access;
}

void gdt_init(void) {
    gdtp.limit = (uint16_t)(sizeof(gdt) - 1);
    gdtp.base  = (uint32_t)&gdt;
    gdt_set_gate(0, 0, 0, 0, 0);
    gdt_set_gate(1, 0, 0xFFFFFFFFU, 0x9AU, 0xCFU);
    gdt_set_gate(2, 0, 0xFFFFFFFFU, 0x92U, 0xCFU);
    gdt_set_gate(3, 0, 0xFFFFFFFFU, 0xFAU, 0xCFU);
    gdt_set_gate(4, 0, 0xFFFFFFFFU, 0xF2U, 0xCFU);
    __asm__ volatile (
        "lgdt %0\n\t"
        "mov $0x10, %%ax\n\t"
        "mov %%ax, %%ds\n\t"
        "mov %%ax, %%es\n\t"
        "mov %%ax, %%fs\n\t"
        "mov %%ax, %%gs\n\t"
        "mov %%ax, %%ss\n\t"
        "ljmp $0x08, $1f\n\t"
        "1:\n\t"
        : : "m"(gdtp) : "eax", "memory"
    );
}
