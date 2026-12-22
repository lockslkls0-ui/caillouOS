/* fs/vfs.c — VFS en memoire + /proc live */
#include "types.h"
#define MAX_FILES 16
#define MAX_PATH  48
#define MAX_DATA  512

typedef struct { int used; char path[MAX_PATH]; char data[MAX_DATA]; } vfs_file_t;
static vfs_file_t files[MAX_FILES];

void vfs_init(void) {
    kmemset(files, 0, sizeof(files));
    vfs_write("/etc/hostname", "caillou-os\n");
    vfs_write("/etc/version", "CaillouOS 0.9.5 (Bureau fluide, Clic droit, 8 apps, ACPI)\n");
    vfs_write("/etc/motd", "Bienvenue lockss ! Clic droit partout, Menu Demarrer ou icones.\n");
    vfs_write("/home/lockss/readme.txt", "CaillouOS 0.9.5 bare-metal x86.\nClic droit: Bureau, Icones, Titres (ancrage G/D), Fichiers, Terminal, Notes.\n");
    vfs_write("/home/lockss/notes.txt", "Bloc-notes CaillouOS.\nClique ici et tape ton texte, il reste en RAM !\n");
}

int vfs_write(const char* path, const char* content) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kstrncpy(files[i].data, content, MAX_DATA - 1);
            files[i].data[MAX_DATA - 1] = '\0';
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
            return 0;
        }
    }
    return -1;
}

int vfs_delete(const char* path) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) { files[i].used = 0; return 0; }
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
