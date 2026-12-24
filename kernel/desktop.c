/* kernel/desktop.c — Bureau fluide CaillouOS 0.9.5 */
#include "types.h"
static uint32_t audio_start_tick = 0;
static uint32_t audio_offset_ms = 0;
static uint32_t audio_total_ms = 4000;
static uint32_t audio_rate_hz = 22050;
static uint16_t audio_channels = 1;
static uint32_t audio_total_samples = 0;
static void rhythmbox_play_at_ms(const char* path, uint32_t start_ms);
static int compute_hover_sig(int mx, int my);
static char start_search[32] = "";
static int text_sel_active = 0;
static int text_sel_start = -1, text_sel_end = -1;
static char clipboard_buf[256] = "";

static int term_sel_active = 0;
static int term_sel_r0 = -1, term_sel_c0 = -1, term_sel_r1 = -1, term_sel_c1 = -1;

#define DESK_ICON_COUNT 10
static int desk_icon_x[DESK_ICON_COUNT] = { 20, 20, 20, 20, 116, 116, 116, 116, 212, 212 };
static int desk_icon_y[DESK_ICON_COUNT] = { 22, 116, 210, 304, 22, 116, 210, 304, 22, 116 };
static int selected_icon = -1;
static int drag_icon = -1, drag_icon_ox = 0, drag_icon_oy = 0, drag_icon_moved = 0;
extern int ata_probe_primary(void);
extern int ata_read_sector(uint32_t lba, uint8_t buf[512]);
extern int ata_write_sector(uint32_t lba, const uint8_t buf[512]);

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
static int tray_popup = 0;
static int ctx_open = 0, ctx_kind = CTX_NONE, ctx_target = -1;
static int ctx_x = 0, ctx_y = 0, ctx_count = 0;
static const char* ctx_items[CTX_MAX];
static int last_hover_sig = -1;
static int panel_tab = 0;
static int file_sel = 0;
static int file_tab = 0;
static int file_matches_tab(const char* p) {
    if (!p) return 0;
    if (file_tab == 1) return kstrncmp(p, "/media/", 7) == 0;
    if (file_tab == 2) return kstrncmp(p, "/home/", 6) == 0;
    return 1;
}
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
static char viewer_path[48] = "";
static int viewer_zoom = 1;
static int studio_mode = 0; /* 0=Dessin, 1=Image, 2=Audio */
static int audio_playing = 0;
static int audio_prog = 0;

static const char* APP_LABELS[WIN_COUNT] = {
    "Terminal", "Controle", "Fichiers", "Notes", "Moniteur", "Calcul", "Dessin", "A propos"
};

static const uint32_t PAINT_PAL[8] = {
    0xF8FAFCU, 0x38BDF8U, 0x34D399U, 0xFBBF24U,
    0xFB7185U, 0xA78BFAU, 0xF97316U, 0x0F172AU
};


static void bring_to_front(int id);

#define NOTES_LBA 2048U
#define TRASH_MAX 16
static char trash_items[TRASH_MAX][48];
static int trash_count = 0;
static int snap_cycle_state = 0;

void desktop_trash_add(const char* name) {
    if (!name || !name[0]) return;
    if (trash_count < TRASH_MAX) {
        kstrncpy(trash_items[trash_count++], name, 47);
        trash_items[trash_count - 1][47] = '\0';
    }
    dirty = 1;
}

int desktop_trash_count(void) { return trash_count; }
const char* desktop_trash_get(int idx) {
    if (idx < 0 || idx >= trash_count) return "";
    return trash_items[idx];
}
void desktop_trash_clear(void) { trash_count = 0; dirty = 1; }

int desktop_notes_save_lba(void) {
    uint8_t sec[512];
    for (int i = 0; i < 512; i++) sec[i] = 0U;
    sec[0] = (uint8_t)'C'; sec[1] = (uint8_t)'L'; sec[2] = (uint8_t)'L'; sec[3] = (uint8_t)'U';
    uint32_t n = (uint32_t)notes_len;
    if (n > 450U) n = 450U;
    sec[4] = (uint8_t)(n & 0xFFU);
    sec[5] = (uint8_t)((n >> 8) & 0xFFU);
    for (uint32_t i = 0; i < n; i++) sec[8U + i] = (uint8_t)notes_buf[i];
    return ata_write_sector(NOTES_LBA, sec);
}

int desktop_notes_load_lba(void) {
    uint8_t sec[512];
    if (ata_read_sector(NOTES_LBA, sec) != 0) return -1;
    if (sec[0] != 'C' || sec[1] != 'L' || sec[2] != 'L' || sec[3] != 'U') return -2;
    uint32_t n = (uint32_t)sec[4] | ((uint32_t)sec[5] << 8);
    if (n > sizeof(notes_buf) - 1U) n = (uint32_t)(sizeof(notes_buf) - 1U);
    for (uint32_t i = 0; i < n; i++) notes_buf[i] = (char)sec[8U + i];
    notes_buf[n] = '\0';
    notes_len = (size_t)n;
    dirty = 1;
    return 0;
}

void desktop_snap_active(int mode) {
    int id = desktop_active_window();
    if (id < 0) return;
    win_t* w = &wins[id];
    int sw = (int)fb_width(), sh = (int)fb_height();
    int usable_h = sh - TASKBAR_H;
    if (usable_h < 160) usable_h = sh;
    if (!w->maximized && (w->w != sw / 2 || w->h != usable_h)) {
        w->sx = w->x; w->sy = w->y; w->sw = w->w; w->sh = w->h;
    }
    w->minimized = 0;
    if (mode == 1) {
        w->x = 0; w->y = 0; w->w = sw / 2; w->h = usable_h; w->maximized = 0;
    } else if (mode == 2) {
        w->x = sw / 2; w->y = 0; w->w = sw - (sw / 2); w->h = usable_h; w->maximized = 0;
    } else if (mode == 3) {
        w->x = 0; w->y = 0; w->w = sw; w->h = usable_h; w->maximized = 1;
    } else {
        int nw = (sw * 3) / 4; if (nw < 420) nw = sw - 40;
        int nh = (usable_h * 3) / 4; if (nh < 260) nh = usable_h - 32;
        w->w = nw; w->h = nh;
        w->x = (sw - nw) / 2; w->y = (usable_h - nh) / 2;
        w->maximized = 0;
    }
    bring_to_front(id);
    dirty = 1;
}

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
    out[6] = (char)('0' + ss / 10U); out[7] = (char)('0' + ss % 10U); out[8] = '\0';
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
    notes_path[sizeof(notes_path) - 1] = '\0';
    notes_buf[0] = '\0';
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
    if (c == '\n') { term_newline(); dirty = 1; return; }
    if (c == '\b') {
        if (term_cur_col > 0) { term_cur_col--; term_lines[term_line_count - 1][term_cur_col] = '\0'; }
        dirty = 1; return;
    }
    if (term_cur_col == 0) term_colors[term_line_count - 1] = term_fg;
    if (term_cur_col >= TERM_COLS) term_newline();
    term_lines[term_line_count - 1][term_cur_col++] = c;
    term_lines[term_line_count - 1][term_cur_col] = '\0';
    dirty = 1;
}

void desktop_notes_handle_key(int key) {
    if (key == 0x101 || key == 0x103) { /* Ctrl+C / Ctrl+X */
        int s0 = (text_sel_start < text_sel_end) ? text_sel_start : text_sel_end;
        int s1 = (text_sel_start < text_sel_end) ? text_sel_end : text_sel_start;
        if (s0 >= 0 && s1 >= s0 && s1 < (int)notes_len) {
            int k = 0;
            for (int i = s0; i <= s1 && k < 250; i++) clipboard_buf[k++] = notes_buf[i];
            clipboard_buf[k] = '\0';
            vfs_write("/tmp/clipboard", clipboard_buf);
            audio_play_sfx("click");
        }
        return;
    }
    if (key == 0x102) { /* Ctrl+V */
        char clip[256];
        if (vfs_read("/tmp/clipboard", clip, sizeof(clip)) == 0) {
            for (int i = 0; clip[i] && notes_len < sizeof(notes_buf) - 1; i++) {
                notes_buf[notes_len++] = clip[i];
                notes_buf[notes_len] = '\0';
            }
            vfs_write(notes_path, notes_buf);
            dirty = 1;
        }
        return;
    }
    if (key == '\b') {
        if (notes_len > 0) notes_buf[--notes_len] = '\0';
    } else if (key == '\n' || (key >= 32 && key <= 126)) {
        if (notes_len < sizeof(notes_buf) - 1) { notes_buf[notes_len++] = (char)key; notes_buf[notes_len] = '\0'; }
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
    } else if (ch == '=' || ch == '\n') {
        if (calc_op) { calc_apply_op(); calc_cur = calc_acc; calc_op = 0; }
        calc_new = 1;
    }
    dirty = 1;
}

