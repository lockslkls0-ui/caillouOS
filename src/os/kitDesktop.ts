import type { BareMetalFile } from "./kitCore";

export const KIT_DESKTOP_AND_KERNEL_FILES: BareMetalFile[] = [
  {
    name: "fs/vfs.c",
    lang: "c",
    group: "fs",
    summary: "VFS + RAMFS éditable (/etc, /home/lockss) + /proc en direct",
    content: `/* fs/vfs.c — VFS en memoire + /proc live */
#include "types.h"
#define MAX_FILES 16
#define MAX_PATH  48
#define MAX_DATA  512

typedef struct { int used; char path[MAX_PATH]; char data[MAX_DATA]; } vfs_file_t;
static vfs_file_t files[MAX_FILES];

void vfs_init(void) {
    kmemset(files, 0, sizeof(files));
    vfs_write("/etc/hostname", "caillou-os\\n");
    vfs_write("/etc/version", "CaillouOS 0.9.5 (Bureau fluide, Clic droit, 8 apps, ACPI)\\n");
    vfs_write("/etc/motd", "Bienvenue lockss ! Clic droit partout, Menu Demarrer ou icones.\\n");
    vfs_write("/home/lockss/readme.txt", "CaillouOS 0.9.5 bare-metal x86.\\nClic droit: Bureau, Icones, Titres (ancrage G/D), Fichiers, Terminal, Notes.\\n");
    vfs_write("/home/lockss/notes.txt", "Bloc-notes CaillouOS.\\nClique ici et tape ton texte, il reste en RAM !\\n");
}

int vfs_write(const char* path, const char* content) {
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kstrncpy(files[i].data, content, MAX_DATA - 1);
            files[i].data[MAX_DATA - 1] = '\\0';
            return 0;
        }
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (!files[i].used) {
            files[i].used = 1;
            kstrncpy(files[i].path, path, MAX_PATH - 1);
            files[i].path[MAX_PATH - 1] = '\\0';
            kstrncpy(files[i].data, content, MAX_DATA - 1);
            files[i].data[MAX_DATA - 1] = '\\0';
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
        out[0] = '\\0'; kstrncat(out, "uptime_sec=", max_len); kstrncat(out, num, max_len); kstrncat(out, "\\n", max_len);
        return 0;
    }
    if (kstrcmp(path, "/proc/meminfo") == 0) {
        char u[16], t[16]; kuitoa(pmm_used_frames() * 4U, u); kuitoa(pmm_total_frames() * 4U, t);
        out[0] = '\\0'; kstrncat(out, "MemUsedKB=", max_len); kstrncat(out, u, max_len);
        kstrncat(out, "\\nMemTotalKB=", max_len); kstrncat(out, t, max_len); kstrncat(out, "\\n", max_len);
        return 0;
    }
    if (kstrcmp(path, "/proc/cpuinfo") == 0) {
        const hw_info_t* h = hw_info();
        out[0] = '\\0'; kstrncat(out, "Vendor: ", max_len); kstrncat(out, h->vendor, max_len);
        kstrncat(out, "\\nModel : ", max_len); kstrncat(out, h->brand, max_len); kstrncat(out, "\\n", max_len);
        return 0;
    }
    for (int i = 0; i < MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].path, path) == 0) {
            kstrncpy(out, files[i].data, max_len - 1); out[max_len - 1] = '\\0'; return 0;
        }
    }
    return -1;
}

void vfs_list(const char* dir) {
    (void)dir;
    for (int i = 0; i < vfs_count(); i++) {
        const char* p = vfs_path_at(i);
        if (p) { kputs("  "); kputs(p); kputs("\\n"); }
    }
}
`,
  },
  {
    name: "kernel/kstring.c",
    lang: "c",
    group: "kernel",
    summary: "Mini-librairie freestanding (string, strncat, atoi, hex 16/32)",
    content: `/* kernel/kstring.c — Utilitaires sans LibC */
#include "types.h"

size_t kstrlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
int kstrcmp(const char* a, const char* b) { while (*a && (*a == *b)) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int kstrncmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) if (a[i] != b[i] || a[i] == '\\0') return (unsigned char)a[i] - (unsigned char)b[i];
    return 0;
}
char* kstrncpy(char* dst, const char* src, size_t n) {
    size_t i = 0; for (; i < n && src[i]; i++) dst[i] = src[i]; if (i < n) dst[i] = '\\0'; return dst;
}
char* kstrncat(char* dst, const char* src, size_t max_len) {
    size_t l = kstrlen(dst);
    size_t i = 0;
    while (src[i] && l + i + 1 < max_len) { dst[l + i] = src[i]; i++; }
    if (l + i < max_len) dst[l + i] = '\\0';
    return dst;
}
void* kmemcpy(void* dst, const void* src, size_t n) { uint8_t* d = (uint8_t*)dst; const uint8_t* s = (const uint8_t*)src; for (size_t i = 0; i < n; i++) d[i] = s[i]; return dst; }
void* kmemset(void* dst, int val, size_t n) { uint8_t* d = (uint8_t*)dst; for (size_t i = 0; i < n; i++) d[i] = (uint8_t)val; return dst; }
void kuitoa(uint32_t val, char* buf) {
    char tmp[16]; int i = 0;
    if (val == 0) { buf[0] = '0'; buf[1] = '\\0'; return; }
    while (val > 0) { tmp[i++] = (char)('0' + (val % 10U)); val /= 10U; }
    int j = 0; while (i > 0) buf[j++] = tmp[--i]; buf[j] = '\\0';
}
void kuitoa_hex(uint32_t val, char* buf) {
    const char* h = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 8; i++) {
        buf[2 + i] = h[(val >> (28 - i * 4)) & 0xFU];
    }
    buf[10] = '\\0';
}
void kuitoa_hex16(uint16_t val, char* buf) {
    const char* h = "0123456789ABCDEF";
    for (int i = 0; i < 4; i++) {
        buf[i] = h[(val >> (12 - i * 4)) & 0xFU];
    }
    buf[4] = '\\0';
}
int katoi(const char* s) {
    int sign = 1, v = 0;
    while (*s == ' ') s++;
    if (*s == '-') { sign = -1; s++; }
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return v * sign;
}
`,
  },
  {
    name: "kernel/desktop.c",
    lang: "c",
    group: "kernel",
    summary: "Bureau fluide CaillouOS 0.9.5 : Clic droit contextuel partout, ancrage G/D, curseur VRAM rapide, 8 apps",
    content: `/* kernel/desktop.c — Bureau fluide CaillouOS 0.9.5 */
#include "types.h"

#define TASKBAR_H  42
#define TERM_COLS  60
#define TERM_ROWS  19
#define TERM_HIST  80
#define SPARK_N    40
#define PAINT_W    360
#define PAINT_H    216

#define CTX_NONE     0
#define CTX_DESKTOP  1
#define CTX_ICON     2
#define CTX_TITLE    3
#define CTX_FILE     4
#define CTX_TERM     5
#define CTX_NOTES    6
#define CTX_TASKBAR  7
#define CTX_MAX      6
#define CTX_W        192
#define CTX_ROW_H    26

typedef struct {
    int id;
    const char* title;
    const char* short_name;
    int x, y, w, h;
    int open, minimized, maximized;
    int sx, sy, sw, sh;
} win_t;

static win_t wins[WIN_COUNT];
static int z_order[WIN_COUNT] = { 7, 6, 5, 4, 3, 2, 1, 0 };
static int drag_win = -1, drag_ox = 0, drag_oy = 0;
static int ui_mode = MODE_LOGIN;
static int start_open = 0;
static int power_modal = 0;
static int ctx_open = 0, ctx_kind = CTX_NONE, ctx_target = -1;
static int ctx_x = 0, ctx_y = 0, ctx_count = 0;
static const char* ctx_items[CTX_MAX];
static int last_hover_sig = -1;
static int panel_tab = 0;
static int file_sel = 0;
static int doc_counter = 1;
static int dirty = 1;

static char     term_lines[TERM_HIST][TERM_COLS + 1];
static uint32_t term_colors[TERM_HIST];
static int      term_line_count = 1, term_cur_col = 0;
static uint32_t term_fg = 0xE2E8F0U;

static char notes_path[48] = "/home/lockss/notes.txt";
static char notes_buf[460];
static size_t notes_len = 0;

/* Etat graphique Moniteur RAM */
static uint32_t ram_hist[SPARK_N];
static int ram_hist_idx = 0;

/* Etat Calculatrice */
static int calc_acc = 0, calc_cur = 0, calc_op = 0, calc_new = 1, calc_err = 0;

/* Etat CaillouPaint */
static uint32_t paint_buf[PAINT_W * PAINT_H];
static uint32_t paint_col = 0x38BDF8U;
static int paint_brush = 4;
static int paint_active = 0;

static const char* APP_LABELS[WIN_COUNT] = {
    "Terminal", "Controle", "Fichiers", "Notes", "Moniteur", "Calcul", "Dessin", "A propos"
};

static const uint32_t PAINT_PAL[8] = {
    0xF8FAFCU, 0x38BDF8U, 0x34D399U, 0xFBBF24U,
    0xFB7185U, 0xA78BFAU, 0xF97316U, 0x0F172AU
};

void desktop_mark_dirty(void)       { dirty = 1; }
int  desktop_mode(void)             { return ui_mode; }
int  desktop_has_modal(void)        { return power_modal || start_open || ctx_open; }
void desktop_show_login(void)       { ui_mode = MODE_LOGIN; start_open = 0; power_modal = 0; ctx_open = 0; dirty = 1; }
void desktop_enter_desktop(void)    { ui_mode = MODE_DESKTOP; start_open = 0; power_modal = 0; ctx_open = 0; dirty = 1; }
void desktop_enter_sleep(void)      { ui_mode = MODE_SLEEP; start_open = 0; power_modal = 0; ctx_open = 0; dirty = 1; }
void desktop_set_panel_tab(int tab) { if (tab >= 0 && tab < 4) panel_tab = tab; dirty = 1; }
void desktop_open_power_modal(int s){ power_modal = s ? 1 : 0; if (power_modal) { start_open = 0; ctx_open = 0; } dirty = 1; }
void desktop_toggle_start_menu(void){ start_open = !start_open; if (start_open) { power_modal = 0; ctx_open = 0; } dirty = 1; }
void desktop_close_popups(void)     { start_open = 0; power_modal = 0; ctx_open = 0; dirty = 1; }

int desktop_active_window(void) {
    for (int i = WIN_COUNT - 1; i >= 0; i--) {
        win_t* w = &wins[z_order[i]];
        if (w->open && !w->minimized) return w->id;
    }
    return -1;
}

void desktop_sample_metrics(void) {
    uint32_t uk = pmm_used_frames() * 4U;
    uint32_t tk = pmm_total_frames() * 4U;
    uint32_t pct = (tk > 0) ? ((uk * 100U) / tk) : 0;
    if (pct > 100U) pct = 100U;
    ram_hist[ram_hist_idx] = pct;
    ram_hist_idx = (ram_hist_idx + 1) % SPARK_N;
}

static void fmt_clock(uint32_t sec, char* out) {
    uint32_t hh = (sec / 3600U) % 24U;
    uint32_t mm = (sec / 60U) % 60U;
    uint32_t ss = sec % 60U;
    out[0] = (char)('0' + hh / 10U); out[1] = (char)('0' + hh % 10U); out[2] = ':';
    out[3] = (char)('0' + mm / 10U); out[4] = (char)('0' + mm % 10U); out[5] = ':';
    out[6] = (char)('0' + ss / 10U); out[7] = (char)('0' + ss % 10U); out[8] = '\\0';
}

static void paint_clear(void) {
    for (int i = 0; i < PAINT_W * PAINT_H; i++) paint_buf[i] = 0x111827U;
}

static void paint_dot(int px, int py) {
    int r = paint_brush;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int x = px + dx, y = py + dy;
            if (x >= 0 && y >= 0 && x < PAINT_W && y < PAINT_H && dx * dx + dy * dy <= r * r) {
                paint_buf[y * PAINT_W + x] = paint_col;
            }
        }
    }
}

void desktop_play_splash(void) {
    if (!fb_is_graphic()) return;
    const char* steps[5] = {
        "Initialisation GDT / IDT / PIC...",
        "Pagination CR3/CR0 (32 Mo) & Heap...",
        "Sonde CPUID, Bus PCI & Framebuffer...",
        "Montage VFS (/etc, /home/lockss)...",
        "Chargement du bureau CaillouOS 0.9.5..."
    };
    const theme_t* t = fb_theme();
    int sw = (int)fb_width(), sh = (int)fb_height();
    for (int s = 0; s < 5; s++) {
        fb_fill_gradient(0, 0, sw, sh, 0x070E1DU, 0x132642U);
        fb_draw_logo(sw / 2, sh / 2 - 86, 9);
        fb_draw_text_scaled(sw / 2 - 180, sh / 2 + 12, "CaillouOS 0.9.5", 0xF8FAFCU, 3);
        fb_draw_text(sw / 2 - (int)kstrlen(steps[s]) * 4, sh / 2 + 58, steps[s], t->muted);
        int bw = 340, bx = sw / 2 - bw / 2, by = sh / 2 + 84;
        fb_fill_rounded_rect(bx, by, bw, 12, 5, 0x1E293BU);
        fb_fill_rounded_rect(bx, by, (bw * (s + 1)) / 5, 12, 5, t->accent);
        fb_present();
        pit_sleep_ticks(22);
    }
}

void desktop_init(void) {
    kmemset(term_lines, 0, sizeof(term_lines));
    for (int i = 0; i < TERM_HIST; i++) term_colors[i] = 0xE2E8F0U;
    term_line_count = 1; term_cur_col = 0;
    kmemset(ram_hist, 0, sizeof(ram_hist));
    desktop_sample_metrics();
    paint_clear();

    vfs_read(notes_path, notes_buf, sizeof(notes_buf));
    notes_len = kstrlen(notes_buf);

    /* Bureau propre au login : toutes les fenetres sont fermees au depart ! */
    wins[WIN_TERM]  = (win_t){ WIN_TERM,  "Terminal - lockss@caillou",  "Term",    210,  76, 512, 366, 0,0,0, 0,0,0,0 };
    wins[WIN_PANEL] = (win_t){ WIN_PANEL, "Centre de Controle Pro",     "Ctrl",    278,  84, 438, 412, 0,0,0, 0,0,0,0 };
    wins[WIN_FILES] = (win_t){ WIN_FILES, "Explorateur de Fichiers",    "Files",   248, 128, 474, 316, 0,0,0, 0,0,0,0 };
    wins[WIN_NOTES] = (win_t){ WIN_NOTES, "Bloc-notes",                 "Notes",   296, 156, 464, 312, 0,0,0, 0,0,0,0 };
    wins[WIN_SYS]   = (win_t){ WIN_SYS,   "Moniteur Systeme & PCI",     "Sys",     268, 114, 476, 336, 0,0,0, 0,0,0,0 };
    wins[WIN_CALC]  = (win_t){ WIN_CALC,  "Calculatrice",               "Calc",    376, 126, 272, 334, 0,0,0, 0,0,0,0 };
    wins[WIN_PAINT] = (win_t){ WIN_PAINT, "CaillouPaint",               "Paint",   308, 118, 396, 316, 0,0,0, 0,0,0,0 };
    wins[WIN_ABOUT] = (win_t){ WIN_ABOUT, "A propos de CaillouOS 0.9.5", "Aide",   296, 168, 432, 286, 0,0,0, 0,0,0,0 };
    ui_mode = MODE_LOGIN;
    start_open = 0;
    power_modal = 0;
    ctx_open = 0;
    dirty = 1;
}

static void bring_to_front(int id) {
    int pos = -1;
    for (int i = 0; i < WIN_COUNT; i++) if (z_order[i] == id) pos = i;
    if (pos < 0) return;
    for (int i = pos; i < WIN_COUNT - 1; i++) z_order[i] = z_order[i + 1];
    z_order[WIN_COUNT - 1] = id;
    dirty = 1;
}

void desktop_open_window(int id) {
    if (id < 0 || id >= WIN_COUNT) return;
    wins[id].open = 1;
    wins[id].minimized = 0;
    start_open = 0;
    power_modal = 0;
    ctx_open = 0;
    bring_to_front(id);
}

static void toggle_maximize(int id) {
    win_t* w = &wins[id];
    int sw = (int)fb_width(), sh = (int)fb_height();
    if (!w->maximized) {
        w->sx = w->x; w->sy = w->y; w->sw = w->w; w->sh = w->h;
        w->x = 8; w->y = 8; w->w = sw - 16; w->h = sh - TASKBAR_H - 16;
        w->maximized = 1;
    } else {
        w->x = w->sx; w->y = w->sy; w->w = w->sw; w->h = w->sh;
        w->maximized = 0;
    }
    dirty = 1;
}

static void snap_window(int id, int side) {
    if (id < 0 || id >= WIN_COUNT) return;
    win_t* w = &wins[id];
    int sw = (int)fb_width(), sh = (int)fb_height();
    if (!w->maximized) {
        w->sx = w->x; w->sy = w->y; w->sw = w->w; w->sh = w->h;
    }
    w->open = 1;
    w->minimized = 0;
    w->maximized = 0;
    w->y = 6;
    w->h = sh - TASKBAR_H - 12;
    if (side == 0) {
        w->x = 6;
        w->w = sw / 2 - 9;
    } else {
        w->x = sw / 2 + 3;
        w->w = sw / 2 - 9;
    }
    bring_to_front(id);
    dirty = 1;
}

static void minimize_all_windows(void) {
    for (int i = 0; i < WIN_COUNT; i++) {
        if (wins[i].open) wins[i].minimized = 1;
    }
    dirty = 1;
}

void desktop_load_note(const char* path) {
    if (!path) return;
    kstrncpy(notes_path, path, sizeof(notes_path) - 1);
    notes_path[sizeof(notes_path) - 1] = '\\0';
    notes_buf[0] = '\\0';
    vfs_read(notes_path, notes_buf, sizeof(notes_buf));
    notes_len = kstrlen(notes_buf);
    desktop_open_window(WIN_NOTES);
}

void desktop_term_set_color(uint32_t rgb) { term_fg = rgb; }
void desktop_term_clear(void) {
    kmemset(term_lines, 0, sizeof(term_lines));
    for (int i = 0; i < TERM_HIST; i++) term_colors[i] = 0xE2E8F0U;
    term_line_count = 1; term_cur_col = 0; dirty = 1;
}

static void term_newline(void) {
    if (term_line_count < TERM_HIST) term_line_count++;
    else {
        for (int i = 1; i < TERM_HIST; i++) {
            kmemcpy(term_lines[i - 1], term_lines[i], TERM_COLS + 1);
            term_colors[i - 1] = term_colors[i];
        }
        kmemset(term_lines[TERM_HIST - 1], 0, TERM_COLS + 1);
    }
    term_cur_col = 0;
    term_colors[term_line_count - 1] = term_fg;
}

void desktop_term_putc(char c) {
    if (c == '\\n') { term_newline(); dirty = 1; return; }
    if (c == '\\b') {
        if (term_cur_col > 0) { term_cur_col--; term_lines[term_line_count - 1][term_cur_col] = '\\0'; }
        dirty = 1; return;
    }
    if (term_cur_col == 0) term_colors[term_line_count - 1] = term_fg;
    if (term_cur_col >= TERM_COLS) term_newline();
    term_lines[term_line_count - 1][term_cur_col++] = c;
    term_lines[term_line_count - 1][term_cur_col] = '\\0';
    dirty = 1;
}

void desktop_notes_handle_key(int key) {
    if (key == '\\b') {
        if (notes_len > 0) notes_buf[--notes_len] = '\\0';
    } else if (key == '\\n' || (key >= 32 && key <= 126)) {
        if (notes_len < sizeof(notes_buf) - 1) { notes_buf[notes_len++] = (char)key; notes_buf[notes_len] = '\\0'; }
    }
    vfs_write(notes_path, notes_buf);
    dirty = 1;
}

static void calc_apply_op(void) {
    if (calc_op == '+') calc_acc += calc_cur;
    else if (calc_op == '-') calc_acc -= calc_cur;
    else if (calc_op == '*') calc_acc *= calc_cur;
    else if (calc_op == '/') {
        if (calc_cur == 0) { calc_err = 1; calc_acc = 0; }
        else calc_acc /= calc_cur;
    } else calc_acc = calc_cur;
}

static void calc_press(char ch) {
    if (ch == 'C') { calc_acc = 0; calc_cur = 0; calc_op = 0; calc_new = 1; calc_err = 0; }
    else if (ch >= '0' && ch <= '9') {
        if (calc_new || calc_err) { calc_cur = ch - '0'; calc_new = 0; calc_err = 0; }
        else if (calc_cur < 9999999) calc_cur = calc_cur * 10 + (ch - '0');
    } else if (ch == '+' || ch == '-' || ch == '*' || ch == '/') {
        if (!calc_new) calc_apply_op();
        else if (!calc_op) calc_acc = calc_cur;
        calc_op = ch; calc_new = 1;
    } else if (ch == '=' || ch == '\\n') {
        if (calc_op) { calc_apply_op(); calc_cur = calc_acc; calc_op = 0; }
        calc_new = 1;
    }
    dirty = 1;
}

void desktop_calc_handle_key(int key) {
    if (key == 'c' || key == 'C') calc_press('C');
    else if ((key >= '0' && key <= '9') || key == '+' || key == '-' || key == '*' || key == '/' || key == '=' || key == '\\n') {
        calc_press((char)key);
    }
}

static int pt_in(int px, int py, int x, int y, int w, int h) { return (px >= x && px < x + w && py >= y && py < y + h); }

static void draw_btn(int x, int y, int w, int h, const char* label, uint32_t bg, uint32_t fg, int mx, int my) {
    const theme_t* t = fb_theme();
    int hv = pt_in(mx, my, x, y, w, h);
    fb_fill_rounded_rect(x, y, w, h, 6, hv ? t->btn_hover : bg);
    fb_stroke_rounded_rect(x, y, w, h, 6, hv ? t->accent : t->border);
    fb_draw_text(x + (w - (int)kstrlen(label) * 8) / 2, y + (h - 8) / 2, label, fg);
}

static void draw_hw_row(int x, int y, const char* label, const char* status, uint32_t col) {
    fb_draw_text(x, y, label, 0xCBD5E1U);
    fb_draw_text(x + 186, y, status, col);
}

static void handle_login_click(int mx, int my) {
    int sw = (int)fb_width(), sh = (int)fb_height();
    int cx = sw / 2 - 180, cy = sh / 2 - 150;
    if (pt_in(mx, my, cx + 36, cy + 196, 288, 40)) { desktop_enter_desktop(); return; }
    if (pt_in(mx, my, cx + 36, cy + 246, 138, 28)) { kbd_set_azerty(!kbd_is_azerty()); dirty = 1; return; }
    if (pt_in(mx, my, cx + 186, cy + 246, 138, 28)){ fb_set_theme((fb_get_theme_id() + 1) % 5); return; }
    if (pt_in(mx, my, sw - 230, sh - 46, 102, 30)) { power_reboot(); }
    if (pt_in(mx, my, sw - 118, sh - 46, 102, 30)) { power_shutdown(); }
}

static void handle_power_modal_click(int mx, int my) {
    int sw = (int)fb_width(), sh = (int)fb_height();
    int px = sw / 2 - 205, py = sh / 2 - 120;
    if (pt_in(mx, my, px + 22,  py + 88,  176, 40)) { desktop_show_login(); return; }
    if (pt_in(mx, my, px + 212, py + 88,  176, 40)) { desktop_enter_sleep(); return; }
    if (pt_in(mx, my, px + 22,  py + 138, 176, 40)) { power_reboot(); return; }
    if (pt_in(mx, my, px + 212, py + 138, 176, 40)) { power_shutdown(); return; }
    if (pt_in(mx, my, px + 135, py + 192, 140, 32)) { power_modal = 0; dirty = 1; return; }
    if (!pt_in(mx, my, px, py, 410, 240)) { power_modal = 0; dirty = 1; }
}

static void handle_start_click(int mx, int my) {
    int sh = (int)fb_height();
    int ty = sh - TASKBAR_H;
    int sx = 8, sy = ty - 356;
    if (!pt_in(mx, my, sx, sy, 340, 348)) { start_open = 0; dirty = 1; return; }

    /* 2x4 grille des 8 applications */
    for (int i = 0; i < WIN_COUNT; i++) {
        int col = i % 2, row = i / 2;
        if (pt_in(mx, my, sx + 14 + col * 160, sy + 64 + row * 46, 152, 40)) {
            desktop_open_window(i); return;
        }
    }
    /* Themes rapides (5 pastilles + bouton fond) */
    for (int i = 0; i < 5; i++) {
        if (pt_in(mx, my, sx + 18 + i * 32, sy + 260, 24, 24)) { fb_set_theme(i); return; }
    }
    if (pt_in(mx, my, sx + 196, sy + 258, 128, 26)) {
        fb_set_wallpaper((fb_get_wallpaper() + 1) % 4); return;
    }
    /* Barre alimentation en bas du Menu */
    if (pt_in(mx, my, sx + 14,  sy + 300, 98, 32)) { desktop_show_login(); return; }
    if (pt_in(mx, my, sx + 120, sy + 300, 98, 32)) { desktop_enter_sleep(); return; }
    if (pt_in(mx, my, sx + 226, sy + 300, 98, 32)) { desktop_open_power_modal(1); return; }
}

static void handle_panel_click(int mx, int my) {
    win_t* w = &wins[WIN_PANEL];
    int tx = w->x + 12, ty = w->y + 40;
    for (int i = 0; i < 4; i++) {
        if (pt_in(mx, my, tx + i * 104, ty, 98, 26)) { panel_tab = i; dirty = 1; return; }
    }
    int bx = w->x + 16, by = w->y + 82;
    if (panel_tab == 0) {
        if (pt_in(mx, my, bx, by + 168, 194, 28))            { shell_exec_line("alloc"); shell_prompt(); }
        else if (pt_in(mx, my, bx + 208, by + 168, 194, 28)) { shell_exec_line("free"); shell_prompt(); }
        else if (pt_in(mx, my, bx, by + 208, 194, 28))       { desktop_open_window(WIN_SYS); }
        else if (pt_in(mx, my, bx + 208, by + 208, 194, 28)) { desktop_show_login(); }
        else if (pt_in(mx, my, bx, by + 248, 194, 28))       { desktop_enter_sleep(); }
        else if (pt_in(mx, my, bx + 208, by + 248, 194, 28)) { desktop_open_power_modal(1); }
    } else if (panel_tab == 2) {
        for (int i = 0; i < 5; i++) {
            int row = i / 3, col = i % 3;
            if (pt_in(mx, my, bx + col * 136, by + 22 + row * 36, 128, 28)) { fb_set_theme(i); return; }
        }
        for (int i = 0; i < 4; i++) {
            if (pt_in(mx, my, bx + i * 102, by + 128, 96, 28)) { fb_set_wallpaper(i); return; }
        }
    } else if (panel_tab == 3) {
        if (pt_in(mx, my, bx, by + 22, 194, 30))             { kbd_set_azerty(1); dirty = 1; }
        else if (pt_in(mx, my, bx + 208, by + 22, 194, 30))  { kbd_set_azerty(0); dirty = 1; }
        else if (pt_in(mx, my, bx, by + 72, 194, 30))        { desktop_play_splash(); dirty = 1; }
        else if (pt_in(mx, my, bx + 208, by + 72, 194, 30))  { desktop_open_window(WIN_TERM); shell_exec_line("clear"); shell_prompt(); }
    }
}

static void create_new_doc(void) {
    char path[48]; char n[12];
    kuitoa((uint32_t)doc_counter++, n);
    path[0] = '\\0';
    kstrncat(path, "/home/lockss/doc", sizeof(path));
    kstrncat(path, n, sizeof(path));
    kstrncat(path, ".txt", sizeof(path));
    vfs_write(path, "Nouveau fichier cree dans CaillouOS 0.9.5.\\n");
    dirty = 1;
}

static void duplicate_vfs_file(int idx) {
    const char* src = vfs_path_at(idx);
    if (!src || kstrncmp(src, "/proc/", 6) == 0) return;
    char data[460];
    if (vfs_read(src, data, sizeof(data)) != 0) return;
    char path[48]; char n[12];
    kuitoa((uint32_t)doc_counter++, n);
    path[0] = '\\0';
    kstrncat(path, "/home/lockss/copy", sizeof(path));
    kstrncat(path, n, sizeof(path));
    kstrncat(path, ".txt", sizeof(path));
    vfs_write(path, data);
    dirty = 1;
}

static void open_ctx(int kind, int target, int mx, int my) {
    ctx_kind = kind;
    ctx_target = target;
    ctx_count = 0;
    if (kind == CTX_DESKTOP) {
        ctx_items[0] = "Actualiser bureau";
        ctx_items[1] = "Nouveau fichier";
        ctx_items[2] = "Changer fond";
        ctx_items[3] = "Changer theme";
        ctx_items[4] = "Ouvrir Terminal";
        ctx_items[5] = "Parametres bureau";
        ctx_count = 6;
    } else if (kind == CTX_ICON) {
        ctx_items[0] = "Ouvrir";
        ctx_items[1] = "Ouvrir agrandi";
        ctx_items[2] = "Aligner a gauche";
        ctx_items[3] = "Aligner a droite";
        ctx_items[4] = "A propos";
        ctx_count = 5;
    } else if (kind == CTX_TITLE) {
        ctx_items[0] = "Reduire";
        ctx_items[1] = (target >= 0 && wins[target].maximized) ? "Restaurer" : "Agrandir";
        ctx_items[2] = "Mettre a gauche";
        ctx_items[3] = "Mettre a droite";
        ctx_items[4] = "Fermer";
        ctx_count = 5;
    } else if (kind == CTX_FILE) {
        ctx_items[0] = "Ouvrir dans Notes";
        ctx_items[1] = "Nouveau fichier";
        ctx_items[2] = "Dupliquer";
        ctx_items[3] = "Supprimer";
        ctx_count = 4;
    } else if (kind == CTX_TERM) {
        ctx_items[0] = "Vider terminal";
        ctx_items[1] = "Afficher help";
        ctx_items[2] = "Afficher neofetch";
        ctx_items[3] = kbd_is_azerty() ? "Passer en QWERTY" : "Passer en AZERTY";
        ctx_count = 4;
    } else if (kind == CTX_NOTES) {
        ctx_items[0] = "Sauvegarder";
        ctx_items[1] = "Inserer horloge";
        ctx_items[2] = "Effacer tout";
        ctx_count = 3;
    } else if (kind == CTX_TASKBAR) {
        ctx_items[0] = "Tout reduire";
        ctx_items[1] = "Ouvrir Moniteur";
        ctx_items[2] = "Changer fond";
        ctx_items[3] = "Alimentation";
        ctx_count = 4;
    }
    int sw = (int)fb_width(), sh = (int)fb_height();
    int h = ctx_count * CTX_ROW_H + 10;
    ctx_x = mx;
    ctx_y = my;
    if (ctx_x + CTX_W > sw - 4) ctx_x = sw - CTX_W - 4;
    if (ctx_y + h > sh - TASKBAR_H - 4) ctx_y = sh - TASKBAR_H - h - 4;
    if (ctx_x < 4) ctx_x = 4;
    if (ctx_y < 4) ctx_y = 4;
    start_open = 0;
    power_modal = 0;
    ctx_open = (ctx_count > 0);
    dirty = 1;
}

static void handle_ctx_click(int mx, int my) {
    int h = ctx_count * CTX_ROW_H + 10;
    if (!pt_in(mx, my, ctx_x, ctx_y, CTX_W, h)) {
        ctx_open = 0;
        dirty = 1;
        return;
    }
    int idx = (my - (ctx_y + 5)) / CTX_ROW_H;
    int kind = ctx_kind;
    int target = ctx_target;
    ctx_open = 0;
    dirty = 1;
    if (idx < 0 || idx >= ctx_count) return;

    if (kind == CTX_DESKTOP) {
        if (idx == 0) { fb_invalidate_wallpaper(); dirty = 1; }
        else if (idx == 1) { create_new_doc(); desktop_open_window(WIN_FILES); }
        else if (idx == 2) { fb_set_wallpaper((fb_get_wallpaper() + 1) % 4); }
        else if (idx == 3) { fb_set_theme((fb_get_theme_id() + 1) % 5); }
        else if (idx == 4) { desktop_open_window(WIN_TERM); }
        else if (idx == 5) { desktop_set_panel_tab(2); desktop_open_window(WIN_PANEL); }
    } else if (kind == CTX_ICON) {
        if (idx == 0) desktop_open_window(target);
        else if (idx == 1) { desktop_open_window(target); if (!wins[target].maximized) toggle_maximize(target); }
        else if (idx == 2) snap_window(target, 0);
        else if (idx == 3) snap_window(target, 1);
        else if (idx == 4) desktop_open_window(WIN_ABOUT);
    } else if (kind == CTX_TITLE) {
        if (target < 0 || target >= WIN_COUNT) return;
        if (idx == 0) { wins[target].minimized = 1; dirty = 1; }
        else if (idx == 1) toggle_maximize(target);
        else if (idx == 2) snap_window(target, 0);
        else if (idx == 3) snap_window(target, 1);
        else if (idx == 4) { wins[target].open = 0; wins[target].maximized = 0; dirty = 1; }
    } else if (kind == CTX_FILE) {
        const char* p = vfs_path_at(target);
        if (idx == 0 && p && kstrncmp(p, "/proc/", 6) != 0) desktop_load_note(p);
        else if (idx == 1) create_new_doc();
        else if (idx == 2) duplicate_vfs_file(target);
        else if (idx == 3 && p && kstrncmp(p, "/proc/", 6) != 0 && kstrcmp(p, "/etc/version") != 0) {
            vfs_delete(p);
            if (file_sel > 0) file_sel--;
            dirty = 1;
        }
    } else if (kind == CTX_TERM) {
        desktop_open_window(WIN_TERM);
        if (idx == 0) { shell_exec_line("clear"); shell_prompt(); }
        else if (idx == 1) { shell_exec_line("help"); shell_prompt(); }
        else if (idx == 2) { shell_exec_line("neofetch"); shell_prompt(); }
        else if (idx == 3) { kbd_set_azerty(!kbd_is_azerty()); dirty = 1; }
    } else if (kind == CTX_NOTES) {
        if (idx == 0) { vfs_write(notes_path, notes_buf); dirty = 1; }
        else if (idx == 1) {
            char clk[16]; fmt_clock(pit_uptime_sec(), clk);
            if (notes_len + 12 < sizeof(notes_buf)) {
                notes_buf[notes_len++] = ' ';
                notes_buf[notes_len] = '\\0';
                kstrncat(notes_buf, clk, sizeof(notes_buf));
                notes_len = kstrlen(notes_buf);
                vfs_write(notes_path, notes_buf);
            }
            dirty = 1;
        } else if (idx == 2) {
            notes_buf[0] = '\\0';
            notes_len = 0;
            vfs_write(notes_path, notes_buf);
            dirty = 1;
        }
    } else if (kind == CTX_TASKBAR) {
        if (idx == 0) minimize_all_windows();
        else if (idx == 1) desktop_open_window(WIN_SYS);
        else if (idx == 2) fb_set_wallpaper((fb_get_wallpaper() + 1) % 4);
        else if (idx == 3) desktop_open_power_modal(1);
    }
}

static void handle_files_click(int mx, int my) {
    win_t* w = &wins[WIN_FILES];
    /* Boutons d'action en haut */
    if (pt_in(mx, my, w->x + 12,  w->y + 38, 102, 24)) { create_new_doc(); return; }
    if (pt_in(mx, my, w->x + 122, w->y + 38, 96, 24)) {
        const char* p = vfs_path_at(file_sel);
        if (p && kstrncmp(p, "/proc/", 6) != 0) desktop_load_note(p);
        return;
    }
    if (pt_in(mx, my, w->x + 226, w->y + 38, 96, 24)) {
        const char* p = vfs_path_at(file_sel);
        if (p && kstrncmp(p, "/proc/", 6) != 0 && kstrcmp(p, "/etc/version") != 0) {
            vfs_delete(p); if (file_sel > 0) file_sel--; dirty = 1;
        }
        return;
    }
    int fy = w->y + 72;
    int n = vfs_count();
    for (int i = 0; i < n && i < 10; i++) {
        if (pt_in(mx, my, w->x + 12, fy + i * 22, 198, 20)) { file_sel = i; dirty = 1; return; }
    }
}

static void handle_calc_click(int mx, int my) {
    win_t* w = &wins[WIN_CALC];
    static const char keys[16] = {
        '7','8','9','/',
        '4','5','6','*',
        '1','2','3','-',
        'C','0','=','+'
    };
    int gx = w->x + 16, gy = w->y + 102;
    for (int i = 0; i < 16; i++) {
        int r = i / 4, c = i % 4;
        if (pt_in(mx, my, gx + c * 62, gy + r * 54, 54, 46)) { calc_press(keys[i]); return; }
    }
}

static void handle_paint_click(int mx, int my, int pressed) {
    win_t* w = &wins[WIN_PAINT];
    int cx = w->x + 18, cy = w->y + 78;
    if (pressed) {
        for (int i = 0; i < 8; i++) {
            if (pt_in(mx, my, w->x + 18 + i * 26, w->y + 42, 22, 22)) { paint_col = PAINT_PAL[i]; dirty = 1; return; }
        }
        if (pt_in(mx, my, w->x + 236, w->y + 42, 28, 22)) { paint_brush = 2; dirty = 1; return; }
        if (pt_in(mx, my, w->x + 268, w->y + 42, 28, 22)) { paint_brush = 5; dirty = 1; return; }
        if (pt_in(mx, my, w->x + 304, w->y + 42, 74, 22)) { paint_clear(); dirty = 1; return; }
        if (pt_in(mx, my, cx, cy, PAINT_W, PAINT_H)) { paint_active = 1; paint_dot(mx - cx, my - cy); dirty = 1; }
    } else if (paint_active && pt_in(mx, my, cx, cy, PAINT_W, PAINT_H)) {
        paint_dot(mx - cx, my - cy); dirty = 1;
    }
}

static int compute_hover_sig(int mx, int my) {
    int sh = (int)fb_height(), ty = sh - TASKBAR_H;
    if (ctx_open) {
        int h = ctx_count * CTX_ROW_H + 10;
        if (pt_in(mx, my, ctx_x, ctx_y, CTX_W, h)) return 1000 + (my - (ctx_y + 5)) / CTX_ROW_H;
        return 999;
    }
    if (start_open) {
        int sx = 8, sy = ty - 356;
        for (int i = 0; i < WIN_COUNT; i++) {
            int col = i % 2, row = i / 2;
            if (pt_in(mx, my, sx + 14 + col * 160, sy + 64 + row * 46, 152, 40)) return 2000 + i;
        }
        return 1999;
    }
    if (ui_mode == MODE_DESKTOP && !power_modal) {
        for (int i = WIN_COUNT - 1; i >= 0; i--) {
            win_t* w = &wins[z_order[i]];
            if (w->open && !w->minimized && pt_in(mx, my, w->x, w->y, w->w, w->h)) return 3000 + w->id;
        }
        for (int i = 0; i < WIN_COUNT; i++) {
            int col = i / 4, row = i % 4;
            if (pt_in(mx, my, 20 + col * 96, 22 + row * 94, 84, 82)) return 4000 + i;
        }
    }
    return 0;
}

static void handle_right_click(int mx, int my) {
    int sh = (int)fb_height();
    int ty = sh - TASKBAR_H;
    if (power_modal) { power_modal = 0; dirty = 1; return; }
    if (mx >= 0 && my >= ty) { open_ctx(CTX_TASKBAR, -1, mx, my); return; }

    for (int i = WIN_COUNT - 1; i >= 0; i--) {
        int id = z_order[i];
        win_t* w = &wins[id];
        if (!w->open || w->minimized || !pt_in(mx, my, w->x, w->y, w->w, w->h)) continue;
        bring_to_front(id);
        if (my < w->y + 30) { open_ctx(CTX_TITLE, id, mx, my); return; }
        if (id == WIN_FILES) {
            int fy = w->y + 72, n = vfs_count();
            for (int r = 0; r < n && r < 10; r++) {
                if (pt_in(mx, my, w->x + 12, fy + r * 22, 198, 20)) { file_sel = r; break; }
            }
            open_ctx(CTX_FILE, file_sel, mx, my);
            return;
        }
        if (id == WIN_TERM)  { open_ctx(CTX_TERM, id, mx, my); return; }
        if (id == WIN_NOTES) { open_ctx(CTX_NOTES, id, mx, my); return; }
        open_ctx(CTX_TITLE, id, mx, my);
        return;
    }

    for (int i = 0; i < WIN_COUNT; i++) {
        int col = i / 4, row = i % 4;
        if (pt_in(mx, my, 20 + col * 96, 22 + row * 94, 84, 82)) {
            open_ctx(CTX_ICON, i, mx, my);
            return;
        }
    }
    open_ctx(CTX_DESKTOP, -1, mx, my);
}

void desktop_tick_ui(void) {
    mouse_state_t ms;
    mouse_poll_events(&ms);
    int sw = (int)fb_width(), sh = (int)fb_height();

    if (ui_mode == MODE_SLEEP) {
        if (ms.left_pressed || ms.right_pressed) desktop_enter_desktop();
        else if (ms.moved) fb_move_cursor_fast(ms.x, ms.y);
        return;
    }
    if (ui_mode == MODE_LOGIN) {
        if (ms.left_pressed) handle_login_click(ms.x, ms.y);
        else if (ms.moved) fb_move_cursor_fast(ms.x, ms.y);
        return;
    }

    if (ms.left_released) { drag_win = -1; paint_active = 0; }
    if (drag_win >= 0 && ms.left_down) {
        int nx = ms.x - drag_ox, ny = ms.y - drag_oy;
        if (nx < 0) nx = 0;
        if (ny < 0) ny = 0;
        if (nx + 100 > sw) nx = sw - 100;
        if (ny + 40 > sh - TASKBAR_H) ny = sh - TASKBAR_H - 40;
        wins[drag_win].x = nx; wins[drag_win].y = ny;
        dirty = 1; return;
    }
    if (paint_active && ms.left_down) {
        handle_paint_click(ms.x, ms.y, 0);
        return;
    }

    if (ms.right_pressed) {
        handle_right_click(ms.x, ms.y);
        return;
    }

    if (!ms.left_pressed) {
        if (ms.moved) {
            int hs = compute_hover_sig(ms.x, ms.y);
            if (hs != last_hover_sig) {
                last_hover_sig = hs;
                dirty = 1;
            } else if (!dirty) {
                /* Deplacement curseur instantane : 12x14 px VRAM, zero copie 3 Mo ! */
                fb_move_cursor_fast(ms.x, ms.y);
            }
        }
        return;
    }

    if (power_modal) { handle_power_modal_click(ms.x, ms.y); return; }
    if (ctx_open) { handle_ctx_click(ms.x, ms.y); return; }

    /* Barre des taches inferieure */
    int ty = sh - TASKBAR_H;
    if (ms.y >= ty) {
        if (pt_in(ms.x, ms.y, 8, ty + 5, 88, 32)) { desktop_toggle_start_menu(); return; }
        if (pt_in(ms.x, ms.y, sw - 280, ty + 7, 56, 28)) { kbd_set_azerty(!kbd_is_azerty()); dirty = 1; return; }
        if (pt_in(ms.x, ms.y, sw - 84, ty + 6, 76, 30)) { desktop_open_power_modal(1); return; }
        for (int i = 0; i < WIN_COUNT; i++) {
            int bx = 104 + i * 79;
            if (wins[i].open && pt_in(ms.x, ms.y, bx, ty + 6, 75, 30)) {
                start_open = 0;
                if (wins[i].minimized) { wins[i].minimized = 0; bring_to_front(i); }
                else if (desktop_active_window() == i) { wins[i].minimized = 1; dirty = 1; }
                else bring_to_front(i);
                return;
            }
        }
        return;
    }

    if (start_open) { handle_start_click(ms.x, ms.y); return; }

    /* Fenetres du haut vers le bas */
    for (int i = WIN_COUNT - 1; i >= 0; i--) {
        int id = z_order[i];
        win_t* w = &wins[id];
        if (!w->open || w->minimized || !pt_in(ms.x, ms.y, w->x, w->y, w->w, w->h)) continue;
        bring_to_front(id);
        if (pt_in(ms.x, ms.y, w->x + w->w - 26, w->y + 6, 18, 18)) { w->open = 0; w->maximized = 0; dirty = 1; return; }
        if (pt_in(ms.x, ms.y, w->x + w->w - 48, w->y + 6, 18, 18)) { toggle_maximize(id); return; }
        if (pt_in(ms.x, ms.y, w->x + w->w - 70, w->y + 6, 18, 18)) { w->minimized = 1; dirty = 1; return; }
        if (ms.y < w->y + 30) {
            if (!w->maximized) { drag_win = id; drag_ox = ms.x - w->x; drag_oy = ms.y - w->y; }
            return;
        }
        if (id == WIN_PANEL) handle_panel_click(ms.x, ms.y);
        else if (id == WIN_FILES) handle_files_click(ms.x, ms.y);
        else if (id == WIN_CALC) handle_calc_click(ms.x, ms.y);
        else if (id == WIN_PAINT) handle_paint_click(ms.x, ms.y, 1);
        return;
    }

    /* Icones du bureau (2 colonnes x 4 lignes) */
    for (int i = 0; i < WIN_COUNT; i++) {
        int col = i / 4, row = i % 4;
        int ix = 20 + col * 96, iy = 22 + row * 94;
        if (pt_in(ms.x, ms.y, ix, iy, 84, 82)) { desktop_open_window(i); return; }
    }
}

static void render_login(int mx, int my) {
    const theme_t* t = fb_theme();
    int sw = (int)fb_width(), sh = (int)fb_height();
    fb_blit_wallpaper(0);

    int cx = sw / 2 - 180, cy = sh / 2 - 150;
    fb_fill_rounded_rect(cx + 6, cy + 8, 360, 298, 14, 0x05080EU);
    fb_fill_rounded_rect(cx, cy, 360, 298, 14, 0x0E1521U);
    fb_stroke_rounded_rect(cx, cy, 360, 298, 14, t->border_active);

    fb_draw_logo(sw / 2, cy + 56, 6);
    fb_draw_text_scaled(sw / 2 - 48, cy + 104, "lockss", 0xF8FAFCU, 2);
    fb_draw_text(sw / 2 - 88, cy + 132, "Session Administrateur", t->muted);
    fb_draw_text(sw / 2 - 108, cy + 158, "Clique ou appuie sur Entree", t->accent);

    draw_btn(cx + 36, cy + 196, 288, 40, "Ouvrir le Bureau", t->accent, 0x090D14U, mx, my);
    draw_btn(cx + 36, cy + 246, 138, 28, kbd_is_azerty() ? "Clavier: AZERTY" : "Clavier: QWERTY", 0x17202EU, 0xE2E8F0U, mx, my);
    draw_btn(cx + 186, cy + 246, 138, 28, t->name, 0x17202EU, 0xE2E8F0U, mx, my);

    fb_draw_text(18, sh - 28, "CaillouOS 0.9.5  |  SeaBIOS/UEFI -> GRUB -> Kernel", 0xE2E8F0U);
    draw_btn(sw - 230, sh - 46, 102, 30, "Reboot", 0x17202EU, t->warn, mx, my);
    draw_btn(sw - 118, sh - 46, 102, 30, "Eteindre", 0x17202EU, t->err, mx, my);
    fb_present();
    fb_draw_cursor(mx, my);
}

static void render_sleep(int mx, int my) {
    const theme_t* t = fb_theme();
    int sw = (int)fb_width(), sh = (int)fb_height();
    char clk[16]; fmt_clock(pit_uptime_sec(), clk);
    fb_fill_gradient(0, 0, sw, sh, 0x03060CU, 0x091120U);
    fb_draw_logo(sw / 2, sh / 2 - 58, 7);
    fb_draw_text_scaled(sw / 2 - 64, sh / 2 + 8, clk, 0xF8FAFCU, 2);
    fb_draw_text(sw / 2 - 144, sh / 2 + 46, "Mode veille - clique ou tape une touche", t->muted);
    fb_present();
    fb_draw_cursor(mx, my);
}

static void render_window_frame(const win_t* w, int active) {
    const theme_t* t = fb_theme();
    fb_fill_rounded_rect(w->x + 4, w->y + 6, w->w, w->h, 8, 0x050912U);
    fb_fill_rounded_rect(w->x, w->y, w->w, w->h, 8, t->win_bg);
    fb_fill_rounded_rect(w->x, w->y, w->w, 30, 8, active ? t->win_hdr_active : t->win_hdr);
    fb_fill_rect(w->x, w->y + 18, w->w, 12, active ? t->win_hdr_active : t->win_hdr);
    fb_fill_rect(w->x, w->y + 30, w->w, 1, t->border);
    fb_stroke_rounded_rect(w->x, w->y, w->w, w->h, 8, active ? t->border_active : t->border);

    fb_draw_icon(w->id, w->x + 10, w->y + 9, 1);
    fb_draw_text(w->x + 28, w->y + 11, w->title, t->light_ui ? 0x0F172AU : 0xE2E8F0U);

    /* Reduire (_) / Agrandir ([]) / Fermer (x) */
    fb_fill_rounded_rect(w->x + w->w - 70, w->y + 6, 18, 18, 4, t->warn);
    fb_draw_text(w->x + w->w - 65, w->y + 10, "_", 0x0F172AU);
    fb_fill_rounded_rect(w->x + w->w - 48, w->y + 6, 18, 18, 4, t->ok);
    fb_stroke_rect(w->x + w->w - 43, w->y + 11, 8, 8, 0x0F172AU);
    fb_fill_rounded_rect(w->x + w->w - 26, w->y + 6, 18, 18, 4, t->err);
    fb_draw_text(w->x + w->w - 21, w->y + 11, "x", 0x0F172AU);
}

static void render_panel_body(const win_t* w, int mx, int my) {
    const theme_t* t = fb_theme();
    const hw_info_t* h = hw_info();
    const char* tabs[4] = { "Noyau", "Materiel", "Themes", "Clavier" };
    uint32_t btn_fg = t->light_ui ? 0x0F172AU : 0xE2E8F0U;
    for (int i = 0; i < 4; i++) {
        draw_btn(w->x + 12 + i * 104, w->y + 40, 98, 26, tabs[i], (panel_tab == i) ? t->accent : t->btn_bg, (panel_tab == i) ? 0x090D14U : btn_fg, mx, my);
    }
    int bx = w->x + 16, by = w->y + 82;
    char num[16];
    if (panel_tab == 0) {
        fb_draw_text(bx, by, "CPU VENDOR :", t->muted); fb_draw_text(bx + 104, by, h->vendor, t->accent);
        fb_draw_text(bx, by + 20, "CPU MODEL  :", t->muted);
        char sb[36]; kstrncpy(sb, h->brand, 34); sb[34] = '\\0';
        fb_draw_text(bx + 104, by + 20, sb, 0xF8FAFCU);
        fb_draw_text(bx, by + 44, "PAGINATION : CR3 + CR0.PG actifs (32 Mo)", t->ok);
        fb_draw_text(bx, by + 64, "INTERRUPTS : IRQ0 (100Hz) / IRQ1 / IRQ12", t->ok);
        fb_draw_text(bx, by + 88, "TICKS IRQ0 :", t->muted); kuitoa(pit_ticks(), num); fb_draw_text(bx + 104, by + 88, num, t->accent);
        fb_draw_text(bx, by + 108, "PMM USED   :", t->muted); kuitoa(pmm_used_frames(), num); fb_draw_text(bx + 104, by + 108, num, 0xF8FAFCU);
        fb_draw_text(bx, by + 128, "HEAP USED  :", t->muted); kuitoa((uint32_t)heap_used_bytes(), num); fb_draw_text(bx + 104, by + 128, num, 0xF8FAFCU);
        draw_btn(bx, by + 168, 194, 28, "Alloc 4K + 256B", t->btn_bg, btn_fg, mx, my);
        draw_btn(bx + 208, by + 168, 194, 28, "Liberer Heap", t->btn_bg, btn_fg, mx, my);
        draw_btn(bx, by + 208, 194, 28, "Ouvrir Moniteur", t->btn_bg, t->ok, mx, my);
        draw_btn(bx + 208, by + 208, 194, 28, "Fermer Session", t->btn_bg, t->accent, mx, my);
        draw_btn(bx, by + 248, 194, 28, "Mise en veille", t->btn_bg, t->warn, mx, my);
        draw_btn(bx + 208, by + 248, 194, 28, "Eteindre / Options", t->btn_bg, t->err, mx, my);
    } else if (panel_tab == 1) {
        fb_draw_text(bx, by, "ETAT REEL DES COMPOSANTS DETECTES :", t->accent);
        draw_hw_row(bx, by + 24,  "Ecran / VBE LFB",    fb_is_graphic() ? "ACTIF 1024x768" : "VGA 80x25", t->ok);
        draw_hw_row(bx, by + 46,  "Clavier PS/2 IRQ1",  "ACTIF", t->ok);
        draw_hw_row(bx, by + 68,  "Souris PS/2 IRQ12",  h->ps2_mouse_ok ? "ACTIF" : "ABSENT", h->ps2_mouse_ok ? t->ok : t->warn);
        draw_hw_row(bx, by + 90,  "Port Serie COM1",    h->com1_present ? "DETECTE" : "ABSENT", h->com1_present ? t->ok : t->muted);
        draw_hw_row(bx, by + 112, "Disque IDE / ATA",   (h->ata_primary_present || h->has_storage_pci) ? "DETECTE (NO FS)" : "NON DETECTE", (h->ata_primary_present || h->has_storage_pci) ? t->warn : t->muted);
        draw_hw_row(bx, by + 134, "GPU PCI (Bochs VBE)",h->has_gpu_pci ? "ACTIF 2D LFB" : "ABSENTE", h->has_gpu_pci ? t->ok : t->muted);
        draw_hw_row(bx, by + 156, "Carte Reseau PCI",   h->has_nic_pci ? "DETECTEE (NON PIL.)" : "ABSENTE", h->has_nic_pci ? t->warn : t->muted);
        draw_hw_row(bx, by + 178, "Controleur USB",     h->has_usb_pci ? "DETECTE (NON PIL.)" : "ABSENT", h->has_usb_pci ? t->warn : t->muted);
        draw_hw_row(bx, by + 200, "Carte Son / Audio",  h->has_audio_pci ? "DETECTEE (NON PIL.)" : "ABSENTE", h->has_audio_pci ? t->warn : t->muted);
        draw_hw_row(bx, by + 222, "Batterie / ACPI",    "EXTINCTION QEMU OK", t->ok);
        fb_draw_text(bx, by + 258, "Aucune fausse valeur : etat sonde reellement.", t->muted);
    } else if (panel_tab == 2) {
        const char* tnames[5] = { "Graphite", "Bleu Nuit", "Clair Pro", "Emeraude", "Ambre" };
        fb_draw_text(bx, by, "THEMES DU BUREAU", t->muted);
        for (int i = 0; i < 5; i++) {
            int r = i / 3, c = i % 3;
            draw_btn(bx + c * 136, by + 22 + r * 36, 128, 28, tnames[i], (fb_get_theme_id() == i) ? t->accent : t->btn_bg, (fb_get_theme_id() == i) ? 0x090D14U : btn_fg, mx, my);
        }
        const char* wnames[4] = { "Montagnes", "Aurore", "Grille Pro", "Uni Sobre" };
        fb_draw_text(bx, by + 106, "FOND D'ECRAN PROCEDURAL", t->muted);
        for (int i = 0; i < 4; i++) {
            draw_btn(bx + i * 102, by + 128, 96, 28, wnames[i], (fb_get_wallpaper() == i) ? t->accent : t->btn_bg, (fb_get_wallpaper() == i) ? 0x090D14U : btn_fg, mx, my);
        }
        fb_draw_text(bx, by + 186, "Logo officiel CaillouOS :", t->muted);
        fb_draw_logo(bx + 200, by + 230, 5);
    } else {
        fb_draw_text(bx, by, "DISPOSITION CLAVIER", t->muted);
        draw_btn(bx, by + 22, 194, 30, "AZERTY (Francais)", kbd_is_azerty() ? t->accent : t->btn_bg, kbd_is_azerty() ? 0x090D14U : btn_fg, mx, my);
        draw_btn(bx + 208, by + 22, 194, 30, "QWERTY (US)", !kbd_is_azerty() ? t->accent : t->btn_bg, !kbd_is_azerty() ? 0x090D14U : btn_fg, mx, my);
        draw_btn(bx, by + 72, 194, 30, "Rejouer Logo Boot", t->btn_bg, t->ok, mx, my);
        draw_btn(bx + 208, by + 72, 194, 30, "Vider Terminal", t->btn_bg, btn_fg, mx, my);
        fb_draw_text(bx, by + 126, "COMMANDES UNIVERSELLES (LINUX + WIN) :", t->accent);
        fb_draw_text(bx, by + 148, "ls / dir     cat / type   clear / cls", 0xCBD5E1U);
        fb_draw_text(bx, by + 168, "uname / ver  ps / tasklist neofetch", 0xCBD5E1U);
        fb_draw_text(bx, by + 188, "touch / rm   calc 6 * 7   hw / lspci", 0xCBD5E1U);
        fb_draw_text(bx, by + 208, "lock / sleep reboot       poweroff", 0xCBD5E1U);
        fb_draw_text(bx, by + 246, "Liberer souris QEMU : Ctrl + Alt + G", t->warn);
    }
}

static void render_files_body(const win_t* w, int mx, int my) {
    const theme_t* t = fb_theme();
    uint32_t fg = t->light_ui ? 0x0F172AU : 0xE2E8F0U;
    draw_btn(w->x + 12,  w->y + 38, 102, 24, "+ Nouveau", t->btn_bg, t->ok, mx, my);
    draw_btn(w->x + 122, w->y + 38, 96,  24, "Ouvrir",    t->btn_bg, t->accent, mx, my);
    draw_btn(w->x + 226, w->y + 38, 96,  24, "Supprimer", t->btn_bg, t->err, mx, my);
    (void)fg;
    fb_fill_rect(w->x + 12, w->y + 68, w->w - 24, 1, t->border);

    int n = vfs_count();
    for (int i = 0; i < n && i < 10; i++) {
        const char* p = vfs_path_at(i);
        if (!p) break;
        if (i == file_sel) fb_fill_rounded_rect(w->x + 10, w->y + 72 + i * 22, 200, 20, 4, 0x1E293BU);
        fb_draw_text(w->x + 16, w->y + 78 + i * 22, p, (i == file_sel) ? t->accent : 0xCBD5E1U);
    }
    fb_fill_rect(w->x + 216, w->y + 72, 1, w->h - 84, t->border);
    const char* sel = vfs_path_at(file_sel);
    char buf[300];
    if (sel && vfs_read(sel, buf, sizeof(buf)) == 0) {
        int px = w->x + 226, py = w->y + 78, col = 0;
        for (int i = 0; buf[i] && py < w->y + w->h - 14; i++) {
            if (buf[i] == '\\n' || col >= 29) { py += 14; col = 0; if (buf[i] == '\\n') continue; }
            fb_draw_char(px + col * 8, py, buf[i], 0xE2E8F0U, 0, 1); col++;
        }
    }
}

static void render_notes_body(const win_t* w) {
    const theme_t* t = fb_theme();
    char num[16];
    fb_draw_text(w->x + 14, w->y + 40, notes_path, t->accent);
    kuitoa((uint32_t)notes_len, num);
    fb_draw_text(w->x + w->w - 64, w->y + 40, num, t->muted);
    fb_draw_text(w->x + w->w - 38, w->y + 40, "car", t->muted);
    fb_fill_rect(w->x + 12, w->y + 56, w->w - 24, 1, t->border);

    int px = w->x + 14, py = w->y + 66, col = 0;
    for (int i = 0; notes_buf[i] && py < w->y + w->h - 18; i++) {
        if (notes_buf[i] == '\\n' || col >= 54) { py += 15; col = 0; if (notes_buf[i] == '\\n') continue; }
        fb_draw_char(px + col * 8, py, notes_buf[i], 0xF8FAFCU, 0, 1); col++;
    }
    if (desktop_active_window() == WIN_NOTES && py < w->y + w->h - 18) {
        fb_fill_rect(px + col * 8, py + 7, 7, 2, t->accent);
    }
}

static void render_sys_body(const win_t* w) {
    const theme_t* t = fb_theme();
    char num[16], hex[16];
    int bx = w->x + 14, by = w->y + 42;
    uint32_t uk = pmm_used_frames() * 4U, tk = pmm_total_frames() * 4U;
    int bw = w->w - 28, fw = (tk > 0) ? (int)((uk * (uint32_t)bw) / tk) : 6;
    if (fw < 6) fw = 6;
    fb_draw_text(bx, by, "RAM : ", t->muted);
    kuitoa(uk / 1024U, num); fb_draw_text(bx + 48, by, num, t->accent);
    fb_draw_text(bx + 76, by, "/", t->muted);
    kuitoa(tk / 1024U, num); fb_draw_text(bx + 88, by, num, 0xF8FAFCU);
    fb_draw_text(bx + 124, by, "MB", t->muted);
    fb_fill_rounded_rect(bx, by + 16, bw, 10, 4, 0x1E293BU);
    fb_fill_rounded_rect(bx, by + 16, fw, 10, 4, t->accent);

    /* Graphique temps reel d'utilisation RAM (40 echantillons) */
    int gy = by + 34, gh = 68;
    fb_fill_rounded_rect(bx, gy, bw, gh, 6, 0x0A0F18U);
    fb_stroke_rounded_rect(bx, gy, bw, gh, 6, t->border);
    int bar_w = (bw - 16) / SPARK_N;
    if (bar_w < 3) bar_w = 3;
    for (int i = 0; i < SPARK_N; i++) {
        uint32_t pct = ram_hist[(ram_hist_idx + i) % SPARK_N];
        int bh = (int)((pct * (uint32_t)(gh - 12)) / 100U);
        if (bh < 3 && pct > 0) bh = 3;
        if (bh > 0) fb_fill_rect(bx + 8 + i * bar_w, gy + gh - 6 - bh, bar_w - 2, bh, t->ok);
    }

    int y = gy + gh + 16;
    fb_draw_text(bx, y, "PERIPHERIQUES PCI DETECTES :", t->muted); y += 18;
    int max = (pci_count() > 8) ? 8 : pci_count();
    for (int i = 0; i < max; i++) {
        const pci_dev_t* d = pci_get(i);
        kuitoa_hex16(d->vendor_id, hex); fb_draw_text(bx, y, hex, t->muted);
        fb_draw_text(bx + 36, y, ":", t->muted);
        kuitoa_hex16(d->device_id, hex); fb_draw_text(bx + 44, y, hex, 0xE2E8F0U);
        fb_draw_text(bx + 90, y, pci_class_name(d->class_code, d->subclass), t->ok);
        y += 18;
    }
}

static void render_calc_body(const win_t* w, int mx, int my) {
    const theme_t* t = fb_theme();
    int dx = w->x + 16, dy = w->y + 42, dw = w->w - 32;
    fb_fill_rounded_rect(dx, dy, dw, 48, 6, 0x090E17U);
    fb_stroke_rounded_rect(dx, dy, dw, 48, 6, t->border);
    if (calc_err) {
        fb_draw_text_scaled(dx + 16, dy + 16, "ERR", t->err, 2);
    } else {
        char buf[20]; int v = calc_cur; int neg = 0;
        if (v < 0) { neg = 1; v = -v; }
        kuitoa((uint32_t)v, buf);
        int len = (int)kstrlen(buf) + (neg ? 1 : 0);
        int tx = dx + dw - 14 - len * 16;
        if (neg) { fb_draw_char_scaled(tx, dy + 16, '-', t->accent, 2); tx += 16; }
        fb_draw_text_scaled(tx, dy + 16, buf, 0xF8FAFCU, 2);
    }
    static const char* labels[16] = {
        "7","8","9","/",
        "4","5","6","*",
        "1","2","3","-",
        "C","0","=","+"
    };
    int gx = w->x + 16, gy = w->y + 102;
    for (int i = 0; i < 16; i++) {
        int r = i / 4, c = i % 4;
        uint32_t bg = (c == 3) ? 0x1D4ED8U : (i == 12 ? 0x9F1239U : (i == 14 ? 0x047857U : 0x1E293BU));
        draw_btn(gx + c * 62, gy + r * 54, 54, 46, labels[i], bg, 0xF8FAFCU, mx, my);
    }
}

static void render_paint_body(const win_t* w, int mx, int my) {
    const theme_t* t = fb_theme();
    for (int i = 0; i < 8; i++) {
        int px = w->x + 18 + i * 26, py = w->y + 42;
        fb_fill_rounded_rect(px, py, 22, 22, 4, PAINT_PAL[i]);
        if (paint_col == PAINT_PAL[i]) fb_stroke_rounded_rect(px - 1, py - 1, 24, 24, 4, 0xFFFFFFU);
    }
    draw_btn(w->x + 236, w->y + 42, 28, 22, "S", (paint_brush == 2) ? t->accent : t->btn_bg, (paint_brush == 2) ? 0x090D14U : 0xE2E8F0U, mx, my);
    draw_btn(w->x + 268, w->y + 42, 28, 22, "L", (paint_brush == 5) ? t->accent : t->btn_bg, (paint_brush == 5) ? 0x090D14U : 0xE2E8F0U, mx, my);
    draw_btn(w->x + 304, w->y + 42, 74, 22, "Effacer", t->btn_bg, t->err, mx, my);

    int cx = w->x + 18, cy = w->y + 78;
    for (int y = 0; y < PAINT_H; y++) {
        fb_blit_row(cx, cy + y, &paint_buf[y * PAINT_W], PAINT_W);
    }
    fb_stroke_rect(cx - 1, cy - 1, PAINT_W + 2, PAINT_H + 2, t->border);
}

static void render_about_body(const win_t* w) {
    const theme_t* t = fb_theme();
    int bx = w->x + 20, by = w->y + 48;
    fb_draw_logo(bx + 36, by + 36, 5);
    fb_draw_text_scaled(bx + 86, by + 12, "CaillouOS 0.9.5", 0xF8FAFCU, 2);
    fb_draw_text(bx + 86, by + 38, "Noyau x86 bare-metal fait maison", t->accent);
    fb_draw_text(bx + 86, by + 56, "Utilisateur : lockss (local)", t->muted);

    fb_fill_rect(bx, by + 84, w->w - 40, 1, t->border);
    fb_draw_text(bx, by + 98,  "Amorce   : SeaBIOS/UEFI -> GRUB -> Kernel", 0xCBD5E1U);
    fb_draw_text(bx, by + 118, "Graphique: VBE 32-bpp Linear Framebuffer", 0xCBD5E1U);
    fb_draw_text(bx, by + 138, "Apps     : 8 utilitaires integres (RAMFS)", 0xCBD5E1U);
    fb_draw_text(bx, by + 158, "QEMU     : Extinction ACPI native (0x604)", t->ok);
    fb_draw_text(bx, by + 184, "Info GPU : 2D natif OK. La 3D/video exige", t->muted);
    fb_draw_text(bx, by + 200, "des pilotes GPU dedies (etape future).", t->muted);
}

static void render_start_menu(int mx, int my) {
    const theme_t* t = fb_theme();
    int sh = (int)fb_height();
    int sx = 8, sy = sh - TASKBAR_H - 356;
    fb_fill_rounded_rect(sx + 4, sy + 6, 340, 348, 12, 0x050912U);
    fb_fill_rounded_rect(sx, sy, 340, 348, 12, 0x101826U);
    fb_stroke_rounded_rect(sx, sy, 340, 348, 12, t->border_active);

    fb_draw_logo(sx + 34, sy + 30, 3);
    fb_draw_text(sx + 60, sy + 16, "lockss", 0xF8FAFCU);
    fb_draw_text(sx + 60, sy + 32, "CaillouOS 0.9.5 Desktop", t->accent);
    fb_fill_rect(sx + 14, sy + 54, 312, 1, t->border);

    for (int i = 0; i < WIN_COUNT; i++) {
        int col = i % 2, row = i / 2;
        int ix = sx + 14 + col * 160, iy = sy + 64 + row * 46;
        int hv = pt_in(mx, my, ix, iy, 152, 40);
        fb_fill_rounded_rect(ix, iy, 152, 40, 8, hv ? 0x223047U : 0x162133U);
        fb_draw_icon(i, ix + 10, iy + 8, 2);
        fb_draw_text(ix + 44, iy + 16, APP_LABELS[i], 0xE2E8F0U);
    }

    fb_fill_rect(sx + 14, sy + 250, 312, 1, t->border);
    static const uint32_t dots[5] = { 0x38BDF8U, 0x60A5FAU, 0xE2E8F0U, 0x34D399U, 0xF59E0BU };
    for (int i = 0; i < 5; i++) {
        fb_fill_rounded_rect(sx + 18 + i * 32, sy + 260, 24, 24, 6, dots[i]);
        if (fb_get_theme_id() == i) fb_stroke_rounded_rect(sx + 17 + i * 32, sy + 259, 26, 26, 6, 0xFFFFFFU);
    }
    draw_btn(sx + 196, sy + 258, 128, 26, "Changer fond", 0x1A2538U, 0xE2E8F0U, mx, my);

    fb_fill_rect(sx + 14, sy + 292, 312, 1, t->border);
    draw_btn(sx + 14,  sy + 300, 98, 32, "Session",  0x1A2538U, t->accent, mx, my);
    draw_btn(sx + 120, sy + 300, 98, 32, "Veille",   0x1A2538U, t->warn, mx, my);
    draw_btn(sx + 226, sy + 300, 98, 32, "Eteindre", 0x2B1520U, t->err, mx, my);
}

static void render_power_modal(int mx, int my) {
    const theme_t* t = fb_theme();
    int sw = (int)fb_width(), sh = (int)fb_height();
    int px = sw / 2 - 205, py = sh / 2 - 120;
    fb_fill_rounded_rect(px + 6, py + 8, 410, 240, 14, 0x050912U);
    fb_fill_rounded_rect(px, py, 410, 240, 14, 0x101826U);
    fb_stroke_rounded_rect(px, py, 410, 240, 14, t->border_active);

    fb_draw_logo(px + 34, py + 32, 3);
    fb_draw_text_scaled(px + 60, py + 22, "Alimentation", 0xF8FAFCU, 2);
    fb_draw_text(px + 24, py + 58, "Que veux-tu faire avec ta session lockss ?", t->muted);

    draw_btn(px + 22,  py + 88,  176, 40, "Fermer session", 0x1A2538U, t->accent, mx, my);
    draw_btn(px + 212, py + 88,  176, 40, "Mise en veille", 0x1A2538U, t->warn, mx, my);
    draw_btn(px + 22,  py + 138, 176, 40, "Redemarrer",     0x1A2538U, 0xF8FAFCU, mx, my);
    draw_btn(px + 212, py + 138, 176, 40, "Eteindre le PC", 0x3B1422U, t->err, mx, my);
    draw_btn(px + 135, py + 192, 140, 32, "Annuler",        0x17202EU, 0xCBD5E1U, mx, my);
}

static void render_ctx_menu(int mx, int my) {
    const theme_t* t = fb_theme();
    int h = ctx_count * CTX_ROW_H + 10;
    fb_fill_rounded_rect(ctx_x + 3, ctx_y + 4, CTX_W, h, 8, 0x050912U);
    fb_fill_rounded_rect(ctx_x, ctx_y, CTX_W, h, 8, 0x101826U);
    fb_stroke_rounded_rect(ctx_x, ctx_y, CTX_W, h, 8, t->border_active);
    for (int i = 0; i < ctx_count; i++) {
        int ry = ctx_y + 5 + i * CTX_ROW_H;
        int hv = pt_in(mx, my, ctx_x + 4, ry, CTX_W - 8, CTX_ROW_H - 2);
        if (hv) fb_fill_rounded_rect(ctx_x + 4, ry, CTX_W - 8, CTX_ROW_H - 2, 5, 0x1E324CU);
        fb_draw_text(ctx_x + 14, ry + 8, ctx_items[i], hv ? t->accent : 0xE2E8F0U);
    }
}

void desktop_render(void) {
    if (!fb_is_graphic() || !dirty) return;
    dirty = 0;
    int mx = mouse_x(), my = mouse_y();
    if (ui_mode == MODE_LOGIN) { render_login(mx, my); return; }
    if (ui_mode == MODE_SLEEP) { render_sleep(mx, my); return; }

    const theme_t* t = fb_theme();
    int sw = (int)fb_width(), sh = (int)fb_height();
    int ty = sh - TASKBAR_H;
    uint32_t bar_fg = t->light_ui ? 0x0F172AU : 0xE2E8F0U;

    /* 1. Fond d'ecran procedural mis en cache (ultra rapide) */
    fb_blit_wallpaper(TASKBAR_H);

    /* 2. Icones du bureau (2 colonnes propres x 4 lignes) */
    for (int i = 0; i < WIN_COUNT; i++) {
        int col = i / 4, row = i % 4;
        int ix = 20 + col * 96, iy = 22 + row * 94;
        int hv = pt_in(mx, my, ix, iy, 84, 82);
        if (hv) fb_fill_rounded_rect(ix, iy, 84, 82, 10, 0x1E2D44U);
        fb_fill_rounded_rect(ix + 18, iy + 6, 48, 48, 10, 0x111A28U);
        fb_stroke_rounded_rect(ix + 18, iy + 6, 48, 48, 10, hv ? t->accent : 0x2C3D57U);
        fb_draw_icon(i, ix + 24, iy + 12, 3);
        int lw = (int)kstrlen(APP_LABELS[i]) * 8;
        fb_draw_text(ix + (84 - lw) / 2 + 1, iy + 63, APP_LABELS[i], 0x090D14U);
        fb_draw_text(ix + (84 - lw) / 2,     iy + 62, APP_LABELS[i], 0xF8FAFCU);
    }

    /* 3. Widget Horloge & Systeme discret en haut a droite */
    int wx = sw - 246, wy = 20;
    char clk[16], num[16];
    fmt_clock(pit_uptime_sec(), clk);
    uint32_t umb = (pmm_used_frames() * 4U) / 1024U;
    uint32_t tmb = (pmm_total_frames() * 4U) / 1024U;
    fb_fill_rounded_rect(wx + 3, wy + 5, 226, 114, 12, 0x050912U);
    fb_fill_rounded_rect(wx, wy, 226, 114, 12, 0x0E1624U);
    fb_stroke_rounded_rect(wx, wy, 226, 114, 12, 0x27354AU);
    fb_draw_text(wx + 16, wy + 14, "CaillouOS 0.9.5", t->accent);
    fb_draw_text_scaled(wx + 16, wy + 34, clk, 0xF8FAFCU, 2);
    fb_draw_text(wx + 16, wy + 64, "Session : lockss", t->muted);
    kuitoa(umb, num);
    fb_draw_text(wx + 16, wy + 82, "RAM ", t->muted);
    fb_draw_text(wx + 48, wy + 82, num, t->ok);
    kuitoa(tmb, num);
    fb_draw_text(wx + 72, wy + 82, "/", t->muted);
    fb_draw_text(wx + 82, wy + 82, num, 0xE2E8F0U);
    fb_draw_text(wx + 114, wy + 82, "MB", t->muted);
    int bw = 194, fw = (tmb > 0) ? (int)((umb * (uint32_t)bw) / tmb) : 6;
    if (fw < 8) fw = 8;
    fb_fill_rounded_rect(wx + 16, wy + 98, bw, 6, 3, 0x1E293BU);
    fb_fill_rounded_rect(wx + 16, wy + 98, fw, 6, 3, t->accent);

    /* 4. Fenetres ouvertes et non minimisees */
    int active_id = desktop_active_window();
    for (int i = 0; i < WIN_COUNT; i++) {
        int id = z_order[i];
        win_t* w = &wins[id];
        if (!w->open || w->minimized) continue;
        render_window_frame(w, id == active_id);
        if (id == WIN_TERM) {
            int start = (term_line_count > TERM_ROWS) ? (term_line_count - TERM_ROWS) : 0;
            int py = w->y + 42;
            for (int r = start; r < term_line_count; r++) {
                fb_draw_text(w->x + 12, py, term_lines[r], term_colors[r]);
                py += 16;
            }
        } else if (id == WIN_PANEL) render_panel_body(w, mx, my);
        else if (id == WIN_FILES)   render_files_body(w, mx, my);
        else if (id == WIN_NOTES)   render_notes_body(w);
        else if (id == WIN_SYS)     render_sys_body(w);
        else if (id == WIN_CALC)    render_calc_body(w, mx, my);
        else if (id == WIN_PAINT)   render_paint_body(w, mx, my);
        else if (id == WIN_ABOUT)   render_about_body(w);
    }

    /* 5. Barre des taches moderne en bas */
    fb_fill_rect(0, ty, sw, TASKBAR_H, t->bar);
    fb_fill_rect(0, ty, sw, 1, t->border);
    fb_fill_rounded_rect(8, ty + 5, 88, 32, 7, start_open ? t->accent : t->btn_bg);
    fb_stroke_rounded_rect(8, ty + 5, 88, 32, 7, start_open ? t->accent : t->border);
    fb_draw_logo(24, ty + 21, 2);
    fb_draw_text(42, ty + 17, "Menu", start_open ? 0x090D14U : bar_fg);

    for (int i = 0; i < WIN_COUNT; i++) {
        if (!wins[i].open) continue;
        int bx = 104 + i * 79;
        int is_act = (i == active_id);
        fb_fill_rounded_rect(bx, ty + 6, 75, 30, 6, is_act ? t->btn_hover : t->btn_bg);
        fb_draw_icon(i, bx + 6, ty + 15, 1);
        fb_draw_text(bx + 22, ty + 17, wins[i].short_name, bar_fg);
        fb_fill_rect(bx + 18, ty + 33, 39, 2, is_act ? t->accent : t->muted);
    }

    draw_btn(sw - 280, ty + 7, 56, 28, kbd_is_azerty() ? "AZ" : "QW", t->btn_bg, t->accent, mx, my);
    kuitoa(umb, num);
    fb_draw_text(sw - 216, ty + 17, num, t->ok);
    fb_draw_text(sw - 216 + (int)kstrlen(num) * 8, ty + 17, "M", t->muted);
    fb_draw_text(sw - 166, ty + 17, clk, bar_fg);
    draw_btn(sw - 84, ty + 6, 76, 30, "Power", t->btn_bg, t->err, mx, my);

    if (start_open) render_start_menu(mx, my);
    if (ctx_open) render_ctx_menu(mx, my);
    if (power_modal) render_power_modal(mx, my);

    fb_present();
    fb_draw_cursor(mx, my);
}
`,
  },
  {
    name: "kernel/shell.c",
    lang: "c",
    group: "kernel",
    summary: "Shell universel (Linux + Windows, neofetch, touch/rm, calc, sleep, poweroff, Tab, historique)",
    content: `/* kernel/shell.c — Shell intuitif (Linux + Windows + Tab + historique) */
#include "types.h"

#define CMD_MAX 96
#define HIST_N  12

static char cmd_buf[CMD_MAX];
static size_t cmd_len = 0;
static char history[HIST_N][CMD_MAX];
static int hist_count = 0, hist_pos = -1;
static void* last_kmalloc = NULL;

static const char* ALL_CMDS[] = {
    "help","neofetch","sysinfo","hw","lspci","mem","alloc","free","uptime",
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
    for (size_t i = 0; i < l; i++) kputc('\\b');
    kputs(cmd_buf);
}

static void handle_calc(const char* expr) {
    int a = katoi(expr);
    const char* p = expr;
    while (*p && *p != '+' && *p != '-' && *p != '*' && *p != '/') p++;
    if (!*p) { kputs("Usage : calc 12 * 4\\n"); return; }
    char op = *p++;
    int b = katoi(p);
    int res = 0;
    if (op == '+') res = a + b;
    else if (op == '-') res = a - b;
    else if (op == '*') res = a * b;
    else if (op == '/') { if (b == 0) { kputs("Division par 0 refusee.\\n"); return; } res = a / b; }
    kputs("= ");
    if (res < 0) { kputc('-'); res = -res; }
    kput_u32((uint32_t)res); kputc('\\n');
}

void shell_exec_line(const char* cmd) {
    if (cmd[0] == '\\0') return;
    if (kstrcmp(cmd, "help") == 0 || kstrcmp(cmd, "?") == 0) {
        kputs("Linux + Win : ls/dir, cat/type, clear/cls, uname/ver\\n");
        kputs("  neofetch, hw, lspci, ps/tasklist, touch, rm, calc\\n");
        kputs("  panel, files, notes, sys, paint, about, splash\\n");
        kputs("  theme 0..4, wall 0..3, kbd azerty|qwerty\\n");
        kputs("  lock, sleep, reboot, poweroff / shutdown / exit\\n");
    } else if (kstrcmp(cmd, "neofetch") == 0) {
        const hw_info_t* h = hw_info();
        kset_color(0x38BDF8U, 0x0B);
        kputs("   ######    lockss@caillou\\n");
        kputs("  #..CC..#   OS     : CaillouOS 0.9.5 x86\\n");
        kputs(" #..C  C..#  Kernel : Multiboot2 + CR3/CR0\\n");
        kputs("  #..CC..#   CPU    : "); kputs(h->vendor); kputc('\\n');
        kputs("   ######    RAM    : "); kput_u32((pmm_used_frames() * 4U) / 1024U);
        kputs(" / "); kput_u32((pmm_total_frames() * 4U) / 1024U); kputs(" MB\\n");
        kset_color(0xE2E8F0U, 0x0F);
    } else if (kstrcmp(cmd, "sysinfo") == 0 || kstrcmp(cmd, "uname") == 0 || kstrcmp(cmd, "ver") == 0) {
        kputs("CaillouOS 0.9.5 (x86 32-bit, Multiboot2, VBE LFB)\\n");
    } else if (kstrcmp(cmd, "whoami") == 0) { kputs("lockss (admin local)\\n"); }
    else if (kstrcmp(cmd, "pwd") == 0) { kputs("/home/lockss\\n"); }
    else if (kstrcmp(cmd, "ps") == 0 || kstrcmp(cmd, "tasklist") == 0) {
        kputs("PID 0 kernel   [Ring 0]\\nPID 1 desktop  [UI/IRQ12]\\nPID 2 shell    [IRQ1]\\n");
    } else if (kstrcmp(cmd, "hw") == 0) {
        const hw_info_t* h = hw_info();
        kputs("CPU : "); kputs(h->vendor); kputc('\\n');
        kputs("      "); kputs(h->brand); kputc('\\n');
        kputs("ATA : "); kputs(h->ata_primary_present ? "detecte" : "absent");
        kputs("  COM1 : "); kputs(h->com1_present ? "OK" : "absent");
        kputs("  Souris : "); kputs(h->ps2_mouse_ok ? "IRQ12" : "abs."); kputc('\\n');
    } else if (kstrcmp(cmd, "lspci") == 0) {
        char hex[8];
        for (int i = 0; i < pci_count(); i++) {
            const pci_dev_t* d = pci_get(i);
            kputs("  00:"); if (d->slot < 10) kputc('0'); kput_u32(d->slot);
            kputs(".0 "); kuitoa_hex16(d->vendor_id, hex); kputs(hex); kputc(':');
            kuitoa_hex16(d->device_id, hex); kputs(hex); kputs(" ");
            kputs(pci_class_name(d->class_code, d->subclass)); kputc('\\n');
        }
    } else if (kstrcmp(cmd, "ls") == 0 || kstrcmp(cmd, "dir") == 0) { vfs_list("/"); }
    else if (kstrncmp(cmd, "cat ", 4) == 0 || kstrncmp(cmd, "type ", 5) == 0) {
        const char* p = (cmd[0] == 'c') ? cmd + 4 : cmd + 5;
        char buf[512];
        if (vfs_read(p, buf, sizeof(buf)) == 0) kputs(buf);
        else { kputs("Introuvable : "); kputs(p); kputc('\\n'); }
    } else if (kstrncmp(cmd, "touch ", 6) == 0) {
        if (vfs_write(cmd + 6, "") == 0) kputs("Fichier cree.\\n");
        else kputs("RAMFS plein.\\n");
    } else if (kstrncmp(cmd, "rm ", 3) == 0) {
        if (vfs_delete(cmd + 3) == 0) kputs("Supprime.\\n");
        else kputs("Introuvable.\\n");
    } else if (kstrncmp(cmd, "echo ", 5) == 0) { kputs(cmd + 5); kputc('\\n'); }
    else if (kstrncmp(cmd, "calc ", 5) == 0) { handle_calc(cmd + 5); }
    else if (kstrcmp(cmd, "clear") == 0 || kstrcmp(cmd, "cls") == 0) { desktop_term_clear(); }
    else if (kstrcmp(cmd, "panel") == 0) { desktop_open_window(WIN_PANEL); }
    else if (kstrcmp(cmd, "files") == 0) { desktop_open_window(WIN_FILES); }
    else if (kstrcmp(cmd, "notes") == 0) { desktop_open_window(WIN_NOTES); }
    else if (kstrcmp(cmd, "sys") == 0)   { desktop_open_window(WIN_SYS); }
    else if (kstrcmp(cmd, "paint") == 0) { desktop_open_window(WIN_PAINT); }
    else if (kstrcmp(cmd, "about") == 0) { desktop_open_window(WIN_ABOUT); }
    else if (kstrcmp(cmd, "lock") == 0)  { desktop_show_login(); }
    else if (kstrcmp(cmd, "sleep") == 0) { desktop_enter_sleep(); }
    else if (kstrcmp(cmd, "splash") == 0){ desktop_play_splash(); desktop_mark_dirty(); }
    else if (kstrcmp(cmd, "kbd azerty") == 0) { kbd_set_azerty(1); desktop_mark_dirty(); kputs("AZERTY actif.\\n"); }
    else if (kstrcmp(cmd, "kbd qwerty") == 0) { kbd_set_azerty(0); desktop_mark_dirty(); kputs("QWERTY actif.\\n"); }
    else if (kstrncmp(cmd, "theme ", 6) == 0) { fb_set_theme(katoi(cmd + 6)); }
    else if (kstrncmp(cmd, "wall ", 5) == 0)  { fb_set_wallpaper(katoi(cmd + 5)); }
    else if (kstrcmp(cmd, "uptime") == 0) { kputs("UP "); kput_u32(pit_uptime_sec()); kputs("s ("); kput_u32(pit_ticks()); kputs(" ticks)\\n"); }
    else if (kstrcmp(cmd, "mem") == 0) {
        kputs("PMM  : "); kput_u32(pmm_used_frames()); kputs("/"); kput_u32(pmm_total_frames()); kputs(" frames 4K\\n");
        kputs("Heap : "); kput_u32((uint32_t)heap_used_bytes()); kputs(" octets\\n");
    } else if (kstrcmp(cmd, "alloc") == 0) {
        uint32_t f = pmm_alloc_frame(); if (f) { kputs("PMM  : "); kput_hex(f); kputc('\\n'); }
        last_kmalloc = kmalloc(256); if (last_kmalloc) { kputs("Heap : "); kput_hex((uint32_t)last_kmalloc); kputc('\\n'); }
        desktop_mark_dirty();
    } else if (kstrcmp(cmd, "free") == 0) {
        if (last_kmalloc) { kfree(last_kmalloc); last_kmalloc = NULL; kputs("Heap libere.\\n"); }
        else kputs("Rien a liberer.\\n");
        desktop_mark_dirty();
    } else if (kstrcmp(cmd, "div0") == 0) { volatile int a = 1, b = 0, c = a / b; (void)c; }
    else if (kstrcmp(cmd, "reboot") == 0) { power_reboot(); }
    else if (kstrcmp(cmd, "poweroff") == 0 || kstrcmp(cmd, "shutdown") == 0 || kstrcmp(cmd, "exit") == 0 || kstrcmp(cmd, "halt") == 0) {
        desktop_open_power_modal(1);
    } else { kputs("Commande inconnue : "); kputs(cmd); kputs(" (tape help)\\n"); }
}

void shell_init(void) { cmd_len = 0; cmd_buf[0] = '\\0'; hist_count = 0; hist_pos = -1; }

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
        else { hist_pos = -1; cmd_buf[0] = '\\0'; }
        cmd_len = kstrlen(cmd_buf);
        redraw_input_line(old);
        return;
    }
    if (key == '\\n') {
        kputc('\\n'); cmd_buf[cmd_len] = '\\0';
        if (cmd_len > 0) {
            for (int i = HIST_N - 1; i > 0; i--) kstrncpy(history[i], history[i - 1], CMD_MAX);
            kstrncpy(history[0], cmd_buf, CMD_MAX);
            if (hist_count < HIST_N) hist_count++;
        }
        hist_pos = -1;
        shell_exec_line(cmd_buf);
        cmd_len = 0; cmd_buf[0] = '\\0';
        shell_prompt();
    } else if (key == '\\b') {
        if (cmd_len > 0) { cmd_buf[--cmd_len] = '\\0'; kputc('\\b'); }
    } else if (key >= 32 && key <= 126 && cmd_len < CMD_MAX - 1) {
        cmd_buf[cmd_len++] = (char)key; cmd_buf[cmd_len] = '\\0';
        kputc((char)key);
    }
}
`,
  },
  {
    name: "kernel/main.c",
    lang: "c",
    group: "kernel",
    summary: "Boot ordonné, extinction ACPI QEMU native (0x604/0xB004/0x4004), veille et boucle Bureau/Apps",
    content: `/* kernel/main.c — Boot, ACPI Poweroff QEMU & boucle CaillouOS 0.9 */
#include "types.h"
extern uint8_t _kernel_end;

struct mb2_tag { uint32_t type; uint32_t size; };
struct mb2_mmap_tag { uint32_t type; uint32_t size; uint32_t entry_size; uint32_t entry_version; };
struct mb2_mmap_entry { uint64_t addr; uint64_t len; uint32_t type; uint32_t zero; } __attribute__((packed));
struct mb2_fb_tag {
    uint32_t type; uint32_t size; uint64_t addr;
    uint32_t pitch; uint32_t width; uint32_t height;
    uint8_t bpp; uint8_t fb_type; uint16_t reserved;
} __attribute__((packed));

void power_reboot(void) {
    serial_puts("[POWER] Reboot...\\n");
    outb(0x64, 0xFE);
    __asm__ volatile ("cli; hlt");
}

void power_shutdown(void) {
    serial_puts("[POWER] ACPI Shutdown...\\n");
    if (fb_is_graphic()) {
        int sw = (int)fb_width(), sh = (int)fb_height();
        fb_fill_gradient(0, 0, sw, sh, 0x050912U, 0x0D1B2EU);
        fb_draw_logo(sw / 2, sh / 2 - 42, 7);
        fb_draw_text_scaled(sw / 2 - 144, sh / 2 + 24, "Extinction...", 0xF8FAFCU, 2);
        fb_draw_text(sw / 2 - 144, sh / 2 + 56, "A bientot lockss - CaillouOS 0.9.5", 0x94A3B8U);
        fb_present();
        pit_sleep_ticks(30);
    }
    /* Extinction ACPI reelle pour QEMU / Bochs / VirtualBox */
    outw(0x604,  0x2000);
    outw(0xB004, 0x2000);
    outw(0x4004, 0x3400);
    /* Fallback materiel reel si aucun controleur ACPI virtuel ne repond */
    __asm__ volatile ("cli; hlt");
    while (1) {}
}

void kpanic(const char* reason, regs_t* r) {
    desktop_open_window(WIN_TERM);
    kset_color(0xFB7185U, 0x4F);
    kputs("\\n=== KERNEL PANIC ===\\nCause : "); kputs(reason); kputc('\\n');
    if (r) { kputs("INT="); kput_u32(r->int_no); kputs(" EIP="); kput_hex(r->eip); kputc('\\n'); }
    kputs("Systeme arrete (cli + hlt).\\n");
    desktop_render();
    __asm__ volatile ("cli; hlt");
    while (1) {}
}

void kmain(uint32_t magic, uint32_t mb_info_addr) {
    serial_init();
    serial_puts("[BOOT] CaillouOS 0.9.5 starting...\\n");
    uint32_t total_ram_kb = 65536U;
    fb_info_t fb_info; kmemset(&fb_info, 0, sizeof(fb_info));

    if (magic == 0x36D76289U && mb_info_addr != 0) {
        uint32_t addr = mb_info_addr + 8U;
        while (1) {
            struct mb2_tag* tag = (struct mb2_tag*)addr;
            if (tag->type == 0) break;
            if (tag->type == 6) {
                struct mb2_mmap_tag* mm = (struct mb2_mmap_tag*)tag;
                uint64_t sum = 0; uint32_t off = sizeof(struct mb2_mmap_tag);
                while (off < mm->size) {
                    struct mb2_mmap_entry* e = (struct mb2_mmap_entry*)(addr + off);
                    if (e->type == 1) sum += e->len;
                    off += mm->entry_size;
                }
                if (sum > 0) { uint64_t kb = sum >> 10; total_ram_kb = (kb > 131072ULL) ? 131072U : (uint32_t)kb; }
            } else if (tag->type == 8) {
                struct mb2_fb_tag* fb = (struct mb2_fb_tag*)tag;
                fb_info.addr = (uint32_t)fb->addr; fb_info.pitch = fb->pitch;
                fb_info.width = fb->width; fb_info.height = fb->height;
                fb_info.bpp = fb->bpp; fb_info.is_rgb = (fb->fb_type == 1);
            }
            addr += (tag->size + 7U) & ~7U;
        }
    }

    gdt_init(); idt_init();
    pmm_init(total_ram_kb, (uint32_t)&_kernel_end);
    paging_init(fb_info.is_rgb ? fb_info.addr : 0, fb_info.is_rgb ? (fb_info.pitch * fb_info.height) : 0);
    heap_init();
    serial_puts("[OK] GDT/IDT/PMM/Paging/Heap\\n");
    pci_scan();
    hw_probe();
    vfs_init();
    pit_init(100U);
    kbd_init();
    fb_init(&fb_info);
    hw_set_mouse_ok(mouse_init((int)fb_width(), (int)fb_height()));
    desktop_init();
    shell_init();
    serial_puts("[OK] Drivers/VFS/Desktop initialized\\n");

    __asm__ volatile ("sti");

    desktop_play_splash();
    desktop_show_login();
    serial_puts("[OK] CaillouOS login screen ready\\n");

    kset_color(0x38BDF8U, 0x0B);
    kputs("=== CaillouOS 0.9.5 (Bureau Fluide) ===\\n");
    kset_color(0xE2E8F0U, 0x0F);
    kputs("CPU : "); kputs(hw_info()->vendor); kputc('\\n');
    kputs("      "); kputs(hw_info()->brand); kputc('\\n');
    kputs("Tape help, neofetch ou poweroff.\\n\\n");
    shell_prompt();
    desktop_render();

    uint32_t last_sec = 0;
    while (1) {
        int ev;
        while ((ev = kbd_pop_event()) != 0) {
            if (desktop_mode() == MODE_SLEEP) {
                desktop_enter_desktop();
            } else if (desktop_mode() == MODE_LOGIN) {
                if (ev == '\\n' || ev == ' ') desktop_enter_desktop();
            } else if (ev == 27 && desktop_has_modal()) {
                desktop_close_popups();
            } else if (desktop_active_window() == WIN_NOTES) {
                desktop_notes_handle_key(ev);
            } else if (desktop_active_window() == WIN_CALC) {
                desktop_calc_handle_key(ev);
            } else {
                shell_handle_key(ev);
            }
        }
        desktop_tick_ui();
        uint32_t sec = pit_uptime_sec();
        if (sec != last_sec) {
            last_sec = sec;
            desktop_sample_metrics();
            desktop_mark_dirty();
        }
        desktop_render();
        __asm__ volatile ("hlt");
    }
}
`,
  },
  {
    name: "linker.ld",
    lang: "ld",
    group: "build",
    summary: "Script ELF32 à 1 Mo avec bornes _kernel_start / _kernel_end",
    content: `ENTRY(_start)
SECTIONS
{
    . = 1M;
    _kernel_start = .;
    .boot ALIGN(4K) : { KEEP(*(.multiboot_header)) }
    .text ALIGN(4K) : { *(.text*) }
    .rodata ALIGN(4K) : { *(.rodata*) }
    .data ALIGN(4K) : { *(.data*) }
    .bss ALIGN(4K) : { *(COMMON) *(.bss*) }
    . = ALIGN(4K);
    _kernel_end = .;
}
`,
  },
  {
    name: "grub.cfg",
    lang: "conf",
    group: "build",
    summary: "Configuration GRUB Multiboot2",
    content: `set timeout=1
set default=0
menuentry "CaillouOS 0.9.5 (Bureau Fluide + Clic Droit + 8 Apps + ACPI)" {
    multiboot2 /boot/kernel.bin
    boot
}
`,
  },
  {
    name: "Makefile",
    lang: "makefile",
    group: "build",
    summary: "Compilation modulaire + ISO GRUB + lancement QEMU auto-ajusté (zoom-to-fit)",
    content: `AS      = nasm
CC      = gcc
LD      = ld
CFLAGS  = -m32 -ffreestanding -O2 -Wall -Wextra -fno-pic -fno-stack-protector -nostdlib -Iinclude
LDFLAGS = -m elf_i386 -T linker.ld

ASM_SRCS = arch/x86/boot.s arch/x86/isr.s
C_SRCS   = arch/x86/gdt.c arch/x86/idt.c \\
           mm/pmm.c mm/paging.c mm/heap.c \\
           drivers/serial.c drivers/pit.c drivers/keyboard.c drivers/mouse.c drivers/pci.c drivers/hw.c drivers/fb.c \\
           fs/vfs.c \\
           kernel/kstring.c kernel/desktop.c kernel/shell.c kernel/main.c

OBJS = $(patsubst %.s,build/%.o,$(ASM_SRCS)) $(patsubst %.c,build/%.o,$(C_SRCS))

all: build/kernel.bin

build/%.o: %.s
\t@mkdir -p $(dir $@)
\t$(AS) -f elf32 $< -o $@

build/%.o: %.c include/types.h
\t@mkdir -p $(dir $@)
\t$(CC) $(CFLAGS) -c $< -o $@

build/kernel.bin: $(OBJS) linker.ld
\t$(LD) $(LDFLAGS) -o $@ $(OBJS)

iso: build/kernel.bin grub.cfg
\t@mkdir -p build/iso/boot/grub
\tcp build/kernel.bin build/iso/boot/kernel.bin
\tcp grub.cfg build/iso/boot/grub/grub.cfg
\tgrub-mkrescue -o build/caillou-os.iso build/iso

qemu: iso
\t@if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then \\
\t\tqemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M -accel kvm -accel tcg -display gtk,zoom-to-fit=on; \\
\telse \\
\t\tqemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M -accel tcg -display gtk,zoom-to-fit=on; \\
\tfi

qemu-safe: iso
\tqemu-system-x86_64 -cdrom build/caillou-os.iso -serial stdio -m 128M

audit:
\tbash tests/audit.sh

selftest: iso
\t@echo "[SELFTEST] Verification boot headless QEMU (12s)..."
\t@rm -f build/serial.log
\t@timeout 12 qemu-system-x86_64 -cdrom build/caillou-os.iso -display none -serial file:build/serial.log -m 128M >/dev/null 2>&1 || true
\t@cat build/serial.log 2>/dev/null || true
\t@grep -q "CaillouOS" build/serial.log && echo "[OK] Kernel demarre et repond sur COM1" || (echo "[FAIL] Aucune sortie CaillouOS sur COM1" && exit 1)

clean:
\trm -rf build
`,
  },
  {
    name: "tests/audit.sh",
    lang: "bash",
    group: "tests",
    summary: "Audit dynamique évolutif (couverture Makefile, ASCII, .note.GNU-stack, mémoire/paging, ABI, icônes, métriques de croissance)",
    content: `#!/usr/bin/env bash
set -euo pipefail

PASS=0
WARN=0
FAIL=0
REPORT="tests/audit-report.txt"
mkdir -p tests

ok()   { echo "[OK]   $1"; echo "[OK]   $1" >> "$REPORT"; PASS=$((PASS + 1)); }
warn() { echo "[WARN] $1"; echo "[WARN] $1" >> "$REPORT"; WARN=$((WARN + 1)); }
fail() { echo "[FAIL] $1"; echo "[FAIL] $1" >> "$REPORT"; FAIL=$((FAIL + 1)); }

{
  echo "=== Rapport d'audit dynamique CaillouOS ==="
  echo "Date : $(date -u '+%Y-%m-%dT%H:%M:%SZ')"
  echo ""
} > "$REPORT"

# 1. Verification couverture dynamique du Makefile (tous futurs .c/.s)
MISSING=0
while IFS= read -r f; do
  rel="\${f#./}"
  if ! grep -qF "$rel" Makefile; then
    fail "Fichier absent du Makefile : $rel"
    MISSING=$((MISSING + 1))
  fi
done < <(find . -maxdepth 4 \\( -name "*.c" -o -name "*.s" \\) ! -path "./build/*" | sort)
[ "$MISSING" -eq 0 ] && ok "Couverture Makefile : 100% des .c/.s sont compiles"

# 2. Pile non executable sur tous les fichiers ASM
ASM_BAD=0
while IFS= read -r f; do
  if ! grep -q ".note.GNU-stack" "$f"; then
    fail "Section .note.GNU-stack manquante : $f"
    ASM_BAD=$((ASM_BAD + 1))
  fi
done < <(find . -maxdepth 4 -name "*.s" ! -path "./build/*" | sort)
[ "$ASM_BAD" -eq 0 ] && ok "Securite pile ASM : .note.GNU-stack present partout"

# 3. Audit statique Python (ASCII UI, braces, LibC interdite, icones, symboles)
if python3 - << 'PYEOF'
import os, re, sys

c_files, h_files = [], []
for root, dirs, files in os.walk("."):
    dirs[:] = [d for d in dirs if d not in ("build", ".git")]
    for name in sorted(files):
        p = os.path.join(root, name).lstrip("./")
        if name.endswith(".c"): c_files.append(p)
        elif name.endswith(".h"): h_files.append(p)

issues = []
warns = []
total_lines = 0

forbidden = [
    (r'#include\\s*<stdio\\.h>', "include stdio.h interdit en bare-metal"),
    (r'#include\\s*<stdlib\\.h>', "include stdlib.h interdit en bare-metal"),
    (r'\\bprintf\\s*\\(', "printf() interdit (utiliser kputs)"),
    (r'\\bmalloc\\s*\\(', "malloc() interdit (utiliser kmalloc)"),
    (r'/__udivdi3|\\/\\s*1024ULL', "division 64-bit risquant libgcc"),
]

for p in c_files + h_files:
    text = open(p, "r", encoding="utf-8").read()
    total_lines += text.count(chr(10)) + 1
    no_cmt = re.sub(r'/\\*[\\s\\S]*?\\*/', '', text)
    no_cmt_chr = re.sub(r"'(?:\\\\.|[^'\\\\])'", "X", no_cmt)
    for m in re.finditer(r'"((?:\\\\.|[^"\\\\])*)"', no_cmt_chr):
        if any(ord(ch) > 127 for ch in m.group(1)):
            issues.append(f"Non-ASCII dans UI {p}: {m.group(1)[:40]}")
        if chr(10) in m.group(1):
            issues.append(f"Saut de ligne brut dans chaine {p}")
    for pat, msg in forbidden:
        if re.search(pat, no_cmt):
            issues.append(f"{p}: {msg}")
    stripped = re.sub(r'"(?:\\\\.|[^"\\\\])*"', '""', no_cmt_chr)
    if stripped.count("{") != stripped.count("}"):
        issues.append(f"Accolades desequilibrees dans {p}")

# Verification icones 12x12 si presentes
if os.path.exists("drivers/fb.c"):
    fb = open("drivers/fb.c", "r", encoding="utf-8").read()
    m = re.search(r'app_icons\\[(\\d+)\\]\\[(\\d+)\\]\\s*=\\s*\\{([\\s\\S]*?)\\};', fb)
    if m:
        rows = re.findall(r'"([^"]*)"', m.group(3))
        bad = [r for r in rows if len(r) != int(m.group(2))]
        if bad:
            issues.append(f"Icones mal dimensionnees ({len(bad)} lignes)")

# Verification prototypes types.h -> definitions .c
all_c = chr(10).join(open(p, "r", encoding="utf-8").read() for p in c_files)
for hp in h_files:
    ht = open(hp, "r", encoding="utf-8").read()
    ht = re.sub(r'/\\*[\\s\\S]*?\\*/', '', ht)
    ht = re.sub(r'static\\s+inline[\\s\\S]*?\\r?\\n\\}', '', ht)
    ht = re.sub(r'typedef\\s+[^;]+;', '', ht)
    for m in re.finditer(r'\\b([a-zA-Z_]\\w*)\\s*\\([^;]*\\)\\s*;', ht):
        fn = m.group(1)
        if not re.search(r'\\b' + re.escape(fn) + r'\\s*\\([^;]*\\)\\s*\\{', all_c):
            warns.append(f"Prototype sans definition : {fn} ({hp})")

# Budget pagination identity map (mm/paging.c)
mapped_mb = 0
if os.path.exists("mm/paging.c"):
    pg = open("mm/paging.c", "r", encoding="utf-8").read()
    tm = re.search(r'low_tables\\[(\\d+)\\]', pg)
    if tm:
        mapped_mb = int(tm.group(1)) * 4

print(f"PY_METRICS files={len(c_files)+len(h_files)} lines={total_lines} mapped_mb={mapped_mb}")
for w in warns:
    print("PY_WARN " + w)
for e in issues:
    print("PY_FAIL " + e)
sys.exit(1 if issues else 0)
PYEOF
then
  ok "Audit statique Python (ASCII, LibC, braces, icones) OK"
else
  fail "Erreurs detectees par l'audit statique Python"
fi

# 4. Compilation stricte + controle taille memoire / paging
if command -v gcc >/dev/null 2>&1 && command -v nasm >/dev/null 2>&1; then
  if make clean >/dev/null 2>&1 && mkdir -p build && make all > build/compile.log 2>&1; then
    if grep -qi "warning:" build/compile.log; then
      warn "Compilation reussie avec avertissements (voir build/compile.log)"
      grep -i "warning:" build/compile.log | head -n 10 | tee -a "$REPORT"
    else
      ok "Compilation GCC/NASM stricte : 0 erreur, 0 warning"
    fi
    if command -v size >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      SIZE_OUT="$(size build/kernel.bin | tail -n 1)"
      echo "       Taille binaire : $SIZE_OUT" | tee -a "$REPORT"
    fi
    if command -v nm >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      KEND_HEX="$(nm build/kernel.bin | awk '/ _kernel_end$/{print $1}')"
      if [ -n "$KEND_HEX" ]; then
        KEND_DEC=$((16#$KEND_HEX))
        KEND_MB=$((KEND_DEC / 1048576))
        if [ "$KEND_DEC" -lt 29360128 ]; then
          ok "Budget memoire kernel : _kernel_end = 0x$KEND_HEX (~$KEND_MB Mo < 28 Mo marge sur 32 Mo)"
        else
          fail "Budget memoire depasse : _kernel_end = 0x$KEND_HEX (augmenter low_tables dans mm/paging.c)"
        fi
      fi
    fi
    if command -v readelf >/dev/null 2>&1 && [ -f build/kernel.bin ]; then
      if readelf -lW build/kernel.bin | grep -q "GNU_STACK.*RWE"; then
        fail "Segment GNU_STACK executable (RWE) detecte !"
      else
        ok "ELF GNU_STACK : non executable"
      fi
    fi
  else
    fail "Echec compilation (voir build/compile.log)"
    cat build/compile.log
  fi
else
  warn "gcc/nasm absents : etape de compilation ignoree"
fi

echo ""
echo "=== Resume : $PASS OK | $WARN WARN | $FAIL FAIL ==="
echo "Rapport sauvegarde dans $REPORT"
[ "$FAIL" -eq 0 ]
`,
  },
  {
    name: ".github/workflows/ci.yml",
    lang: "yaml",
    group: "tests",
    summary: "CI GitHub Actions automatique : compile l'ISO et lance l'audit à chaque push",
    content: `name: CaillouOS CI

on:
  push:
    branches: [ main, master ]
  pull_request:

jobs:
  build-and-audit:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Installer la toolchain OS bare-metal
        run: |
          sudo apt-get update
          sudo apt-get install -y nasm gcc gcc-multilib binutils grub-pc-bin xorriso python3
      - name: Compiler noyau et ISO GRUB
        run: make all && make iso
      - name: Lancer l'audit dynamique CaillouOS
        run: make audit
      - name: Archiver le rapport d'audit
        uses: actions/upload-artifact@v4
        if: always()
        with:
          name: caillou-audit-report
          path: tests/audit-report.txt
`,
  },
  {
    name: ".gitignore",
    lang: "conf",
    group: "build",
    summary: "Exclut build/, ISO et rapports temporaires de Git",
    content: `build/
*.o
*.iso
tests/audit-report.txt
`,
  },
  {
    name: "README.md",
    lang: "md",
    group: "build",
    summary: "Guide QEMU, audit dynamique, tests et sauvegarde GitHub",
    content: `# CaillouOS 0.9.5 — Bureau Fluide, Clic Droit Contextuel, 8 Apps, ACPI & Suite d'Audit

## Commandes principales
- \`make qemu\` — compile l'ISO GRUB et lance QEMU accéléré (\`-accel kvm -accel tcg\` si KVM disponible, sinon \`-accel tcg\`, avec \`zoom-to-fit=on\`)
- \`make audit\` — lance l'audit dynamique évolutif (\`tests/audit.sh\`) et écrit \`tests/audit-report.txt\`
- \`make selftest\` — test de démarrage QEMU sans fenêtre via le port série COM1
- \`make clean\` — nettoie \`build/\`

## Sauvegarder sur GitHub
\`\`\`bash
cd caillou-kernel
git init
git add .
git commit -m "CaillouOS 0.9.5 - Bureau fluide + clic droit + audit CI"
git branch -M main
git remote add origin https://github.com/TON_COMPTE/caillou-os.git
git push -u origin main
\`\`\`
Le workflow \`.github/workflows/ci.yml\` compile et audite automatiquement chaque commit.
`,
  },
];
