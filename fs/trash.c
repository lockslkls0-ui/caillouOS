/* fs/trash.c - Corbeille modulaire avec restauration (ASCII strict) */
#include "types.h"

#define TRASH_CAP 16
#define TRASH_NAME_MAX 48
#define TRASH_DATA_MAX 256

typedef struct {
    int used;
    char name[TRASH_NAME_MAX];
    char data[TRASH_DATA_MAX];
} trash_entry_t;

static trash_entry_t trash_pool[TRASH_CAP];

int trash_push_vfs(const char* path) {
    if (!path || !path[0]) return -1;
    char buf[TRASH_DATA_MAX];
    if (vfs_read(path, buf, sizeof(buf)) != 0) buf[0] = '\0';
    for (int i = 0; i < TRASH_CAP; i++) {
        if (!trash_pool[i].used) {
            trash_pool[i].used = 1;
            kstrncpy(trash_pool[i].name, path, TRASH_NAME_MAX - 1);
            trash_pool[i].name[TRASH_NAME_MAX - 1] = '\0';
            kstrncpy(trash_pool[i].data, buf, TRASH_DATA_MAX - 1);
            trash_pool[i].data[TRASH_DATA_MAX - 1] = '\0';
            (void)vfs_delete(path);
            return i;
        }
    }
    return -2;
}

int trash_restore(int idx) {
    if (idx < 0 || idx >= TRASH_CAP || !trash_pool[idx].used) return -1;
    int rc = vfs_write(trash_pool[idx].name, trash_pool[idx].data);
    if (rc == 0) trash_pool[idx].used = 0;
    return rc;
}

void trash_clear(void) {
    for (int i = 0; i < TRASH_CAP; i++) trash_pool[i].used = 0;
}

void trash_list(void) {
    int n = 0;
    for (int i = 0; i < TRASH_CAP; i++) {
        if (!trash_pool[i].used) continue;
        kputs("  ["); kput_u32((uint32_t)i); kputs("] ");
        kputs(trash_pool[i].name); kputc('\n');
        n++;
    }
    if (n == 0) kputs("  (vide)\n");
}