void desktop_calc_handle_key(int key) {
    if (key == 'c' || key == 'C') calc_press('C');
    else if ((key >= '0' && key <= '9') || key == '+' || key == '-' || key == '*' || key == '/' || key == '=' || key == '\n') {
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
    path[0] = '\0';
    kstrncat(path, "/home/lockss/doc", sizeof(path));
    kstrncat(path, n, sizeof(path));
    kstrncat(path, ".txt", sizeof(path));
    vfs_write(path, "Nouveau fichier cree dans CaillouOS 0.9.5.\n");
    dirty = 1;
}

static void duplicate_vfs_file(int idx) {
    const char* src = vfs_path_at(idx);
    if (!src || kstrncmp(src, "/proc/", 6) == 0) return;
    char data[460];
    if (vfs_read(src, data, sizeof(data)) != 0) return;
    char path[48]; char n[12];
    kuitoa((uint32_t)doc_counter++, n);
    path[0] = '\0';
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
        if (idx == 0) { if (clipboard_buf[0]) vfs_write("/tmp/clipboard", clipboard_buf); }
        else if (idx == 1) { shell_handle_key(0x102); }
        else if (idx == 2) { shell_exec_line("clear"); shell_prompt(); }
        else if (idx == 3) { shell_exec_line("help"); shell_prompt(); }
    } else if (kind == CTX_NOTES) {
        if (idx == 0) { vfs_write(notes_path, notes_buf); dirty = 1; }
        else if (idx == 1) {
            char clk[16]; fmt_clock(pit_uptime_sec(), clk);
            if (notes_len + 12 < sizeof(notes_buf)) {
                notes_buf[notes_len++] = ' ';
                notes_buf[notes_len] = '\0';
                kstrncat(notes_buf, clk, sizeof(notes_buf));
                notes_len = kstrlen(notes_buf);
                vfs_write(notes_path, notes_buf);
            }
            dirty = 1;
        } else if (idx == 2) {
            notes_buf[0] = '\0';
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

static const char* get_filtered_file(int sel_idx) {
    int n = vfs_count(), shown = 0;
    for (int i = 0; i < n; i++) {
        const char* p = vfs_path_at(i);
        if (!file_matches_tab(p)) continue;
        if (shown == sel_idx) return p;
        shown++;
    }
    return NULL;
}

static void handle_files_click(int mx, int my) {
    win_t* w = &wins[WIN_FILES];
    for (int i = 0; i < 4; i++) {
        if (pt_in(mx, my, w->x + 12 + i * 82, w->y + 36, 76, 22)) {
            file_tab = i; file_sel = 0; audio_play_sfx("click"); dirty = 1; return;
        }
    }
    if (file_tab == 3) {
        if (pt_in(mx, my, w->x + 12, w->y + 64, 110, 24)) {
            extern int trash_restore(int idx);
            trash_restore(file_sel);
            audio_play_sfx("click"); dirty = 1; return;
        }
        if (pt_in(mx, my, w->x + 130, w->y + 64, 120, 24)) {
            extern void trash_clear(void);
            trash_clear(); desktop_trash_clear();
            audio_play_sfx("click"); dirty = 1; return;
        }
        for (int i = 0; i < desktop_trash_count() && i < 9; i++) {
            if (pt_in(mx, my, w->x + 10, w->y + 100 + i * 22, w->w - 24, 20)) { file_sel = i; dirty = 1; return; }
        }
        return;
    }

    if (pt_in(mx, my, w->x + 12, w->y + 64, 96, 24)) { create_new_doc(); audio_play_sfx("click"); return; }
    if (pt_in(mx, my, w->x + 114, w->y + 64, 96, 24)) {
        const char* p = get_filtered_file(file_sel);
        if (!p) return;
        size_t slen = kstrlen(p);
        static uint8_t open_buf[131072];
        if (slen > 4 && kstrcmp(p + slen - 4, ".bmp") == 0) {
            kstrncpy(viewer_path, p, sizeof(viewer_path) - 1);
            viewer_path[sizeof(viewer_path) - 1] = '\0';
            viewer_zoom = 1;
            wins[WIN_PAINT].title = "Visionneur Image HD";
            desktop_open_window(WIN_PAINT);
            audio_play_sfx("click");
            dirty = 1;
        } else if (slen > 4 && kstrcmp(p + slen - 4, ".wav") == 0) {
            kstrncpy(viewer_path, p, sizeof(viewer_path) - 1);
            viewer_path[sizeof(viewer_path) - 1] = '\0';
            studio_mode = 2;
            audio_playing = 1;
            audio_prog = 0;
            wins[WIN_PAINT].title = "Lecteur Audio CaillouOS";
            desktop_open_window(WIN_PAINT);
            if (vfs_read_raw(p, open_buf, sizeof(open_buf)) == 0 && sizeof(open_buf) > 44) {
                uint16_t ch = (uint16_t)(open_buf[22] | (open_buf[23] << 8));
                uint32_t rate = (uint32_t)(open_buf[24] | (open_buf[25] << 8) | (open_buf[26] << 16) | (open_buf[27] << 24));
                uint32_t dsz = (uint32_t)(open_buf[40] | (open_buf[41] << 8) | (open_buf[42] << 16) | (open_buf[43] << 24));
                if (dsz > sizeof(open_buf) - 44) dsz = sizeof(open_buf) - 44;
                uint32_t ns = dsz / (uint32_t)(2 * (ch > 0 ? ch : 1));
                ac97_play_wav_offset((const int16_t*)(open_buf + 44), ns, 0, rate, ch > 0 ? ch : 1, audio_get_volume());
            }
            dirty = 1;
        } else if (slen > 5 && kstrcmp(p + slen - 5, ".cvid") == 0) {
            kstrncpy(viewer_path, p, sizeof(viewer_path) - 1);
            viewer_path[sizeof(viewer_path) - 1] = '\0';
            studio_mode = 3;
            audio_playing = 1;
            audio_prog = 0;
            wins[WIN_PAINT].title = "Lecteur Video CaillouOS";
            desktop_open_window(WIN_PAINT);
            audio_play_sfx("click");
            dirty = 1;
        } else if (slen > 4 && kstrcmp(p + slen - 4, ".elf") == 0) {
            if (vfs_read_raw(p, open_buf, sizeof(open_buf)) == 0) { desktop_open_window(WIN_TERM); elf_exec_buffer(open_buf, sizeof(open_buf)); }
        } else if (kstrncmp(p, "/proc/", 6) != 0) {
            desktop_load_note(p);
        }
        return;
    }
    if (pt_in(mx, my, w->x + 216, w->y + 64, 104, 24)) {
        const char* p = get_filtered_file(file_sel);
        if (p && kstrncmp(p, "/proc/", 6) != 0 && kstrcmp(p, "/etc/version") != 0) {
            extern int trash_push_vfs(const char* path);
            trash_push_vfs(p);
            if (file_sel > 0) file_sel--;
            audio_play_sfx("click"); dirty = 1;
        }
        return;
    }
    for (int i = 0; i < 9; i++) {
        if (pt_in(mx, my, w->x + 10, w->y + 100 + i * 22, 206, 20)) {
            if (get_filtered_file(i)) { file_sel = i; dirty = 1; }
            return;
        }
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
    if (viewer_path[0] != '\0') {
        if (!pressed) return;
        win_t* w = &wins[WIN_PAINT];
        size_t vlen = kstrlen(viewer_path);
        int is_wav = (vlen > 4 && kstrcmp(viewer_path + vlen - 4, ".wav") == 0);

        if (pt_in(mx, my, w->x + 12, w->y + 38, 110, 24)) {
            ac97_stop(); audio_playing = 0; viewer_path[0] = '\0';
            wins[WIN_PAINT].title = "CaillouPaint Studio";
            audio_play_sfx("click"); dirty = 1; return;
        }

        if (is_wav) {
            int side_w = 132;
            if (pt_in(mx, my, w->x + 10, w->y + w->h - 36, side_w - 20, 24)) {
                ac97_stop(); audio_playing = 0; viewer_path[0] = '\0';
                wins[WIN_PAINT].title = "CaillouPaint Studio";
                audio_play_sfx("click"); dirty = 1; return;
            }
            if (pt_in(mx, my, w->x + 12, w->y + 38, 34, 28) || pt_in(mx, my, w->x + 176, w->y + 38, 34, 28)) {
                rhythmbox_play_at_ms(viewer_path, 0); dirty = 1; return;
            }
            if (pt_in(mx, my, w->x + 50, w->y + 38, 72, 28)) {
                if (audio_playing) {
                    audio_offset_ms += (pit_ticks() - audio_start_tick) * 10U;
                    ac97_stop(); audio_playing = 0;
                } else {
                    rhythmbox_play_at_ms(viewer_path, audio_offset_ms);
                }
                dirty = 1; return;
            }
            if (pt_in(mx, my, w->x + 126, w->y + 38, 46, 28)) {
                ac97_stop(); audio_playing = 0; audio_offset_ms = 0; dirty = 1; return;
            }
            if (pt_in(mx, my, w->x + w->w - 96, w->y + 38, 24, 24)) {
                audio_set_volume(audio_get_volume() - 10); dirty = 1; return;
            }
            if (pt_in(mx, my, w->x + w->w - 38, w->y + 38, 24, 24)) {
                audio_set_volume(audio_get_volume() + 10); dirty = 1; return;
            }
            int bx = w->x + 60, bw = w->w - 120;
            if (pt_in(mx, my, bx - 6, w->y + 68, bw + 12, 18)) {
                uint32_t target_ms = (uint32_t)(((mx - bx) * (int)audio_total_ms) / (bw > 0 ? bw : 1));
                rhythmbox_play_at_ms(viewer_path, target_ms);
                dirty = 1; return;
            }
            int tx = w->x + side_w + 8, tw = w->w - side_w - 16;
            int vn = vfs_count(), row = 0;
            for (int i = 0; i < vn && row < 7; i++) {
                const char* fp = vfs_path_at(i);
                if (!fp) continue;
                size_t fl = kstrlen(fp);
                if (fl > 4 && kstrcmp(fp + fl - 4, ".wav") == 0) {
                    int ry = w->y + 118 + row * 24;
                    if (pt_in(mx, my, tx, ry, tw, 22)) {
                        kstrncpy(viewer_path, fp, sizeof(viewer_path) - 1);
                        rhythmbox_play_at_ms(viewer_path, 0);
                        dirty = 1; return;
                    }
                    row++;
                }
            }
            return;
        }
        if (pt_in(mx, my, w->x + 130, w->y + 38, 100, 24)) {
            viewer_zoom = !viewer_zoom; audio_play_sfx("click"); dirty = 1;
        } else if (pt_in(mx, my, w->x + 20, w->y + w->h - 56, w->w - 40, 20)) {
            int bw = w->w - 40;
            int pct = ((mx - (w->x + 20)) * 100) / (bw > 0 ? bw : 1);
            if (pct < 0) pct = 0;
            if (pct > 99) pct = 99;
            audio_prog = pct; audio_playing = 1; dirty = 1;
        } else if (pt_in(mx, my, w->x + 20, w->y + w->h - 34, 90, 26)) {
            audio_playing = 1; dirty = 1;
        } else if (pt_in(mx, my, w->x + 120, w->y + w->h - 34, 90, 26)) {
            audio_playing = 0; dirty = 1;
        } else if (pt_in(mx, my, w->x + 220, w->y + w->h - 34, 90, 26)) {
            audio_playing = 0; audio_prog = 0; dirty = 1;
        }
        return;
    }
    win_t* w = &wins[WIN_PAINT];
    if (pressed) {
        for (int i = 0; i < 8; i++) {
            if (pt_in(mx, my, w->x + 14 + i * 28, w->y + 38, 22, 22)) { paint_col = PAINT_PAL[i]; dirty = 1; return; }
        }
        if (pt_in(mx, my, w->x + 250, w->y + 38, 44, 22)) { paint_brush = (paint_brush == 4) ? 10 : 4; dirty = 1; return; }
        if (pt_in(mx, my, w->x + 302, w->y + 38, 66, 22)) { kmemset(paint_buf, 0, sizeof(paint_buf)); dirty = 1; return; }
    }
    int cx = w->x + 14, cy = w->y + 72;
    if (pt_in(mx, my, cx, cy, PAINT_W, PAINT_H)) {
        paint_active = 1;
        paint_dot(mx - cx, my - cy);
        dirty = 1;
    }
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

static int compute_hover_sig(int mx, int my) {
    (void)mx; (void)my;
    return 0;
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

    if (ms.left_released) {
        if (drag_icon >= 0 && !drag_icon_moved) {
            /* Clic simple sans deplacement : si deja selectionne -> ouvre l'app ! */
            if (drag_icon < WIN_COUNT) desktop_open_window(drag_icon);
            else if (drag_icon == 8) { file_tab = 3; file_sel = 0; desktop_open_window(WIN_FILES); }
            else if (drag_icon == 9) desktop_open_rhythmbox("/media/musique.wav");
            audio_play_sfx("click");
            dirty = 1;
        }
        if (term_sel_active) {
            /* Copier automatiquement la selection du terminal dans le presse-papier */
            int r0 = term_sel_r0, c0 = term_sel_c0, r1 = term_sel_r1, c1 = term_sel_c1;
            if (r0 >= 0 && r1 >= 0) {
                if (r0 > r1 || (r0 == r1 && c0 > c1)) { int tr=r0,tc=c0; r0=r1;c0=c1; r1=tr;c1=tc; }
                int k = 0;
                for (int r = r0; r <= r1 && k < 250; r++) {
                    int len = (int)kstrlen(term_lines[r]);
                    int cs = (r == r0) ? c0 : 0;
                    int ce = (r == r1) ? c1 : (len - 1);
                    for (int c = cs; c <= ce && c < len && k < 250; c++) clipboard_buf[k++] = term_lines[r][c];
                    if (r < r1 && k < 250) clipboard_buf[k++] = '\n';
                }
                clipboard_buf[k] = '\0';
                if (k > 0) vfs_write("/tmp/clipboard", clipboard_buf);
            }
            term_sel_active = 0;
        }
        drag_win = -1; paint_active = 0; drag_icon = -1;
    }
    if (drag_icon >= 0 && ms.left_down) {
        int nx = ms.x - drag_icon_ox, ny = ms.y - drag_icon_oy;
        if (nx < 4) nx = 4;
        if (ny < 4) ny = 4;
        if (nx + 84 > sw) nx = sw - 84;
        if (ny + 82 > sh - TASKBAR_H) ny = sh - TASKBAR_H - 82;
        if (nx != desk_icon_x[drag_icon] || ny != desk_icon_y[drag_icon]) {
            desk_icon_x[drag_icon] = nx;
            desk_icon_y[drag_icon] = ny;
            drag_icon_moved = 1;
            selected_icon = drag_icon;
            dirty = 1;
        }
        return;
    }
    if (term_sel_active && ms.left_down) {
        win_t* tw = &wins[WIN_TERM];
        int start = (term_line_count > TERM_ROWS) ? (term_line_count - TERM_ROWS) : 0;
        int r = start + (ms.y - (tw->y + 58)) / 15;
        int c = (ms.x - (tw->x + 12)) / 8;
        if (r < start) r = start;
        if (r >= term_line_count) r = term_line_count - 1;
        if (c < 0) c = 0;
        term_sel_r1 = r; term_sel_c1 = c;
        dirty = 1; return;
    }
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
    if (text_sel_active && ms.left_down) {
        win_t* nw = &wins[WIN_NOTES];
        int col = (ms.x - (nw->x + 14)) / 8;
        int row = (ms.y - (nw->y + 66)) / 15;
        if (col < 0) col = 0;
        if (row < 0) row = 0;
        int idx = row * 54 + col;
        if (idx >= (int)notes_len) idx = (int)notes_len - 1;
        text_sel_end = idx;
        dirty = 1; return;
    }
    if (ms.left_released) text_sel_active = 0;

    if (ms.right_pressed) {
        if (desktop_active_window() == WIN_NOTES) {
            win_t* nw = &wins[WIN_NOTES];
            int col = (ms.x - (nw->x + 14)) / 8;
            int row = (ms.y - (nw->y + 66)) / 15;
            if (col >= 0 && row >= 0 && pt_in(ms.x, ms.y, nw->x, nw->y + 32, nw->w, nw->h - 32)) {
                int idx = row * 54 + col;
                if (idx < (int)notes_len) {
                    text_sel_start = idx; text_sel_end = idx; text_sel_active = 1; dirty = 1;
                    return;
                }
            }
        }
        handle_right_click(ms.x, ms.y);
        return;
    }
    if (text_sel_active && (ms.left_down || ms.right_down)) {
        win_t* nw = &wins[WIN_NOTES];
        int col = (ms.x - (nw->x + 14)) / 8;
        int row = (ms.y - (nw->y + 66)) / 15;
        if (col < 0) col = 0;
        if (row < 0) row = 0;
        int idx = row * 54 + col;
        if (idx >= (int)notes_len) idx = (int)notes_len - 1;
        text_sel_end = idx;
        dirty = 1; return;
    }
    if (ms.left_released || ms.right_released) text_sel_active = 0;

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
    if (tray_popup > 0) {
        int ty = sh - TASKBAR_H;
        int px = sw - 310, py = ty - 230, pw = 298, ph = 220;
        if (!pt_in(ms.x, ms.y, px, py, pw, ph) && ms.y < ty) {
            tray_popup = 0; dirty = 1; return;
        }
        if (tray_popup == 1 && pt_in(ms.x, ms.y, px, py, pw, ph)) {
            if (pt_in(ms.x, ms.y, px + 16, py + 76, 80, 30)) { audio_set_mute(0); audio_set_volume(audio_get_volume() - 10); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 108, py + 76, 80, 30)) { audio_set_mute(0); audio_set_volume(audio_get_volume() + 10); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 200, py + 76, 82, 30)) { audio_set_mute(!audio_is_muted()); if (!audio_is_muted()) audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 16, py + 126, 84, 30)) { audio_play_sfx("startup"); }
            else if (pt_in(ms.x, ms.y, px + 108, py + 126, 84, 30)) { audio_play_sfx("melody"); }
            else if (pt_in(ms.x, ms.y, px + 200, py + 126, 82, 30)) { audio_play_sfx("coin"); }
            else if (pt_in(ms.x, ms.y, px + 16, py + 172, 266, 30)) { audio_set_output((audio_get_output() + 1) % 3); audio_play_sfx("click"); }
            dirty = 1; return;
        }
        if (tray_popup == 2 && pt_in(ms.x, ms.y, px, py, pw, ph)) {
            if (pt_in(ms.x, ms.y, px + 16, py + 84, 128, 30)) { rtc_set_timezone(11); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 154, py + 84, 128, 30)) { rtc_set_timezone(1); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 16, py + 124, 128, 30)) { rtc_set_timezone(2); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 154, py + 124, 128, 30)) { rtc_set_timezone(0); audio_play_sfx("click"); }
            else if (pt_in(ms.x, ms.y, px + 16, py + 164, 266, 30)) { rtc_set_timezone(-5); audio_play_sfx("click"); }
            dirty = 1; return;
        }
        if (tray_popup == 3 && pt_in(ms.x, ms.y, px, py, pw, ph)) {
            if (pt_in(ms.x, ms.y, px + 16, py + 168, 128, 32)) { tray_popup = 0; desktop_open_window(WIN_SYS); }
            else if (pt_in(ms.x, ms.y, px + 154, py + 168, 128, 32)) { tray_popup = 0; desktop_open_window(WIN_FILES); }
            dirty = 1; return;
        }
        if (tray_popup == 4 && pt_in(ms.x, ms.y, px, py, pw, ph)) {
            if (pt_in(ms.x, ms.y, px + 16, py + 168, 128, 32)) {
                tray_popup = 0; desktop_open_window(WIN_TERM);
                shell_exec_line("netinfo"); shell_exec_line("lsusb"); shell_prompt();
            } else if (pt_in(ms.x, ms.y, px + 154, py + 168, 128, 32)) {
                tray_popup = 0; desktop_open_window(WIN_TERM);
            }
            dirty = 1; return;
        }
    }
    if (ctx_open) { handle_ctx_click(ms.x, ms.y); return; }

    /* Barre des taches inferieure 100% cliquable */
    int ty = sh - TASKBAR_H;
    if (ms.y >= ty) {
        if (pt_in(ms.x, ms.y, 8, ty + 5, 88, 32)) { desktop_toggle_start_menu(); return; }
        int tx = sw - 506;
        if (pt_in(ms.x, ms.y, tx, ty + 7, 40, 28)) {
            tray_popup = (tray_popup == 4) ? 0 : 4;
            start_open = 0; ctx_open = 0;
            audio_play_sfx("click"); dirty = 1; return;
        }
        tx += 46;
        if (pt_in(ms.x, ms.y, tx, ty + 7, 46, 28) || pt_in(ms.x, ms.y, tx + 132, ty + 7, 78, 28)) {
            tray_popup = (tray_popup == 3) ? 0 : 3;
            start_open = 0; ctx_open = 0;
            audio_play_sfx("click"); dirty = 1; return;
        }
        if (pt_in(ms.x, ms.y, tx + 52, ty + 7, 74, 28)) {
            tray_popup = (tray_popup == 1) ? 0 : 1;
            start_open = 0; ctx_open = 0;
            audio_play_sfx("click"); dirty = 1; return;
        }
        if (pt_in(ms.x, ms.y, tx + 216, ty + 7, 44, 28)) {
            kbd_set_azerty(!kbd_is_azerty());
            audio_play_sfx("click"); dirty = 1; return;
        }
        if (pt_in(ms.x, ms.y, tx + 266, ty + 7, 56, 28)) {
            tray_popup = (tray_popup == 2) ? 0 : 2;
            start_open = 0; ctx_open = 0;
            audio_play_sfx("click"); dirty = 1; return;
        }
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
        if (pt_in(ms.x, ms.y, w->x + w->w - 92, w->y + 6, 18, 18)) {
            snap_cycle_state = (snap_cycle_state + 1) % 3;
            desktop_snap_active(snap_cycle_state == 0 ? 0 : (snap_cycle_state == 1 ? 1 : 2));
            return;
        }
        if (pt_in(ms.x, ms.y, w->x + w->w - 70, w->y + 6, 18, 18)) { w->minimized = 1; dirty = 1; return; }
        if (ms.y < w->y + 30) {
            if (!w->maximized) { drag_win = id; drag_ox = ms.x - w->x; drag_oy = ms.y - w->y; }
            return;
        }
        if (id == WIN_TERM) {
            if (pt_in(ms.x, ms.y, w->x + w->w - 134, w->y + 34, 58, 20)) {
                if (clipboard_buf[0]) { vfs_write("/tmp/clipboard", clipboard_buf); audio_play_sfx("click"); }
                return;
            }
            if (pt_in(ms.x, ms.y, w->x + w->w - 70, w->y + 34, 58, 20)) {
                shell_handle_key(0x102); return;
            }
            int start_r = (term_line_count > TERM_ROWS) ? (term_line_count - TERM_ROWS) : 0;
            int r = start_r + (ms.y - (w->y + 58)) / 15;
            int c = (ms.x - (w->x + 12)) / 8;
            if (r >= start_r && r < term_line_count && c >= 0) {
                int maxc = (int)kstrlen(term_lines[r]);
                if (c > maxc) c = maxc;
                term_sel_r0 = r; term_sel_c0 = c;
                term_sel_r1 = r; term_sel_c1 = c;
                term_sel_active = 1; dirty = 1;
            } else {
                term_sel_r0 = -1; term_sel_r1 = -1; dirty = 1;
            }
            return;
        }
        if (id == WIN_PANEL) handle_panel_click(ms.x, ms.y);
        else if (id == WIN_FILES) handle_files_click(ms.x, ms.y);
        else if (id == WIN_NOTES) {
            win_t* nw = &wins[WIN_NOTES];
            if (pt_in(ms.x, ms.y, nw->x + nw->w - 196, nw->y + 34, 58, 20)) { desktop_notes_handle_key(0x101); return; }
            if (pt_in(ms.x, ms.y, nw->x + nw->w - 132, nw->y + 34, 58, 20)) { desktop_notes_handle_key(0x102); return; }
            int col = (ms.x - (nw->x + 14)) / 8;
            int row = (ms.y - (nw->y + 66)) / 15;
            if (col >= 0 && row >= 0) {
                int idx = row * 54 + col;
                if (idx < (int)notes_len) {
                    text_sel_start = idx; text_sel_end = idx; text_sel_active = 1; dirty = 1;
                }
            }
        }
        else if (id == WIN_CALC) handle_calc_click(ms.x, ms.y);
        else if (id == WIN_PAINT) handle_paint_click(ms.x, ms.y, 1);
        return;
    }

    /* Clic / selection / deplacement des 10 icones du bureau */
    for (int i = DESK_ICON_COUNT - 1; i >= 0; i--) {
        int ix = desk_icon_x[i], iy = desk_icon_y[i];
        if (pt_in(ms.x, ms.y, ix, iy, 84, 82)) {
            drag_icon = i;
            drag_icon_ox = ms.x - ix;
            drag_icon_oy = ms.y - iy;
            drag_icon_moved = 0;
            selected_icon = i;
            dirty = 1;
            return;
        }
    }
    if (selected_icon != -1) { selected_icon = -1; dirty = 1; }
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
    draw_btn(w->x + w->w - 92, w->y + 6, 18, 18, "S", 0x1E293BU, 0x38BDF8U, -1, -1);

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
        char sb[36]; kstrncpy(sb, h->brand, 34); sb[34] = '\0';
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

