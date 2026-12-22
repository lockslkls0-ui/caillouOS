/* drivers/pcspeaker.c - Son x86 via PIT canal 2 (ASCII strict) */
#include "types.h"

static void speaker_delay(uint32_t ticks) {
    uint32_t start = pit_ticks();
    while ((pit_ticks() - start) < ticks) {
        __asm__ volatile ("hlt");
    }
}

void pcspeaker_tone(uint32_t freq_hz, uint32_t duration_ticks) {
    if (freq_hz == 0) return;
    uint32_t div = 1193180U / freq_hz;
    if (div == 0) div = 1;
    outb(0x43, 0xB6);
    outb(0x42, (uint8_t)(div & 0xFFU));
    outb(0x42, (uint8_t)((div >> 8) & 0xFFU));

    uint8_t tmp = inb(0x61);
    if ((tmp & 3U) != 3U) {
        outb(0x61, (uint8_t)(tmp | 3U));
    }
    speaker_delay(duration_ticks);
    outb(0x61, (uint8_t)(inb(0x61) & ~3U));
}

void pcspeaker_notify(void) {
    pcspeaker_tone(880U, 6U);
    pcspeaker_tone(1174U, 8U);
}
