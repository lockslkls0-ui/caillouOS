/* drivers/ata.c - Driver ATA PIO primaire 28-bit LBA (ASCII strict) */
#include "types.h"

#define ATA_DATA       0x1F0U
#define ATA_SECCNT     0x1F2U
#define ATA_LBA_LO     0x1F3U
#define ATA_LBA_MID    0x1F4U
#define ATA_LBA_HI     0x1F5U
#define ATA_DRIVE_HEAD 0x1F6U
#define ATA_CMD        0x1F7U
#define ATA_STATUS     0x1F7U

#define ATA_SR_ERR     0x01U
#define ATA_SR_DRQ     0x08U
#define ATA_SR_BSY     0x80U

static inline uint16_t ata_inw(uint16_t port) {
    uint16_t ret;
    __asm__ __volatile__("inw %1, %0" : "=a"(ret) : "dN"(port));
    return ret;
}

static inline void ata_outw(uint16_t port, uint16_t val) {
    __asm__ __volatile__("outw %0, %1" : : "a"(val), "dN"(port));
}

static int ata_wait_ready(int check_drq) {
    for (uint32_t i = 0; i < 100000U; i++) {
        uint8_t st = inb(ATA_STATUS);
        if (st & ATA_SR_ERR) return -1;
        if (!(st & ATA_SR_BSY)) {
            if (!check_drq || (st & ATA_SR_DRQ)) return 0;
        }
    }
    return -2;
}

int ata_probe_primary(void) {
    outb(ATA_DRIVE_HEAD, 0xA0U);
    outb(ATA_SECCNT, 0U);
    outb(ATA_LBA_LO, 0U);
    outb(ATA_LBA_MID, 0U);
    outb(ATA_LBA_HI, 0U);
    outb(ATA_CMD, 0xECU);
    uint8_t st = inb(ATA_STATUS);
    if (st == 0U) return -1;
    if (ata_wait_ready(1) != 0) return -1;
    for (int i = 0; i < 256; i++) (void)ata_inw(ATA_DATA);
    return 0;
}

int ata_read_sector(uint32_t lba, uint8_t buf[512]) {
    if (!buf) return -1;
    outb(ATA_DRIVE_HEAD, (uint8_t)(0xE0U | ((lba >> 24) & 0x0FU)));
    outb(ATA_SECCNT, 1U);
    outb(ATA_LBA_LO, (uint8_t)(lba & 0xFFU));
    outb(ATA_LBA_MID, (uint8_t)((lba >> 8) & 0xFFU));
    outb(ATA_LBA_HI, (uint8_t)((lba >> 16) & 0xFFU));
    outb(ATA_CMD, 0x20U);
    if (ata_wait_ready(1) != 0) return -1;
    for (int i = 0; i < 256; i++) {
        uint16_t w = ata_inw(ATA_DATA);
        buf[i * 2]     = (uint8_t)(w & 0xFFU);
        buf[i * 2 + 1] = (uint8_t)((w >> 8) & 0xFFU);
    }
    return 0;
}

int ata_write_sector(uint32_t lba, const uint8_t buf[512]) {
    if (!buf) return -1;
    outb(ATA_DRIVE_HEAD, (uint8_t)(0xE0U | ((lba >> 24) & 0x0FU)));
    outb(ATA_SECCNT, 1U);
    outb(ATA_LBA_LO, (uint8_t)(lba & 0xFFU));
    outb(ATA_LBA_MID, (uint8_t)((lba >> 8) & 0xFFU));
    outb(ATA_LBA_HI, (uint8_t)((lba >> 16) & 0xFFU));
    outb(ATA_CMD, 0x30U);
    if (ata_wait_ready(1) != 0) return -1;
    for (int i = 0; i < 256; i++) {
        uint16_t w = (uint16_t)buf[i * 2] | ((uint16_t)buf[i * 2 + 1] << 8);
        ata_outw(ATA_DATA, w);
    }
    outb(ATA_CMD, 0xE7U);
    (void)ata_wait_ready(0);
    return 0;
}