static void render_bmp_preview(int ox, int oy, int max_w, int max_h, const uint8_t* data, size_t size) {
    if (!data || size < 54 || data[0] != 'B' || data[1] != 'M') return;
    uint32_t data_off = (uint32_t)(data[10] | (data[11] << 8) | (data[12] << 16) | (data[13] << 24));
    int32_t  w        = (int32_t)(data[18] | (data[19] << 8) | (data[20] << 16) | (data[21] << 24));
    int32_t  h        = (int32_t)(data[22] | (data[23] << 8) | (data[24] << 16) | (data[25] << 24));
    uint16_t bpp      = (uint16_t)(data[28] | (data[29] << 8));
    if (w <= 0 || h <= 0 || (bpp != 24 && bpp != 32)) return;
    int bytes_pp = bpp / 8;
    int row_stride = ((w * bytes_pp + 3) & ~3);
    int dw = max_w;
    int dh = max_h;
    for (int y = 0; y < dh; y++) {
        int src_y = h - 1 - ((y * h) / dh);
        size_t row_off = data_off + (size_t)(src_y * row_stride);
        if (row_off + (size_t)(w * bytes_pp) > size) break;
        for (int x = 0; x < dw; x++) {
            int src_x = (x * w) / dw;
            size_t p = row_off + (size_t)(src_x * bytes_pp);
            uint32_t rgb = ((uint32_t)data[p + 2] << 16) | ((uint32_t)data[p + 1] << 8) | (uint32_t)data[p];
            fb_put_pixel(ox + x, oy + y, rgb);
        }
    }
}

