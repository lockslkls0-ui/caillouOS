/* fs/fat32.c — Pilote de lecture FAT32 universel (Disques & Cles USB) */
#include "types.h"

typedef struct {
    uint8_t  jmp[3];
    char     oem[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  num_fats;
    uint16_t root_entries;
    uint16_t total_sectors_16;
    uint8_t  media;
    uint16_t fat_size_16;
    uint16_t sectors_per_track;
    uint16_t num_heads;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
    uint32_t fat_size_32;
    uint16_t ext_flags;
    uint16_t fs_version;
    uint32_t root_cluster;
    uint16_t fs_info;
    uint16_t backup_boot;
    uint8_t  reserved[12];
    uint8_t  drive_num;
    uint8_t  reserved1;
    uint8_t  boot_sig;
    uint32_t volume_id;
    char     volume_label[11];
    char     fs_type[8];
} __attribute__((packed)) fat32_bpb_t;

int fat32_inspect_lba(uint32_t start_lba) {
    uint8_t sec[512];
    if (!ahci_is_ready() || ahci_read_sector(start_lba, sec) != 0) return -1;
    const fat32_bpb_t* bpb = (const fat32_bpb_t*)sec;
    if (bpb->bytes_per_sector != 512 || bpb->fat_size_32 == 0) return -2;

    char lbl[12];
    kmemcpy(lbl, bpb->volume_label, 11);
    lbl[11] = '\0';
    kputs("Volume FAT32 detecte | Label : "); kputs(lbl);
    kputs(" | Cluster racine : "); kput_u32(bpb->root_cluster); kputc('\n');
    return 0;
}
