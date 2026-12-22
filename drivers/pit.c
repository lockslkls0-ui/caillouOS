/* drivers/pit.c — Programmable Interval Timer (IRQ0 @ 100 Hz) */
#include "types.h"
#define PIT_CMD  0x43
#define PIT_CH0  0x40
#define PIT_BASE 1193180U

static volatile uint32_t g_ticks = 0;
static uint32_t g_hz = 100U;

static void pit_irq(regs_t* r) { (void)r; g_ticks++; }

void pit_init(uint32_t hz) {
    if (hz == 0) hz = 100U;
    g_hz = hz;
    uint32_t d = PIT_BASE / hz;
    irq_register_handler(0, pit_irq);
    outb(PIT_CMD, 0x36);
    outb(PIT_CH0, (uint8_t)(d & 0xFFU));
    outb(PIT_CH0, (uint8_t)((d >> 8) & 0xFFU));
}

uint32_t pit_ticks(void)      { return g_ticks; }
uint32_t pit_uptime_sec(void) { return g_ticks / g_hz; }
void pit_sleep_ticks(uint32_t ticks) {
    uint32_t target = g_ticks + ticks;
    while (g_ticks < target) __asm__ volatile ("hlt");
}
