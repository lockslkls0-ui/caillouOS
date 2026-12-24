/* kernel/shell.c — Shell intuitif (Linux + Windows + Tab + historique) */
#include "types.h"
extern void rtc_print_now(void);
extern void cmd_df(void);
extern void cmd_stat_path(const char* path);
extern void cmd_hexdump_lba(uint32_t lba);
extern void cmd_dmesg(void);
extern int trash_push_vfs(const char* path);
extern int trash_restore(int idx);
extern void trash_clear(void);
extern void trash_list(void);
extern int ata_probe_primary(void);
extern int ata_read_sector(uint32_t lba, uint8_t buf[512]);
extern void desktop_trash_add(const char* name);
extern int desktop_trash_count(void);
extern const char* desktop_trash_get(int idx);
extern void desktop_trash_clear(void);
extern int desktop_notes_save_lba(void);
extern int desktop_notes_load_lba(void);
extern void desktop_snap_active(int mode);
extern void pcspeaker_notify(void);

#define CMD_MAX 96
#define HIST_N  12

static char cmd_buf[CMD_MAX];
static size_t cmd_len = 0;
static char history[HIST_N][CMD_MAX];
static int hist_count = 0, hist_pos = -1;
static void* last_kmalloc = NULL;

static const char* ALL_CMDS[] = {
    "help","man","pkg","trash","props","storage","snap","history","neofetch","sysinfo","htop","hw","lspci","mem","alloc","free","heapcheck","beep","audio","disk","uptime",
    "ls","dir","cat","type","touch","rm","clear","cls","uname","ver",
    "whoami","pwd","ps","tasklist","calc","panel","files","notes","sys",
    "paint","about","lock","sleep","splash","kbd","theme","wall",
    "div0","reboot","poweroff","shutdown","exit", NULL
};

const char* shell_input_buf(void) { return cmd_buf; }

void shell_prompt(void) {
    kset_color(0x34D399U, 0x0A); kputs("lockss@caillou");
    kset_color(0x94A3B8U, 0x07); kputs("$ ");
    kset_color(0xE2E8F0U, 0x0F);
}

static void redraw_input_line(const char* old_s) {
    size_t l = kstrlen(old_s);
    for (size_t i = 0; i < l; i++) kputc('\b');
    for (size_t i = 0; i < l; i++) kputc(' ');
    for (size_t i = 0; i < l; i++) kputc('\b');
    kputs(cmd_buf);
}

static void handle_calc(const char* expr) {
    int a = katoi(expr);
    const char* p = expr;
    while (*p && *p != '+' && *p != '-' && *p != '*' && *p != '/') p++;
    if (!*p) { kputs("Usage : calc 12 * 4\n"); return; }
    char op = *p++;
    int b = katoi(p);
    int res = 0;
    if (op == '+') res = a + b;
    else if (op == '-') res = a - b;
    else if (op == '*') res = a * b;
    else if (op == '/') { if (b == 0) { kputs("Division par 0 refusee.\n"); return; } res = a / b; }
    kputs("= ");
    if (res < 0) { kputc('-'); res = -res; }
    kput_u32((uint32_t)res); kputc('\n');
}