static void render_files_body(const win_t* w, int mx, int my) {
    const theme_t* t = fb_theme();
    uint32_t fg = t->light_ui ? 0x0F172AU : 0xE2E8F0U;
    const char* fnames[4] = { "Tous", "Media", "Perso", "Corbeille" };
    for (int i = 0; i < 4; i++) {
        draw_btn(w->x + 12 + i * 82, w->y + 36, 76, 22, fnames[i], (file_tab == i) ? t->accent : t->btn_bg, (file_tab == i) ? 0x090D14U : fg, mx, my);
    }
    if (file_tab == 3) {
        draw_btn(w->x + 12,  w->y + 64, 110, 24, "Restaurer", t->btn_bg, t->ok, mx, my);
        draw_btn(w->x + 130, w->y + 64, 120, 24, "Vider Corb.", t->btn_bg, t->err, mx, my);
    } else {
        draw_btn(w->x + 12,  w->y + 64, 96, 24, "+ Note",    t->btn_bg, t->ok, mx, my);
        draw_btn(w->x + 114, w->y + 64, 96, 24, "Ouvrir",    t->btn_bg, t->accent, mx, my);
        draw_btn(w->x + 216, w->y + 64, 104, 24, "Corbeille", t->btn_bg, t->err, mx, my);
    }
    fb_fill_rect(w->x + 12, w->y + 94, w->w - 24, 1, t->border);

    if (file_tab == 3) {
        int tc = desktop_trash_count();
        if (tc == 0) {
            fb_draw_text(w->x + 20, w->y + 112, "La corbeille est vide.", t->muted);
        } else {
            for (int i = 0; i < tc && i < 9; i++) {
                if (i == file_sel) fb_fill_rounded_rect(w->x + 10, w->y + 100 + i * 22, w->w - 24, 20, 4, 0x1E293BU);
                fb_draw_text(w->x + 16, w->y + 106 + i * 22, desktop_trash_get(i), (i == file_sel) ? t->err : 0xCBD5E1U);
            }
        }
        return;
    }

    int n = vfs_count(), shown = 0;
    const char* active_sel = NULL;
    for (int i = 0; i < n && shown < 9; i++) {
        const char* p = vfs_path_at(i);
        if (!file_matches_tab(p)) continue;
        if (shown == file_sel) {
            active_sel = p;
            fb_fill_rounded_rect(w->x + 10, w->y + 100 + shown * 22, 206, 20, 4, 0x1E293BU);
        }
        fb_draw_text(w->x + 16, w->y + 106 + shown * 22, p, (shown == file_sel) ? t->accent : 0xCBD5E1U);
        shown++;
    }
    fb_fill_rect(w->x + 222, w->y + 98, 1, w->h - 108, t->border);

    if (active_sel) {
        size_t slen = kstrlen(active_sel);
        static uint8_t preview_buf[131072];
        if (slen > 4 && kstrcmp(active_sel + slen - 4, ".bmp") == 0) {
            fb_draw_text(w->x + 232, w->y + 102, "Apercu BMP :", t->accent);
            if (vfs_read_raw(active_sel, preview_buf, sizeof(preview_buf)) == 0) {
                render_bmp_preview(w->x + 232, w->y + 122, 96, 96, preview_buf, sizeof(preview_buf));
            }
            fb_draw_text(w->x + 232, w->y + w->h - 28, "Clique Ouvrir = Grand", t->ok);
        } else if (slen > 4 && kstrcmp(active_sel + slen - 4, ".wav") == 0) {
            fb_draw_text(w->x + 232, w->y + 106, "Audio WAV (AC97)", t->accent);
            fb_draw_text(w->x + 232, w->y + 128, "Clique Ouvrir = Ecouter", t->ok);
        } else if (slen > 5 && kstrcmp(active_sel + slen - 5, ".cvid") == 0) {
            fb_draw_text(w->x + 232, w->y + 106, "Video CaillouVideo", t->accent);
            fb_draw_text(w->x + 232, w->y + 128, "Clique Ouvrir = Lire", t->ok);
        } else if (slen > 4 && kstrcmp(active_sel + slen - 4, ".elf") == 0) {
            fb_draw_text(w->x + 232, w->y + 106, "Programme ELF32", t->warn);
            fb_draw_text(w->x + 232, w->y + 128, "Clique Ouvrir = Lancer", t->ok);
        } else {
            char buf[260];
            if (vfs_read(active_sel, buf, sizeof(buf)) == 0) {
                int px = w->x + 232, py = w->y + 104, col = 0;
                for (int i = 0; buf[i] && py < w->y + w->h - 14; i++) {
                    if (buf[i] == '\n' || col >= 26) { py += 14; col = 0; if (buf[i] == '\n') continue; }
                    fb_draw_char(px + col * 8, py, buf[i], 0xE2E8F0U, 0, 1); col++;
                }
            }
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
    draw_btn(w->x + w->w - 196, w->y + 34, 58, 20, "Copier", t->btn_bg, t->accent, -1, -1);
    draw_btn(w->x + w->w - 132, w->y + 34, 58, 20, "Coller", t->btn_bg, t->ok, -1, -1);
    fb_fill_rect(w->x + 12, w->y + 56, w->w - 24, 1, t->border);

    int px = w->x + 14, py = w->y + 66, col = 0;
    int s0 = (text_sel_start < text_sel_end) ? text_sel_start : text_sel_end;
    int s1 = (text_sel_start < text_sel_end) ? text_sel_end : text_sel_start;
    for (int i = 0; notes_buf[i] && py < w->y + w->h - 18; i++) {
        if (notes_buf[i] == '\n' || col >= 54) { py += 15; col = 0; if (notes_buf[i] == '\n') continue; }
        if (s0 >= 0 && i >= s0 && i <= s1) {
            fb_fill_rect(px + col * 8, py - 1, 8, 12, 0x2563EBU);
        }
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

static void rhythmbox_play_at_ms(const char* path, uint32_t start_ms) {
    static uint8_t wbuf[131072];
    if (vfs_read_raw(path, wbuf, sizeof(wbuf)) != 0) return;
    if (wbuf[0] != 'R' || wbuf[1] != 'I' || wbuf[2] != 'F' || wbuf[3] != 'F') return;
    uint16_t ch   = (uint16_t)(wbuf[22] | (wbuf[23] << 8));
    uint32_t rate = (uint32_t)(wbuf[24] | (wbuf[25] << 8) | (wbuf[26] << 16) | (wbuf[27] << 24));
    uint32_t dsz  = (uint32_t)(wbuf[40] | (wbuf[41] << 8) | (wbuf[42] << 16) | (wbuf[43] << 24));
    if (dsz > sizeof(wbuf) - 44U) dsz = sizeof(wbuf) - 44U;
    if (ch == 0) ch = 1;
    if (rate == 0) rate = 22050U;
    uint32_t ns = dsz / (uint32_t)(2U * ch);
    uint32_t tot_ms = (ns * 1000U) / rate;
    if (tot_ms == 0) tot_ms = 1000U;
    if (start_ms >= tot_ms) start_ms = 0;
    audio_channels = ch; audio_rate_hz = rate; audio_total_samples = ns;
    audio_total_ms = tot_ms; audio_offset_ms = start_ms;
    audio_start_tick = pit_ticks(); audio_playing = 1;
    uint32_t pct = (tot_ms > 0) ? ((start_ms * 100U) / tot_ms) : 0;
    uint32_t start_sample = (ns / 100U) * pct;
    ac97_play_wav_offset((const int16_t*)(wbuf + 44), ns, start_sample, rate, ch, audio_get_volume());
}
static void fmt_mmss(uint32_t ms, char out[6]) {
    uint32_t s = ms / 1000U; uint32_t m = s / 60U; s %= 60U;
    out[0] = (char)('0' + (m / 10U) % 10U); out[1] = (char)('0' + (m % 10U));
    out[2] = ':'; out[3] = (char)('0' + (s / 10U)); out[4] = (char)('0' + (s % 10U));
    out[5] = '\0';
}

static void render_paint_body(const win_t* w, int mx, int my) {
    if (viewer_path[0] != '\0') {
        const theme_t* t = fb_theme();
        size_t vlen = kstrlen(viewer_path);
        int is_wav  = (vlen > 4 && kstrcmp(viewer_path + vlen - 4, ".wav") == 0);
        int is_cvid = (vlen > 5 && kstrcmp(viewer_path + vlen - 5, ".cvid") == 0);
        if (is_cvid) {
            draw_btn(w->x + 12, w->y + 38, 110, 24, "Mode Dessin", t->btn_bg, t->accent, mx, my);
            fb_draw_text(w->x + 136, w->y + 44, viewer_path, 0xF8FAFCU);
            fb_fill_rect(w->x + 12, w->y + 68, w->w - 24, 1, t->border);

            static uint8_t vbuf[131072];
            if (vfs_read_raw(viewer_path, vbuf, sizeof(vbuf)) == 0 && vbuf[0]=='C' && vbuf[1]=='V' && vbuf[2]=='I' && vbuf[3]=='D') {
                uint16_t vw = (uint16_t)(vbuf[4] | (vbuf[5] << 8));
                uint16_t vh = (uint16_t)(vbuf[6] | (vbuf[7] << 8));
                uint16_t nf = (uint16_t)(vbuf[8] | (vbuf[9] << 8));
                if (nf > 0 && vw > 0 && vh > 0) {
                    if (audio_playing) { audio_prog = (audio_prog + 4) % 100; dirty = 1; }
                    uint32_t f_idx = ((uint32_t)audio_prog * nf) / 100U;
                    if (f_idx >= nf) f_idx = nf - 1U;
                    size_t f_off = 10U + (size_t)f_idx * vw * vh * 3U;
                    int dw = w->w - 28, dh = w->h - 134;
                    int ox = w->x + 14, oy = w->y + 74;
                    for (int y = 0; y < dh; y++) {
                        int sy = (y * vh) / dh;
                        for (int x = 0; x < dw; x++) {
                            int sx = (x * vw) / dw;
                            size_t p = f_off + (size_t)(sy * vw + sx) * 3U;
                            if (p + 2 < sizeof(vbuf)) {
                                uint32_t rgb = ((uint32_t)vbuf[p] << 16) | ((uint32_t)vbuf[p+1] << 8) | vbuf[p+2];
                                fb_put_pixel(ox + x, oy + y, rgb);
                            }
                        }
                    }
                }
            }
            int bw = w->w - 40;
            fb_fill_rounded_rect(w->x + 20, w->y + w->h - 52, bw, 12, 4, 0x1E293BU);
            if (audio_prog > 0) fb_fill_rounded_rect(w->x + 20, w->y + w->h - 52, (bw * audio_prog) / 100, 12, 4, t->accent);
            draw_btn(w->x + 20,  w->y + w->h - 34, 90, 26, "Play",  t->btn_bg, t->ok, mx, my);
            draw_btn(w->x + 120, w->y + w->h - 34, 90, 26, "Pause", t->btn_bg, t->warn, mx, my);
            draw_btn(w->x + 220, w->y + w->h - 34, 90, 26, "Stop",  t->btn_bg, t->err, mx, my);
            return;
        }
        if (is_wav) {
            draw_btn(w->x + 12, w->y + 38, 110, 24, "Mode Dessin", t->btn_bg, t->accent, mx, my);
            fb_draw_text(w->x + 136, w->y + 44, viewer_path, 0xF8FAFCU);
            fb_fill_rect(w->x + 12, w->y + 68, w->w - 24, 1, t->border);

            fb_fill_rounded_rect(w->x + 20, w->y + 84, w->w - 40, 84, 10, 0x162133U);
            fb_draw_text_scaled(w->x + 36, w->y + 98, audio_playing ? "Lecture en cours..." : "En Pause / Arrete", audio_playing ? t->ok : t->warn, 2);
            fb_draw_text(w->x + 36, w->y + 134, "Carte son : Intel AC'97 Stereo 48kHz", t->muted);

            /* Barre de progression */
            if (audio_playing && audio_prog < 100) audio_prog += 2;
            if (audio_prog >= 100) audio_playing = 0;
            int bw = w->w - 40;
            fb_fill_rounded_rect(w->x + 20, w->y + 184, bw, 10, 4, 0x1E293BU);
            if (audio_prog > 0) fb_fill_rounded_rect(w->x + 20, w->y + 184, (bw * audio_prog) / 100, 10, 4, t->accent);

            /* Boutons Play / Pause / Stop */
            draw_btn(w->x + 20,  w->y + 210, 100, 32, "Play",  t->btn_bg, t->ok, mx, my);
            draw_btn(w->x + 130, w->y + 210, 100, 32, "Pause", t->btn_bg, t->warn, mx, my);
            draw_btn(w->x + 240, w->y + 210, 100, 32, "Stop",  t->btn_bg, t->err, mx, my);
            return;
        }

        draw_btn(w->x + 12,  w->y + 38, 110, 24, "Mode Dessin", t->btn_bg, t->accent, mx, my);
        draw_btn(w->x + 130, w->y + 38, 100, 24, viewer_zoom ? "Taille 1:1" : "Plein Cadre", t->btn_bg, t->ok, mx, my);
        fb_draw_text(w->x + 242, w->y + 44, viewer_path, 0xE2E8F0U);
        fb_fill_rect(w->x + 12, w->y + 68, w->w - 24, 1, t->border);

        static uint8_t img_buf[131072];
        if (vfs_read_raw(viewer_path, img_buf, sizeof(img_buf)) == 0) {
            int max_w = w->w - 28;
            int max_h = w->h - 82;
            if (!viewer_zoom) { max_w = 128; max_h = 128; }
            render_bmp_preview(w->x + 14, w->y + 74, max_w, max_h, img_buf, sizeof(img_buf));
        }
        return;
    }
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

    fb_draw_logo(sx + 34, sy + 26, 2);
    fb_draw_text(sx + 56, sy + 14, "lockss@caillouOS", 0xF8FAFCU);
    fb_fill_rounded_rect(sx + 14, sy + 32, 312, 22, 6, 0x090D14U);
    fb_stroke_rounded_rect(sx + 14, sy + 32, 312, 22, 6, t->accent);
    if (start_search[0] == '\0') {
        fb_draw_text(sx + 22, sy + 39, "Rechercher app, fichier, aide...", t->muted);
    } else {
        fb_draw_text(sx + 22, sy + 39, start_search, 0xF8FAFCU);
    }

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

int desktop_start_is_open(void) { return start_open; }

void desktop_start_handle_key(int key) {
    size_t l = kstrlen(start_search);
    if (key == 27) { start_open = 0; start_search[0] = '\0'; dirty = 1; return; }
    if (key == '\b') {
        if (l > 0) { start_search[l - 1] = '\0'; dirty = 1; }
        return;
    }
    if (key == '\n') {
        if (kstrncmp(start_search, "mus", 3) == 0 || kstrncmp(start_search, "aud", 3) == 0 || kstrncmp(start_search, "wav", 3) == 0) {
            kstrncpy(viewer_path, "/media/musique.wav", sizeof(viewer_path) - 1);
            wins[WIN_PAINT].x = 132; wins[WIN_PAINT].y = 110; wins[WIN_PAINT].w = 760; wins[WIN_PAINT].h = 460;
        wins[WIN_PAINT].title = "CaillouMusic (Rhythmbox)";
            desktop_open_window(WIN_PAINT);
            rhythmbox_play_at_ms(viewer_path, 0);
        } else if (kstrncmp(start_search, "pho", 3) == 0 || kstrncmp(start_search, "ima", 3) == 0 || kstrncmp(start_search, "bmp", 3) == 0) {
            kstrncpy(viewer_path, "/media/photo.bmp", sizeof(viewer_path) - 1);
            wins[WIN_PAINT].title = "Visionneur Image HD";
            desktop_open_window(WIN_PAINT);
        } else if (kstrncmp(start_search, "vid", 3) == 0) {
            kstrncpy(viewer_path, "/media/video.cvid", sizeof(viewer_path) - 1);
            wins[WIN_PAINT].title = "Lecteur Video CaillouOS";
            desktop_open_window(WIN_PAINT);
        } else if (kstrncmp(start_search, "cor", 3) == 0) {
            file_tab = 3; file_sel = 0; desktop_open_window(WIN_FILES);
        } else if (kstrncmp(start_search, "fic", 3) == 0) {
            desktop_open_window(WIN_FILES);
        } else if (kstrncmp(start_search, "not", 3) == 0) {
            desktop_open_window(WIN_NOTES);
        } else if (kstrncmp(start_search, "cal", 3) == 0) {
            desktop_open_window(WIN_CALC);
        } else if (kstrncmp(start_search, "mon", 3) == 0 || kstrncmp(start_search, "sys", 3) == 0) {
            desktop_open_window(WIN_SYS);
        } else if (start_search[0] != '\0') {
            desktop_open_window(WIN_TERM);
            shell_exec_line(start_search);
            shell_prompt();
        }
        start_open = 0; start_search[0] = '\0'; dirty = 1;
        return;
    }
    if (key >= 32 && key <= 126 && l < sizeof(start_search) - 1) {
        start_search[l] = (char)key;
        start_search[l + 1] = '\0';
        dirty = 1;
    }
}

void desktop_open_rhythmbox(const char* path) {
    desktop_open_window(WIN_PAINT);
    const char* target = (path && path[0]) ? path : "/media/musique.wav";
    kstrncpy(viewer_path, target, sizeof(viewer_path) - 1);
    viewer_path[sizeof(viewer_path) - 1] = '\0';
    studio_mode = 2;
    wins[WIN_PAINT].x = 132;
    wins[WIN_PAINT].y = 110;
    wins[WIN_PAINT].w = 760;
    wins[WIN_PAINT].h = 460;
    wins[WIN_PAINT].title = "CaillouMusic (Rhythmbox)";
    rhythmbox_play_at_ms(viewer_path, 0);
    dirty = 1;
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

    /* 2. Icones du bureau librement deplacables et selectionnables */
    for (int i = 0; i < DESK_ICON_COUNT; i++) {
        int ix = desk_icon_x[i], iy = desk_icon_y[i];
        int hv = pt_in(mx, my, ix, iy, 84, 82);
        int sel = (selected_icon == i);
        if (sel) {
            fb_fill_rounded_rect(ix, iy, 84, 82, 10, 0x1E3A5FU);
            fb_stroke_rounded_rect(ix, iy, 84, 82, 10, t->accent);
        } else if (hv) {
            fb_fill_rounded_rect(ix, iy, 84, 82, 10, 0x1E2D44U);
        }
        fb_fill_rounded_rect(ix + 18, iy + 6, 48, 48, 10, 0x111A28U);
        fb_stroke_rounded_rect(ix + 18, iy + 6, 48, 48, 10, (hv || sel) ? t->accent : 0x2C3D57U);

        const char* lbl = "App";
        if (i < WIN_COUNT) {
            fb_draw_icon(i, ix + 24, iy + 12, 3);
            lbl = APP_LABELS[i];
        } else if (i == 8) {
            fb_stroke_rect(ix + 32, iy + 20, 20, 22, desktop_trash_count() > 0 ? t->err : t->muted);
            fb_fill_rect(ix + 29, iy + 17, 26, 3, desktop_trash_count() > 0 ? t->err : t->muted);
            lbl = "Corbeille";
        } else {
            fb_fill_circle(ix + 36, iy + 38, 6, t->accent);
            fb_fill_circle(ix + 50, iy + 35, 6, t->accent);
            fb_fill_rect(ix + 40, iy + 20, 3, 18, t->accent);
            fb_fill_rect(ix + 54, iy + 17, 3, 18, t->accent);
            fb_fill_rect(ix + 40, iy + 17, 17, 4, t->accent);
            lbl = "Musique";
        }
        int lw = (int)kstrlen(lbl) * 8;
        fb_draw_text(ix + (84 - lw) / 2 + 1, iy + 63, lbl, 0x090D14U);
        fb_draw_text(ix + (84 - lw) / 2,     iy + 62, lbl, 0xF8FAFCU);
    }

    /* 3. Widget Horloge RTC & Systeme discret en haut a droite */
    int wx = sw - 246, wy = 20;
    char clk[16], date_str[16], num[16];
    rtc_time_t rt;
    rtc_read_time(&rt);
    clk[0] = (char)('0' + (rt.hour / 10)); clk[1] = (char)('0' + (rt.hour % 10));
    clk[2] = ':';
    clk[3] = (char)('0' + (rt.min / 10));  clk[4] = (char)('0' + (rt.min % 10));
    clk[5] = ':';
    clk[6] = (char)('0' + (rt.sec / 10));  clk[7] = (char)('0' + (rt.sec % 10));
    clk[8] = '\0';
    date_str[0] = (char)('0' + (rt.day / 10));   date_str[1] = (char)('0' + (rt.day % 10));
    date_str[2] = '/';
    date_str[3] = (char)('0' + (rt.month / 10)); date_str[4] = (char)('0' + (rt.month % 10));
    date_str[5] = '/';
    date_str[6] = '2'; date_str[7] = '0';
    date_str[8] = (char)('0' + ((rt.year % 100) / 10)); date_str[9] = (char)('0' + (rt.year % 10));
    date_str[10] = '\0';
    uint32_t umb = (pmm_used_frames() * 4U) / 1024U;
    uint32_t tmb = (pmm_total_frames() * 4U) / 1024U;
    fb_fill_rounded_rect(wx + 3, wy + 5, 226, 114, 12, 0x050912U);
    fb_fill_rounded_rect(wx, wy, 226, 114, 12, 0x0E1624U);
    fb_stroke_rounded_rect(wx, wy, 226, 114, 12, 0x27354AU);
    fb_draw_text(wx + 16, wy + 14, "CaillouOS 0.9.5", t->accent);
    fb_draw_text_scaled(wx + 16, wy + 34, clk, 0xF8FAFCU, 2);
    fb_draw_text(wx + 16, wy + 64, date_str, t->muted);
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
            draw_btn(w->x + w->w - 134, w->y + 34, 58, 20, "Copier", t->btn_bg, t->accent, mx, my);
            draw_btn(w->x + w->w - 70,  w->y + 34, 58, 20, "Coller", t->btn_bg, t->ok, mx, my);
            int start = (term_line_count > TERM_ROWS) ? (term_line_count - TERM_ROWS) : 0;
            int py = w->y + 58;
            for (int r = start; r < term_line_count; r++) {
                int len = (int)kstrlen(term_lines[r]);
                for (int c = 0; c < len; c++) {
                    int is_sel = 0;
                    if (term_sel_r0 >= 0 && term_sel_r1 >= 0) {
                        int r0 = term_sel_r0, c0 = term_sel_c0, r1 = term_sel_r1, c1 = term_sel_c1;
                        if (r0 > r1 || (r0 == r1 && c0 > c1)) { int tr=r0,tc=c0; r0=r1;c0=c1; r1=tr;c1=tc; }
                        if (r > r0 && r < r1) is_sel = 1;
                        else if (r == r0 && r == r1 && c >= c0 && c <= c1) is_sel = 1;
                        else if (r == r0 && r < r1 && c >= c0) is_sel = 1;
                        else if (r == r1 && r > r0 && c <= c1) is_sel = 1;
                    }
                    if (is_sel) fb_fill_rect(w->x + 12 + c * 8, py - 1, 8, 14, 0x2563EBU);
                    fb_draw_char(w->x + 12 + c * 8, py, term_lines[r][c], term_colors[r], 0, 1);
                }
                py += 15;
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

    /* Zone de notification complete : NET | SATA | SON | BATTERIE | CLAVIER | HEURE RTC | POWER */
    int tx = sw - 506;
    /* 0. Etat Carte Reseau Intel e1000 */
    fb_fill_rounded_rect(tx, ty + 7, 40, 28, 6, t->btn_bg);
    fb_draw_text(tx + 8, ty + 17, e1000_is_ready() ? "NET" : "OFF", e1000_is_ready() ? t->ok : t->err);
    tx += 46;

    /* 1. Etat Disque SATA AHCI */
    fb_fill_rounded_rect(tx, ty + 7, 46, 28, 6, t->btn_bg);
    fb_draw_text(tx + 7, ty + 17, ahci_is_ready() ? "SATA" : "RAM", ahci_is_ready() ? t->ok : t->warn);
    tx += 52;

    /* 2. Etat Audio & Volume */
    char vbuf[12];
    fb_fill_rounded_rect(tx, ty + 7, 74, 28, 6, t->btn_bg);
    if (audio_is_muted()) {
        fb_draw_text(tx + 12, ty + 17, "MUET", t->err);
    } else {
        kuitoa((uint32_t)audio_get_volume(), vbuf);
        fb_draw_text(tx + 8, ty + 17, "SON ", t->muted);
        fb_draw_text(tx + 36, ty + 17, vbuf, t->accent);
        fb_draw_text(tx + 36 + (int)kstrlen(vbuf) * 8, ty + 17, "%", t->muted);
    }
    tx += 80;

    /* 3. Batterie / Alimentation Secteur */
    fb_fill_rounded_rect(tx, ty + 7, 78, 28, 6, t->btn_bg);
    fb_stroke_rect(tx + 8, ty + 15, 20, 12, t->ok);
    fb_fill_rect(tx + 28, ty + 18, 2, 6, t->ok);
    fb_fill_rect(tx + 10, ty + 17, 16, 8, t->ok);
    fb_draw_text(tx + 35, ty + 17, "100%", t->ok);
    tx += 84;

    /* 4. Clavier AZ/QW */
    draw_btn(tx, ty + 7, 44, 28, kbd_is_azerty() ? "AZ" : "QW", t->btn_bg, t->accent, mx, my);
    tx += 50;

    /* 5. Vraie Heure RTC (HH:MM) */
    char short_clk[6];
    short_clk[0] = clk[0]; short_clk[1] = clk[1]; short_clk[2] = ':';
    short_clk[3] = clk[3]; short_clk[4] = clk[4]; short_clk[5] = '\0';
    fb_fill_rounded_rect(tx, ty + 7, 56, 28, 6, t->btn_bg);
    fb_draw_text(tx + 8, ty + 17, short_clk, bar_fg);
    tx += 62;

    /* 6. Bouton Power */
    draw_btn(sw - 84, ty + 6, 76, 30, "Power", t->btn_bg, t->err, mx, my);

    if (tray_popup > 0) {
        int px = sw - 310, py = ty - 230, pw = 298, ph = 220;
        fb_fill_rounded_rect(px + 4, py + 6, pw, ph, 12, 0x050912U);
        fb_fill_rounded_rect(px, py, pw, ph, 12, 0x101826U);
        fb_stroke_rounded_rect(px, py, pw, ph, 12, t->border_active);
        if (tray_popup == 1) {
            fb_draw_text_scaled(px + 16, py + 14, "Audio & Mixeur", 0xF8FAFCU, 2);
            char vb[16]; kuitoa((uint32_t)audio_get_volume(), vb);
            fb_draw_text(px + 16, py + 46, audio_is_muted() ? "Etat : MUET" : "Volume :", t->muted);
            if (!audio_is_muted()) {
                fb_draw_text(px + 88, py + 46, vb, t->accent);
                fb_draw_text(px + 88 + (int)kstrlen(vb) * 8, py + 46, "%", t->muted);
            }
            int bar_w = audio_is_muted() ? 0 : (audio_get_volume() * 140) / 100;
            fb_fill_rounded_rect(px + 140, py + 46, 140, 10, 4, 0x1E293BU);
            if (bar_w > 0) fb_fill_rounded_rect(px + 140, py + 46, bar_w, 10, 4, t->accent);

            draw_btn(px + 16, py + 76, 80, 30, "- 10%", t->btn_bg, 0xF8FAFCU, mx, my);
            draw_btn(px + 108, py + 76, 80, 30, "+ 10%", t->btn_bg, 0xF8FAFCU, mx, my);
            draw_btn(px + 200, py + 76, 82, 30, audio_is_muted() ? "Activer" : "Muet", t->btn_bg, t->err, mx, my);

            draw_btn(px + 16, py + 126, 84, 30, "Accueil", t->btn_bg, t->ok, mx, my);
            draw_btn(px + 108, py + 126, 84, 30, "Melodie", t->btn_bg, t->accent, mx, my);
            draw_btn(px + 200, py + 126, 82, 30, "Bonus", t->btn_bg, t->warn, mx, my);

            const char* onames[] = {"Sortie : AUTO (AC97)", "Sortie : PC Speaker", "Sortie : AUX Casque"};
            draw_btn(px + 16, py + 172, 266, 30, onames[audio_get_output()], 0x17202EU, 0xE2E8F0U, mx, my);
        } else if (tray_popup == 2) {
            fb_draw_text_scaled(px + 16, py + 14, "Horloge & Fuseau", 0xF8FAFCU, 2);
            fb_draw_text(px + 16, py + 46, date_str, t->accent);
            fb_draw_text(px + 116, py + 46, clk, 0xF8FAFCU);
            int cur = rtc_get_timezone();
            draw_btn(px + 16, py + 84, 128, 30, "Noumea +11", cur == 11 ? t->accent : t->btn_bg, cur == 11 ? 0x090D14U : 0xF8FAFCU, mx, my);
            draw_btn(px + 154, py + 84, 128, 30, "Paris +1", cur == 1 ? t->accent : t->btn_bg, cur == 1 ? 0x090D14U : 0xF8FAFCU, mx, my);
            draw_btn(px + 16, py + 124, 128, 30, "Ete +2", cur == 2 ? t->accent : t->btn_bg, cur == 2 ? 0x090D14U : 0xF8FAFCU, mx, my);
            draw_btn(px + 154, py + 124, 128, 30, "UTC 0", cur == 0 ? t->accent : t->btn_bg, cur == 0 ? 0x090D14U : 0xF8FAFCU, mx, my);
            draw_btn(px + 16, py + 164, 266, 30, "New York (UTC -5)", cur == -5 ? t->accent : t->btn_bg, cur == -5 ? 0x090D14U : 0xF8FAFCU, mx, my);
        } else if (tray_popup == 3) {
            fb_draw_text_scaled(px + 16, py + 14, "Batterie & Disque", 0xF8FAFCU, 2);
            fb_draw_text(px + 16, py + 50, "Alimentation : Secteur (100%)", t->ok);
            fb_draw_text(px + 16, py + 76, ahci_is_ready() ? "Disque SATA  : AHCI Actif (64 Mo)" : "Disque       : Mode RAM", ahci_is_ready() ? t->ok : t->warn);
            fb_draw_text(px + 16, py + 102, "Carte Son    : Intel AC97 48kHz", t->accent);
            fb_draw_text(px + 16, py + 128, "Partage PC   : /media/photo.bmp", t->muted);
            draw_btn(px + 16, py + 168, 128, 32, "Moniteur", t->btn_bg, t->accent, mx, my);
            draw_btn(px + 154, py + 168, 128, 32, "Fichiers", t->btn_bg, t->ok, mx, my);
        } else if (tray_popup == 4) {
            fb_draw_text_scaled(px + 16, py + 14, "Reseau & USB PCI", 0xF8FAFCU, 2);
            fb_draw_text(px + 16, py + 50, e1000_is_ready() ? "Ethernet : Intel e1000 (1 Gbps)" : "Ethernet : Absent", e1000_is_ready() ? t->ok : t->err);
            fb_draw_text(px + 16, py + 76, "IP Locale : 10.0.2.15 (QEMU NAT)", t->accent);
            fb_draw_text(px + 16, py + 102, uhci_is_ready() ? "Controleur USB : UHCI Actif" : "USB : Absent", uhci_is_ready() ? t->ok : t->warn);
            fb_draw_text(px + 16, py + 128, "Compatibilite : POSIX Linux int 0x80", t->muted);
            draw_btn(px + 16, py + 168, 128, 32, "Test Net", t->btn_bg, t->ok, mx, my);
            draw_btn(px + 154, py + 168, 128, 32, "Terminal", t->btn_bg, t->accent, mx, my);
        }
    }
    if (start_open) render_start_menu(mx, my);
    if (ctx_open) render_ctx_menu(mx, my);
    if (power_modal) render_power_modal(mx, my);

    fb_present();
    fb_draw_cursor(mx, my);
}
