#include "partage_files.h"
#include "demo_elf.h"
/* fs/vfs.c — VFS persistant sur Disque SATA AHCI (CaillouFS v1) + /proc live */
#include "types.h"

#define MAX_FILES     16
#define MAX_PATH      48
#define MAX_DATA      262144
#define CFS_MAGIC     0xCA1100F5U
#define CFS_START_LBA 2048U

typedef struct {
    int  used;
    char path[MAX_PATH];
    char data[MAX_DATA];
} vfs_file_t;

typedef struct {
    uint32_t magic;
    uint32_t count;
    struct {
        uint8_t used;
        char    path[MAX_PATH];
    } __attribute__((packed)) entries[MAX_FILES];
    uint8_t pad[1024 - 8 - (MAX_FILES * (1 + MAX_PATH))];
} __attribute__((packed)) cfs_superblock_t;

static vfs_file_t files[MAX_FILES];

static int disk_read_sec(uint32_t lba, uint8_t buf[512]) {
    if (ahci_is_ready()) return ahci_read_sector(lba, buf);
    return -1;
}

static int disk_write_sec(uint32_t lba, const uint8_t buf[512]) {
    if (ahci_is_ready()) return ahci_write_sector(lba, buf);
    return -1;
}

static void vfs_sync_to_disk(void) {
    if (!ahci_is_ready()) return;

    cfs_superblock_t sb;
    kmemset(&sb, 0, sizeof(sb));
    sb.magic = CFS_MAGIC;
    sb.count = MAX_FILES;

    for (int i = 0; i < MAX_FILES; i++) {
        sb.entries[i].used = files[i].used ? 1 : 0;
        if (files[i].used) {
            kstrncpy(sb.entries[i].path, files[i].path, MAX_PATH - 1);
            for (uint32_t s = 0; s < 512U; s++) disk_write_sec(CFS_START_LBA + 2U + (uint32_t)i * 512U + s, (const uint8_t*)files[i].data + s * 512U);
        }
    }
    const uint8_t* raw = (const uint8_t*)&sb;
    disk_write_sec(CFS_START_LBA, raw);
    disk_write_sec(CFS_START_LBA + 1U, raw + 512);
}

static int vfs_load_from_disk(void) {
    if (!ahci_is_ready()) return -1;

    cfs_superblock_t sb;
    uint8_t* raw = (uint8_t*)&sb;
    if (disk_read_sec(CFS_START_LBA, raw) != 0) return -1;
    if (disk_read_sec(CFS_START_LBA + 1U, raw + 512) != 0) return -1;
    if (sb.magic != CFS_MAGIC) return -1;

    kmemset(files, 0, sizeof(files));
    for (int i = 0; i < MAX_FILES; i++) {
        if (sb.entries[i].used) {
            files[i].used = 1;
            kstrncpy(files[i].path, sb.entries[i].path, MAX_PATH - 1);
            files[i].path[MAX_PATH - 1] = '\0';
            for (uint32_t s = 0; s < 512U; s++) disk_read_sec(CFS_START_LBA + 2U + (uint32_t)i * 512U + s, (uint8_t*)files[i].data + s * 512U);
            files[i].data[MAX_DATA - 1] = '\0';
        }
    }
    return 0;
}

void vfs_init(void) {
    kmemset(files, 0, sizeof(files));
    if (vfs_load_from_disk() == 0) {
        vfs_write_raw("/bin/demo.elf", demo_elf_bin, demo_elf_len);
    vfs_import_partage();
        serial_puts("[OK] CaillouFS charge depuis le disque dur SATA !\n");
        return;
    }

    vfs_write("/etc/hostname", "caillou-os\n");
    vfs_write("/etc/version", "CaillouOS 0.9.5 (AHCI SATA + CaillouFS Persistant)\n");
    vfs_write("/etc/motd", "Bienvenue lockss ! Tes fichiers sont sauvegardes sur le vrai disque SATA.\n");
    vfs_write("/home/lockss/readme.txt", "CaillouOS 0.9.5 bare-metal x86.\nStockage AHCI actif : tes notes survivent au redemarrage !\n");
    vfs_write_raw("/bin/demo.elf", demo_elf_bin, demo_elf_len);
    vfs_import_partage();
    vfs_write("/home/lockss/notes.txt", "Bloc-notes CaillouOS.\nTape ton texte ici : il est sauvegarde sur le disque dur !\n");
}