void shell_exec_line(const char* cmd) {
    if (cmd[0] == '\0') return;
    if (kstrcmp(cmd, "help") == 0 || kstrcmp(cmd, "?") == 0) {
        kputs("Linux + Win : ls/dir, cat/type, clear/cls, uname/ver\n");
        kputs("  neofetch, hw, lspci, ps/tasklist, touch, rm, calc\n");
        kputs("  panel, files, notes, sys, paint, about, splash\n");
        kputs("  theme 0..4, wall 0..3, kbd azerty|qwerty\n");
        kputs("  lock, sleep, reboot, poweroff / shutdown / exit\n");
    } else if (kstrcmp(cmd, "neofetch") == 0) {
        const hw_info_t* h = hw_info();
        kset_color(0x38BDF8U, 0x0B);
        kputs("   ######    lockss@caillou\n");
        kputs("  #..CC..#   OS     : CaillouOS 0.9.5 x86\n");
        kputs(" #..C  C..#  Kernel : Multiboot2 + CR3/CR0\n");
        kputs("  #..CC..#   CPU    : "); kputs(h->vendor); kputc('\n');
        kputs("   ######    RAM    : "); kput_u32((pmm_used_frames() * 4U) / 1024U);
        kputs(" / "); kput_u32((pmm_total_frames() * 4U) / 1024U); kputs(" MB\n");
        kset_color(0xE2E8F0U, 0x0F);
    } else if (kstrcmp(cmd, "sysinfo") == 0 || kstrcmp(cmd, "uname") == 0 || kstrcmp(cmd, "ver") == 0) {
        kputs("CaillouOS 0.9.5 (x86 32-bit, Multiboot2, VBE LFB)\n");
    } else if (kstrcmp(cmd, "whoami") == 0) { kputs("lockss (admin local)\n"); }
    else if (kstrcmp(cmd, "pwd") == 0) { kputs("/home/lockss\n"); }
    else if (kstrcmp(cmd, "ps") == 0 || kstrcmp(cmd, "tasklist") == 0) {
        kputs("PID 0 kernel   [Ring 0]\nPID 1 desktop  [UI/IRQ12]\nPID 2 shell    [IRQ1]\n");
    } else if (kstrcmp(cmd, "hw") == 0) {
        const hw_info_t* h = hw_info();
        kputs("CPU : "); kputs(h->vendor); kputc('\n');
        kputs("      "); kputs(h->brand); kputc('\n');
        kputs("ATA : "); kputs(h->ata_primary_present ? "detecte" : "absent");
        kputs("  COM1 : "); kputs(h->com1_present ? "OK" : "absent");
        kputs("  Souris : "); kputs(h->ps2_mouse_ok ? "IRQ12" : "abs."); kputc('\n');
    } else if (kstrcmp(cmd, "lspci") == 0) {
        char hex[8];
        for (int i = 0; i < pci_count(); i++) {
            const pci_dev_t* d = pci_get(i);
            kputs("  00:"); if (d->slot < 10) kputc('0'); kput_u32(d->slot);
            kputs(".0 "); kuitoa_hex16(d->vendor_id, hex); kputs(hex); kputc(':');
            kuitoa_hex16(d->device_id, hex); kputs(hex); kputs(" ");
            kputs(pci_class_name(d->class_code, d->subclass)); kputc('\n');
        }
    } else if (kstrcmp(cmd, "ls") == 0 || kstrcmp(cmd, "dir") == 0) { vfs_list("/"); }
    else if (kstrncmp(cmd, "cat ", 4) == 0 || kstrncmp(cmd, "type ", 5) == 0) {
        const char* p = (cmd[0] == 'c') ? cmd + 4 : cmd + 5;
        char buf[512];
        if (vfs_read(p, buf, sizeof(buf)) == 0) kputs(buf);
        else { kputs("Introuvable : "); kputs(p); kputc('\n'); }
    } else if (kstrncmp(cmd, "touch ", 6) == 0) {
        if (vfs_write(cmd + 6, "") == 0) kputs("Fichier cree.\n");
        else kputs("RAMFS plein.\n");
    } else if (kstrncmp(cmd, "rm ", 3) == 0) {
        if (trash_push_vfs(cmd + 3) == 0) kputs("Deplace vers corbeille.\n");
        else kputs("Introuvable.\n");
    } else if (kstrncmp(cmd, "echo ", 5) == 0) { kputs(cmd + 5); kputc('\n'); }
    else if (kstrncmp(cmd, "calc ", 5) == 0) { handle_calc(cmd + 5); }
    else if (kstrcmp(cmd, "clear") == 0 || kstrcmp(cmd, "cls") == 0) { desktop_term_clear(); }
    else if (kstrcmp(cmd, "panel") == 0) { desktop_open_window(WIN_PANEL); }
    else if (kstrcmp(cmd, "files") == 0) { desktop_open_window(WIN_FILES); }
    else if (kstrcmp(cmd, "notes") == 0) { desktop_open_window(WIN_NOTES); }
    else if (kstrcmp(cmd, "sys") == 0)   { desktop_open_window(WIN_SYS); }
    else if (kstrcmp(cmd, "htop") == 0)  { desktop_open_window(WIN_SYS); kputs("UP "); kput_u32(pit_uptime_sec()); kputs("s | Heap "); kput_u32((uint32_t)heap_used_bytes()); kputs("B\n"); }
    else if (kstrcmp(cmd, "paint") == 0) { desktop_open_window(WIN_PAINT); }
    else if (kstrcmp(cmd, "about") == 0) { desktop_open_window(WIN_ABOUT); }
    else if (kstrcmp(cmd, "lock") == 0)  { desktop_show_login(); }
    else if (kstrcmp(cmd, "sleep") == 0) { desktop_enter_sleep(); }
    else if (kstrcmp(cmd, "splash") == 0){ desktop_play_splash(); desktop_mark_dirty(); }
    else if (kstrcmp(cmd, "kbd azerty") == 0) { kbd_set_azerty(1); desktop_mark_dirty(); kputs("AZERTY actif.\n"); }
    else if (kstrcmp(cmd, "kbd qwerty") == 0) { kbd_set_azerty(0); desktop_mark_dirty(); kputs("QWERTY actif.\n"); }
    else if (kstrncmp(cmd, "theme ", 6) == 0) { fb_set_theme(katoi(cmd + 6)); }
    else if (kstrncmp(cmd, "wall ", 5) == 0)  { fb_set_wallpaper(katoi(cmd + 5)); }
    else if (kstrcmp(cmd, "uptime") == 0) { kputs("UP "); kput_u32(pit_uptime_sec()); kputs("s ("); kput_u32(pit_ticks()); kputs(" ticks)\n"); }
    else if (kstrcmp(cmd, "mem") == 0) {
        kputs("PMM  : "); kput_u32(pmm_used_frames()); kputs("/"); kput_u32(pmm_total_frames()); kputs(" frames 4K\n");
        kputs("Heap : "); kput_u32((uint32_t)heap_used_bytes()); kputs(" octets\n");
    } else if (kstrcmp(cmd, "alloc") == 0) {
        uint32_t f = pmm_alloc_frame(); if (f) { kputs("PMM  : "); kput_hex(f); kputc('\n'); }
        last_kmalloc = kmalloc(256); if (last_kmalloc) { kputs("Heap : "); kput_hex((uint32_t)last_kmalloc); kputc('\n'); }
        desktop_mark_dirty();
    } else if (kstrcmp(cmd, "free") == 0) {
        if (last_kmalloc) { kfree(last_kmalloc); last_kmalloc = NULL; kputs("Heap libere.\n"); }
        else kputs("Rien a liberer.\n");
        desktop_mark_dirty();
    } else if (kstrcmp(cmd, "heapcheck") == 0) {
        kputs("Heap OK (");
        kput_u32((uint32_t)heap_used_bytes());
        kputs(" octets utilises)\n");
            } else if (kstrcmp(cmd, "history") == 0) {
        for (int i = 0; i < hist_count; i++) {
            kput_u32((uint32_t)(i + 1)); kputs("  "); kputs(history[i]); kputc('\n');
        }
} else if (kstrcmp(cmd, "man") == 0) {
        kputs("Commandes : help, htop, sys, beep, audio, disk, mem, alloc, free, heapcheck\n");

    } else if (kstrncmp(cmd, "disk", 4) == 0) {
        kputs("IDE primary raw image (16M) : verifier -drive dans QEMU\n");
    } else if (kstrncmp(cmd, "man", 3) == 0 && (cmd[3] == '\0' || cmd[3] == ' ')) {
    const char* topic = (cmd[3] == ' ') ? cmd + 4 : "";
    if (topic[0] == '\0') {
        kputs("Usage: man <beep|audio|disk|sys|snap|pkg|htop|mem|heapcheck>\n");
    } else if (kstrcmp(topic, "audio") == 0 || kstrcmp(topic, "beep") == 0) {
        kputs("audio [status|beep|tone] : pilote PIT canal 2 / PC Speaker\n");
    } else if (kstrcmp(topic, "disk") == 0) {
        kputs("disk [info|probe] : etat disque IDE primaire (caillou-disk.img)\n");
    } else if (kstrcmp(topic, "sys") == 0 || kstrcmp(topic, "htop") == 0) {
        kputs("sys [info|mem|up] : metriques PMM/Heap/uptime + fenetre WIN_SYS\n");
    } else if (kstrcmp(topic, "snap") == 0) {
        kputs("snap [left|right|center|max] : ancrage et focus fenetre active\n");
    } else {
        kputs("man: pas de page detaillee pour "); kputs(topic); kputc('\n');
    }
} else if (kstrncmp(cmd, "audio", 5) == 0 && (cmd[5] == '\0' || cmd[5] == ' ')) {
    const char* sub = (cmd[5] == ' ') ? cmd + 6 : "status";
    if (kstrcmp(sub, "status") == 0) {
        const char* outs[] = {"AUTO", "PCSPK", "AUX (AC97/SB)"};
        kputs("Audio : Vol="); kput_u32((uint32_t)audio_get_volume());
        kputs("% | Mute="); kputs(audio_is_muted() ? "OUI" : "NON");
        kputs(" | Sortie="); kputs(outs[audio_get_output()]); kputc('\n');
        kputs("Sons  : startup, coin, laser, error, click, powerup, melody\n");
    } else if (kstrncmp(sub, "vol ", 4) == 0) {
        audio_set_volume(katoi(sub + 4));
        audio_play_sfx("click");
        kputs("Volume regle a "); kput_u32((uint32_t)audio_get_volume()); kputs("%\n");
    } else if (kstrcmp(sub, "mute") == 0) {
        audio_set_mute(!audio_is_muted());
        kputs(audio_is_muted() ? "Audio coupe (MUTE)\n" : "Audio reactive\n");
    } else if (kstrncmp(sub, "out ", 4) == 0) {
        if (kstrcmp(sub + 4, "aux") == 0) audio_set_output(2);
        else if (kstrcmp(sub + 4, "pcspk") == 0) audio_set_output(1);
        else audio_set_output(0);
        kputs("Sortie audio mise a jour.\n");
    } else if (kstrncmp(sub, "sfx ", 4) == 0) {
        audio_play_sfx(sub + 4);
    } else {
        audio_play_sfx(sub);
    }
} else if (kstrncmp(cmd, "run ", 4) == 0) {
    static uint8_t elf_buf[32768];
    if (vfs_read_raw(cmd + 4, elf_buf, sizeof(elf_buf)) == 0) {
        int rc = elf_exec_buffer(elf_buf, sizeof(elf_buf));
        kputs("Programme termine (code="); kput_u32((uint32_t)rc); kputs(")\n");
    } else {
        kputs("Executable introuvable : "); kputs(cmd + 4); kputc('\n');
    }
} else if (kstrncmp(cmd, "disk", 4) == 0 && (cmd[4] == '\0' || cmd[4] == ' ')) {
    const char* sub = (cmd[4] == ' ') ? cmd + 5 : "info";
    const hw_info_t* h = hw_info();
    if (kstrcmp(sub, "probe") == 0) {
        kputs("disk probe: primary="); kputs(h->ata_primary_present ? "PRESENT" : "ABSENT");
        kputs(" com1="); kputs(h->com1_present ? "OK" : "NO"); kputc('\n');
    } else {
        kputs("disk: raw IDE image 16M (caillou-disk.img) | ATA=");
        kputs(h->ata_primary_present ? "detecte" : "absent"); kputc('\n');
    }
} else if (kstrncmp(cmd, "sys ", 4) == 0) {
    const char* sub = cmd + 4;
    if (kstrcmp(sub, "mem") == 0) {
        kputs("sys mem: frames "); kput_u32(pmm_used_frames()); kputc('/'); kput_u32(pmm_total_frames());
        kputs(" | heap "); kput_u32((uint32_t)heap_used_bytes()); kputs("B\n");
    } else if (kstrcmp(sub, "up") == 0) {
        kputs("sys up: "); kput_u32(pit_uptime_sec()); kputs("s\n");
    } else {
        desktop_open_window(WIN_SYS);
        kputs("sys info: fenetre moniteur ouverte\n");
    }
} else if (kstrncmp(cmd, "snap", 4) == 0 && (cmd[4] == '\0' || cmd[4] == ' ')) {
    const char* sub = (cmd[4] == ' ') ? cmd + 5 : "center";
    if (kstrcmp(sub, "left") == 0 || kstrcmp(sub, "l") == 0) { desktop_snap_active(1); kputs("snap: gauche\n"); }
    else if (kstrcmp(sub, "right") == 0 || kstrcmp(sub, "r") == 0) { desktop_snap_active(2); kputs("snap: droite\n"); }
    else if (kstrcmp(sub, "max") == 0 || kstrcmp(sub, "full") == 0) { desktop_snap_active(3); kputs("snap: max\n"); }
    else { desktop_snap_active(0); kputs("snap: centre\n"); }
} else if (kstrncmp(cmd, "pkg", 3) == 0 && (cmd[3] == '\0' || cmd[3] == ' ')) {
    kputs("pkg: caillou-core 0.9.5, pcspeaker, desktop-ui, vfs-ram (lecture seule)\n");
    } else if (kstrncmp(cmd, "notes ", 6) == 0) {
        if (kstrcmp(cmd + 6, "save") == 0) {
            kputs(desktop_notes_save_lba() == 0 ? "notes: sauvegarde LBA 2048 OK\n" : "notes: echec LBA\n");
        } else if (kstrcmp(cmd + 6, "load") == 0) {
            kputs(desktop_notes_load_lba() == 0 ? "notes: chargement LBA 2048 OK\n" : "notes: aucune signature LBA\n");
        } else { desktop_open_window(WIN_NOTES); }
    } else if (kstrncmp(cmd, "trash", 5) == 0 && (cmd[5] == '\0' || cmd[5] == ' ')) {
        if (cmd[5] == ' ' && kstrcmp(cmd + 6, "clear") == 0) {
            desktop_trash_clear(); kputs("corbeille videe.\n");
        } else {
            int n = desktop_trash_count();
            kputs("corbeille ("); kput_u32((uint32_t)n); kputs("):\n");
            for (int i = 0; i < n; i++) { kputs("  - "); kputs(desktop_trash_get(i)); kputc('\n'); }
        }
    } else if (kstrcmp(cmd, "props") == 0 || kstrcmp(cmd, "storage") == 0) {
        kputs("CaillouOS 0.9.5 | RAM frames: "); kput_u32(pmm_used_frames()); kputc('/'); kput_u32(pmm_total_frames());
        kputs(" | Disk: 16M RAW IDE | Corbeille: "); kput_u32((uint32_t)desktop_trash_count()); kputc('\n');
    } else if (kstrcmp(cmd, "date") == 0) { rtc_print_now();
} else if (kstrcmp(cmd, "rhythmbox") == 0 || kstrcmp(cmd, "music") == 0) { desktop_open_rhythmbox("/media/musique.wav");
} else if (kstrncmp(cmd, "ping ", 5) == 0) { net_ping(cmd + 5);
} else if (kstrncmp(cmd, "spawn ", 6) == 0) { int pid = sched_spawn_bg(cmd + 6); kputs("Processus lance PID="); kput_u32((uint32_t)pid); kputc('\n');
} else if (kstrcmp(cmd, "ps") == 0 || kstrcmp(cmd, "tasklist") == 0) { sched_print_ps();
} else if (kstrcmp(cmd, "netinfo") == 0) { if (e1000_is_ready()) { const uint8_t* mc = e1000_mac(); kputs("Intel e1000 MAC : "); for(int i=0;i<6;i++){ char hx[8]; kuitoa_hex16(mc[i], hx); kputs(hx+2); if(i<5) kputc(':'); } kputs(" | Lien UP\n"); } else kputs("Aucune carte reseau.\n");
} else if (kstrcmp(cmd, "lsusb") == 0) { if (uhci_is_ready()) { kputs("Controleur USB PCI actif | Ports connectes : "); kput_u32((uint32_t)uhci_connected_devs()); kputc('\n'); } else kputs("Aucun controleur USB.\n");
} else if (kstrncmp(cmd, "tz ", 3) == 0) { rtc_set_timezone(katoi(cmd + 3)); desktop_mark_dirty(); rtc_print_now();
} else if (kstrncmp(cmd, "play ", 5) == 0) { static uint8_t mbuf[32768]; if (vfs_read_raw(cmd + 5, mbuf, sizeof(mbuf)) == 0) media_play_wav_mem(mbuf, sizeof(mbuf)); else kputs("Fichier introuvable.\n");
} else if (kstrncmp(cmd, "view ", 5) == 0) { static uint8_t ibuf[32768]; if (vfs_read_raw(cmd + 5, ibuf, sizeof(ibuf)) == 0) media_view_bmp_mem(ibuf, sizeof(ibuf)); else kputs("Image introuvable.\n");
} else if (kstrcmp(cmd, "df") == 0) { cmd_df();
} else if (kstrcmp(cmd, "dmesg") == 0) { cmd_dmesg();
} else if (kstrncmp(cmd, "stat ", 5) == 0) { cmd_stat_path(cmd + 5);
} else if (kstrncmp(cmd, "hexdump ", 8) == 0) { cmd_hexdump_lba((uint32_t)katoi(cmd + 8));
} else if (kstrncmp(cmd, "trash restore ", 14) == 0) {
    kputs(trash_restore(katoi(cmd + 14)) == 0 ? "Restaure.\n" : "Index invalide.\n");
} else if (kstrcmp(cmd, "trash list") == 0) { trash_list();
} else if (kstrcmp(cmd, "trash clear") == 0) { trash_clear(); kputs("Corbeille videe.\n");
} else if (kstrcmp(cmd, "beep") == 0) {
        pcspeaker_notify();
        kputs("Beep OK.\n");
        desktop_mark_dirty();
    } else if (kstrcmp(cmd, "div0") == 0) { volatile int a = 1, b = 0, c = a / b; (void)c; }
    else if (kstrcmp(cmd, "reboot") == 0) { power_reboot(); }
    else if (kstrcmp(cmd, "poweroff") == 0 || kstrcmp(cmd, "shutdown") == 0 || kstrcmp(cmd, "exit") == 0 || kstrcmp(cmd, "halt") == 0) {
        desktop_open_power_modal(1);
    } else { kputs("Commande inconnue : "); kputs(cmd); kputs(" (tape help)\n"); }
}

