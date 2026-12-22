/* kernel/tools.c - Utilitaires shell df, stat, hexdump, dmesg (ASCII strict) */
#include "types.h"

extern int ata_read_sector(uint32_t lba, uint8_t buf[512]);
extern void rtc_print_now(void);
extern void trash_list(void);
extern int trash_restore(int idx);
extern void trash_clear(void);

void cmd_df(void) {
    uint32_t total_kb = pmm_total_frames() * 4U;
    uint32_t used_kb  = pmm_used_frames() * 4U;
    kputs("FS      TotalKB   UsedKB   Mount\n");
    kputs("ramfs   "); kput_u32(total_kb); kputs("     "); kput_u32(used_kb); kputs("     /\n");
    kputs("ide0    16384     512      /dev/hda\n");
}

void cmd_stat_path(const char* path) {
    char buf[512];
    if (!path || !path[0]) { kputs("Usage: stat <fichier>\n"); return; }
    if (vfs_read(path, buf, sizeof(buf)) != 0) {
        kputs("stat: introuvable: "); kputs(path); kputc('\n');
        return;
    }
    kputs("Path: "); kputs(path);
    kputs(" | Size: "); kput_u32((uint32_t)kstrlen(buf)); kputs("B\n");
}

void cmd_hexdump_lba(uint32_t lba) {
    uint8_t sec[512];
    char hex[8];
    if (ata_read_sector(lba, sec) != 0) {
        kputs("hexdump: lecture LBA impossible\n");
        return;
    }
    for (int row = 0; row < 4; row++) {
        kuitoa_hex16((uint16_t)(row * 16), hex);
        kputs(hex); kputs(": ");
        for (int col = 0; col < 16; col++) {
            uint8_t b = sec[row * 16 + col];
            kuitoa_hex16(b, hex);
            kputs(hex + 2); kputc(' ');
        }
        kputc('\n');
    }
}

void cmd_dmesg(void) {
    kputs("[BOOT] CaillouOS 0.9.5 modular\n");
    kputs("[TIME] "); rtc_print_now();
    kputs("[HEAP] "); kput_u32((uint32_t)heap_used_bytes()); kputs(" bytes\n");
}