int vfs_write(const char* path, const char* content) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kstrncpy(files[i].data, content, MAX_DATA - 1);
            files[i].data[MAX_DATA - 1] = '\0';
            vfs_sync_to_disk();
            return 0;
        }
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            kstrncpy(files[i].path, path, MAX_PATH - 1);
            files[i].path[MAX_PATH - 1] = '\0';
            kstrncpy(files[i].data, content, MAX_DATA - 1);
            files[i].data[MAX_DATA - 1] = '\0';
            vfs_sync_to_disk();
            return 0;
        }
    }
    return -1;
}

int vfs_delete(const char* path) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            files[i].used = 0;
            vfs_sync_to_disk();
            return 0;
        }
    }
    return -1;
}

int vfs_count(void) {
    int n = 0;
    for (int i = 0; i < MAX_FILES; i++) if (files[i].used) n++;
    return n + 3;
}

const char* vfs_path_at(int idx) {
    int n = 0;
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used) { if (n == idx) return files[i].path; n++; }
    }
    if (n == idx) return "/proc/uptime";
    if (n + 1 == idx) return "/proc/meminfo";
    if (n + 2 == idx) return "/proc/cpuinfo";
    return NULL;
}

int vfs_read(const char* path, char* out, size_t max_len) {
    if (kstrcmp(path, "/proc/uptime") == 0) {
        char num[16]; kuitoa(pit_uptime_sec(), num);
        out[0] = '\0'; kstrncat(out, "uptime_sec=", max_len); kstrncat(out, num, max_len); kstrncat(out, "\n", max_len);
        return 0;
    }
    if (kstrcmp(path, "/proc/meminfo") == 0) {
        char u[16], t[16]; kuitoa(pmm_used_frames() * 4U, u); kuitoa(pmm_total_frames() * 4U, t);
        out[0] = '\0'; kstrncat(out, "MemUsedKB=", max_len); kstrncat(out, u, max_len);
        kstrncat(out, "\nMemTotalKB=", max_len); kstrncat(out, t, max_len); kstrncat(out, "\n", max_len);
        return 0;
    }
    if (kstrcmp(path, "/proc/cpuinfo") == 0) {
        const hw_info_t* h = hw_info();
        out[0] = '\0'; kstrncat(out, "Vendor: ", max_len); kstrncat(out, h->vendor, max_len);
        kstrncat(out, "\nModel : ", max_len); kstrncat(out, h->brand, max_len); kstrncat(out, "\n", max_len);
        return 0;
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kstrncpy(out, files[i].data, max_len - 1); out[max_len - 1] = '\0'; return 0;
        }
    }
    return -1;
}

void vfs_list(const char* dir) {
    (void)dir;
    for (int i = 0; i < vfs_count(); i++) {
        const char* p = vfs_path_at(i);
        if (p) { kputs("  "); kputs(p); kputs("\n"); }
    }
}

int vfs_read_raw(const char* path, uint8_t* out, size_t max_len) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            size_t n = (max_len < MAX_DATA) ? max_len : MAX_DATA;
            kmemcpy(out, files[i].data, n);
            return 0;
        }
    }
    return -1;
}

int vfs_write_raw(const char* path, const uint8_t* data, size_t len) {
    size_t n = (len < MAX_DATA) ? len : MAX_DATA;
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kmemset(files[i].data, 0, MAX_DATA);
            kmemcpy(files[i].data, data, n);
            vfs_sync_to_disk();
            return 0;
        }
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            kstrncpy(files[i].path, path, MAX_PATH - 1);
            files[i].path[MAX_PATH - 1] = '\0';
            kmemset(files[i].data, 0, MAX_DATA);
            kmemcpy(files[i].data, data, n);
            vfs_sync_to_disk();
            return 0;
        }
    }
    return -1;
}