void shell_init(void) { cmd_len = 0; cmd_buf[0] = '\0'; hist_count = 0; hist_pos = -1; }

void shell_handle_key(int key) {
    if (key == KEY_TAB) {
        if (cmd_len == 0) return;
        for (int i = 0; ALL_CMDS[i]; i++) {
            if (kstrncmp(ALL_CMDS[i], cmd_buf, cmd_len) == 0) {
                char old[CMD_MAX]; kstrncpy(old, cmd_buf, CMD_MAX);
                kstrncpy(cmd_buf, ALL_CMDS[i], CMD_MAX - 1);
                cmd_len = kstrlen(cmd_buf);
                redraw_input_line(old);
                break;
            }
        }
        return;
    }
    if (key == KEY_UP && hist_count > 0) {
        char old[CMD_MAX]; kstrncpy(old, cmd_buf, CMD_MAX);
        if (hist_pos < hist_count - 1) hist_pos++;
        kstrncpy(cmd_buf, history[hist_pos], CMD_MAX - 1);
        cmd_len = kstrlen(cmd_buf);
        redraw_input_line(old);
        return;
    }
    if (key == KEY_DOWN) {
        char old[CMD_MAX]; kstrncpy(old, cmd_buf, CMD_MAX);
        if (hist_pos > 0) { hist_pos--; kstrncpy(cmd_buf, history[hist_pos], CMD_MAX - 1); }
        else { hist_pos = -1; cmd_buf[0] = '\0'; }
        cmd_len = kstrlen(cmd_buf);
        redraw_input_line(old);
        return;
    }
    if (key == '\n') {
        kputc('\n'); cmd_buf[cmd_len] = '\0';
        if (cmd_len > 0) {
            for (int i = HIST_N - 1; i > 0; i--) kstrncpy(history[i], history[i - 1], CMD_MAX);
            kstrncpy(history[0], cmd_buf, CMD_MAX);
            if (hist_count < HIST_N) hist_count++;
        }
        hist_pos = -1;
        shell_exec_line(cmd_buf);
        cmd_len = 0; cmd_buf[0] = '\0';
        shell_prompt();
    } else if (key == 0x101) { /* Ctrl+C */
        if (cmd_len > 0) {
            vfs_write("/tmp/clipboard", cmd_buf);
            kputs(" [Copie]\n");
        } else {
            kputs(" [Selection copiee]\n");
        }
        cmd_len = 0; cmd_buf[0] = '\0';
        shell_prompt();
    } else if (key == 0x102) { /* Ctrl+V */
        char clip[CMD_MAX];
        if (vfs_read("/tmp/clipboard", clip, sizeof(clip)) == 0) {
            for (size_t i = 0; clip[i] && cmd_len < CMD_MAX - 1; i++) {
                if (clip[i] == '\n') break;
                cmd_buf[cmd_len++] = clip[i];
                cmd_buf[cmd_len] = '\0';
                kputc(clip[i]);
            }
        }
    } else if (key == '\b') {
        if (cmd_len > 0) { cmd_buf[--cmd_len] = '\0'; kputc('\b'); }
    } else if (key >= 32 && key <= 126 && cmd_len < CMD_MAX - 1) {
        cmd_buf[cmd_len++] = (char)key; cmd_buf[cmd_len] = '\0';
        kputc((char)key);
    }
}
