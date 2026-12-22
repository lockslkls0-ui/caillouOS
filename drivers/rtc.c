/* drivers/rtc.c - Horloge temps reel CMOS RTC (ASCII strict) */
#include "types.h"

#define CMOS_ADDR 0x70U
#define CMOS_DATA 0x71U

typedef struct {
    uint8_t sec, min, hour, day, month;
    uint16_t year;
} rtc_time_t;

static uint8_t cmos_read(uint8_t reg) {
    outb(CMOS_ADDR, reg);
    return inb(CMOS_DATA);
}

static uint8_t bcd_to_bin(uint8_t v) {
    return (uint8_t)((v & 0x0FU) + ((v >> 4) * 10U));
}

void rtc_read_time(rtc_time_t* out) {
    if (!out) return;
    while (cmos_read(0x0AU) & 0x80U) {}
    uint8_t s = cmos_read(0x00U);
    uint8_t m = cmos_read(0x02U);
    uint8_t h = cmos_read(0x04U);
    uint8_t d = cmos_read(0x07U);
    uint8_t mo = cmos_read(0x08U);
    uint8_t y = cmos_read(0x09U);
    uint8_t reg_b = cmos_read(0x0BU);
    if (!(reg_b & 0x04U)) {
        s = bcd_to_bin(s);
        m = bcd_to_bin(m);
        h = (uint8_t)(bcd_to_bin(h & 0x7FU) | (h & 0x80U));
        d = bcd_to_bin(d);
        mo = bcd_to_bin(mo);
        y = bcd_to_bin(y);
    }
    if (!(reg_b & 0x02U) && (h & 0x80U)) {
        h = (uint8_t)(((h & 0x7FU) + 12U) % 24U);
    }
    out->sec = s;
    out->min = m;
    out->hour = h;
    out->day = d;
    out->month = mo;
    out->year = (uint16_t)(2000U + y);
}

void rtc_print_now(void) {
    rtc_time_t t;
    rtc_read_time(&t);
    kput_u32(t.year);
    kputc('-');
    if (t.month < 10U) kputc('0');
    kput_u32(t.month);
    kputc('-');
    if (t.day < 10U) kputc('0');
    kput_u32(t.day);
    kputc(' ');
    if (t.hour < 10U) kputc('0');
    kput_u32(t.hour);
    kputc(':');
    if (t.min < 10U) kputc('0');
    kput_u32(t.min);
    kputc(':');
    if (t.sec < 10U) kputc('0');
    kput_u32(t.sec);
    kputc('\n');
}
