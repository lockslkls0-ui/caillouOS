#ifndef CAILLOU_TYPES_H
#define CAILLOU_TYPES_H

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t ds;
    uint32_t edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags;
} __attribute__((packed)) regs_t;

/* Port I/O helpers (8-bit et 32-bit PCI) */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline void outl(uint16_t port, uint32_t val) {
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint32_t inl(uint16_t port) {
    uint32_t ret;
    __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void io_wait(void) { outb(0x80, 0); }

/* kernel/kstring.c */
size_t kstrlen(const char* s);
int    kstrcmp(const char* a, const char* b);
int    kstrncmp(const char* a, const char* b, size_t n);
char*  kstrncpy(char* dst, const char* src, size_t n);
char*  kstrncat(char* dst, const char* src, size_t max_len);
void*  kmemcpy(void* dst, const void* src, size_t n);
void*  kmemset(void* dst, int val, size_t n);
void   kuitoa(uint32_t val, char* buf);
void   kuitoa_hex(uint32_t val, char* buf);
void   kuitoa_hex16(uint16_t val, char* buf);
int    katoi(const char* s);

/* arch/x86 */
void gdt_init(void);
void idt_init(void);
void idt_set_gate(uint8_t num, uint32_t handler, uint16_t sel, uint8_t flags);
typedef void (*isr_callback_t)(regs_t* r);
void irq_register_handler(uint8_t irq, isr_callback_t cb);

/* drivers/hw.c (CPUID reel + probes materiels) */
typedef struct {
    char vendor[16];
    char brand[52];
    int  ata_primary_present;
    int  com1_present;
    int  ps2_mouse_ok;
    int  has_gpu_pci;
    int  has_nic_pci;
    int  has_usb_pci;
    int  has_audio_pci;
    int  has_storage_pci;
} hw_info_t;

void             hw_probe(void);
const hw_info_t* hw_info(void);
void             hw_set_mouse_ok(int ok);

/* drivers/serial.c & pit.c */
void     serial_init(void);
void     serial_putc(char c);
void     serial_puts(const char* s);
void     pit_init(uint32_t hz);
uint32_t pit_ticks(void);
uint32_t pit_uptime_sec(void);
void     pit_sleep_ticks(uint32_t ticks);

/* drivers/keyboard.c */
void kbd_init(void);
int  kbd_pop_event(void); /* ASCII >0, ou codes speciaux negatifs */
void kbd_set_azerty(int azerty);
int  kbd_is_azerty(void);

#define KEY_UP    (-1)
#define KEY_DOWN  (-2)
#define KEY_TAB   ('\t')

/* drivers/mouse.c */
typedef struct {
    int x, y;
    int left_down, right_down;
    int left_pressed, left_released;
    int right_pressed, right_released;
    int moved;
} mouse_state_t;

int  mouse_init(int screen_w, int screen_h);
void mouse_poll_events(mouse_state_t* out);
int  mouse_x(void);
int  mouse_y(void);

/* drivers/pci.c */
typedef struct {
    uint8_t  bus, slot, func;
    uint16_t vendor_id, device_id;
    uint8_t  class_code, subclass, prog_if;
    uint32_t bar[6];
} pci_dev_t;

void             pci_scan(void);
int              pci_count(void);
const pci_dev_t* pci_get(int idx);
const pci_dev_t* pci_find_device(uint8_t class_code, uint8_t subclass);
void             pci_enable_bus_master(const pci_dev_t* dev);
const char*      pci_class_name(uint8_t class_code, uint8_t subclass);

/* drivers/ahci.c */
int ahci_init(void);
int ahci_is_ready(void);
int ahci_read_sector(uint32_t lba, uint8_t buf[512]);
int ahci_write_sector(uint32_t lba, const uint8_t buf[512]);

/* drivers/fb.c */
typedef struct {
    uint32_t addr, pitch, width, height;
    uint8_t  bpp, is_rgb;
} fb_info_t;

typedef struct {
    const char* name;
    uint32_t bg_top, bg_bot;
    uint32_t bar, win_bg, win_hdr, win_hdr_active;
    uint32_t border, border_active;
    uint32_t text, muted, accent, ok, warn, err;
    uint32_t btn_bg, btn_hover;
    int      light_ui;
} theme_t;

void           fb_init(const fb_info_t* info);
int            fb_is_graphic(void);
uint32_t       fb_width(void);
uint32_t       fb_height(void);
void           fb_set_theme(int id);
int            fb_get_theme_id(void);
const theme_t* fb_theme(void);
void fb_set_wallpaper(int id);
int  fb_get_wallpaper(void);
void fb_invalidate_wallpaper(void);
void fb_blit_wallpaper(int taskbar_h);

void fb_put_pixel(int x, int y, uint32_t rgb);
void fb_blit_row(int x, int y, const uint32_t* src, int count);
void fb_fill_rect(int x, int y, int w, int h, uint32_t rgb);
void fb_stroke_rect(int x, int y, int w, int h, uint32_t rgb);
void fb_fill_rounded_rect(int x, int y, int w, int h, int r, uint32_t rgb);
void fb_stroke_rounded_rect(int x, int y, int w, int h, int r, uint32_t rgb);
void fb_fill_circle(int cx, int cy, int r, uint32_t rgb);
void fb_fill_gradient(int x, int y, int w, int h, uint32_t c_top, uint32_t c_bot);
void fb_draw_char(int px, int py, char c, uint32_t fg, uint32_t bg, int transparent);
void fb_draw_char_scaled(int px, int py, char c, uint32_t fg, int scale);
void fb_draw_text(int px, int py, const char* s, uint32_t fg);
void fb_draw_text_scaled(int px, int py, const char* s, uint32_t fg, int scale);
void fb_draw_logo(int cx, int cy, int scale);
void fb_draw_icon(int icon_id, int x, int y, int scale);
void fb_draw_cursor(int mx, int my);
void fb_move_cursor_fast(int mx, int my);
void fb_present_rect(int x, int y, int w, int h);
void fb_present(void);

/* Sortie texte universelle */
void kputc(char c);
void kputs(const char* s);
void kset_color(uint32_t rgb, uint8_t vga_attr);
void kput_u32(uint32_t v);
void kput_hex(uint32_t v);

/* mm */
void     pmm_init(uint32_t total_kb, uint32_t kernel_end_addr);
uint32_t pmm_alloc_frame(void);
void     pmm_free_frame(uint32_t phys_addr);
uint32_t pmm_used_frames(void);
uint32_t pmm_total_frames(void);
void     paging_init(uint32_t fb_phys_addr, uint32_t fb_size_bytes);
void     paging_map_mmio(uint32_t phys_addr);
void     heap_init(void);
void*    kmalloc(size_t size);
void     kfree(void* ptr);
size_t   heap_used_bytes(void);

/* fs */
void        vfs_init(void);
int         vfs_read(const char* path, char* out, size_t max_len);
int         vfs_read_raw(const char* path, uint8_t* out, size_t max_len);
int         vfs_write_raw(const char* path, const uint8_t* data, size_t len);
int         vfs_write(const char* path, const char* content);
int         vfs_delete(const char* path);
int         vfs_count(void);
const char* vfs_path_at(int idx);
void        vfs_list(const char* dir);

/* kernel/desktop.c */
#define WIN_TERM   0
#define WIN_PANEL  1
#define WIN_FILES  2
#define WIN_NOTES  3
#define WIN_SYS    4
#define WIN_CALC   5
#define WIN_PAINT  6
#define WIN_ABOUT  7
#define WIN_COUNT  8

#define MODE_LOGIN   0
#define MODE_DESKTOP 1
#define MODE_SLEEP   2

void desktop_init(void);
void desktop_play_splash(void);
void desktop_show_login(void);
void desktop_enter_desktop(void);
void desktop_enter_sleep(void);
int  desktop_mode(void);
void desktop_term_putc(char c);
void desktop_term_clear(void);
void desktop_term_set_color(uint32_t rgb);
void desktop_mark_dirty(void);
void desktop_sample_metrics(void);
void desktop_tick_ui(void);
void desktop_render(void);
void desktop_open_rhythmbox(const char* path);
int desktop_start_is_open(void);
void desktop_start_handle_key(int key);
void desktop_open_window(int id);
void desktop_set_panel_tab(int tab);
void desktop_load_note(const char* path);
void desktop_notes_handle_key(int key);
void desktop_calc_handle_key(int key);
void desktop_open_power_modal(int show);
void desktop_toggle_start_menu(void);
void desktop_close_popups(void);
int  desktop_active_window(void);
int  desktop_has_modal(void);

/* net/net.c, fs/fat32.c, kernel/sched.c */
int  net_ping(const char* ip_str);
int  fat32_inspect_lba(uint32_t start_lba);
void sched_init(void);
int  sched_spawn_bg(const char* name);
void sched_print_ps(void);

/* drivers/e1000.c & drivers/uhci.c */
int  e1000_init(void);
int  e1000_is_ready(void);
const uint8_t* e1000_mac(void);
int  e1000_send_packet(const void* data, uint16_t len);
int  uhci_init(void);
int  uhci_is_ready(void);
int  uhci_connected_devs(void);

/* drivers/ac97.c & drivers/rtc.c */
int  ac97_init(void);
int  ac97_is_ready(void);
void ac97_set_hw_volume(int vol_percent);
void ac97_play_chord(const uint32_t* freqs, int count, uint32_t duration_ms, int vol_percent);
void ac97_play_raw_pcm(const int16_t* samples, uint32_t num_samples, int channels, int vol_percent);
void ac97_stop(void);
void ac97_play_wav_offset(const int16_t* samples, uint32_t total_samples, uint32_t start_sample, uint32_t rate, int channels, int vol_percent);

typedef struct {
    uint8_t sec, min, hour, day, month;
    uint16_t year;
} rtc_time_t;
void rtc_read_time(rtc_time_t* out);
void rtc_set_timezone(int offset_hours);
int  rtc_get_timezone(void);
int  media_play_wav_mem(const uint8_t* data, size_t size);
int  media_view_bmp_mem(const uint8_t* data, size_t size);

/* drivers/pcspeaker.c & kernel/elf.c */
void audio_set_volume(int vol);
int  audio_get_volume(void);
void audio_set_mute(int mute);
int  audio_is_muted(void);
void audio_set_output(int out);
int  audio_get_output(void);
void audio_play_sfx(const char* name);
void pcspeaker_tone(uint32_t freq_hz, uint32_t duration_ticks);
int  elf_exec_buffer(const uint8_t* data, size_t size);

/* kernel/shell.c & main.c */
void shell_init(void);
void shell_exec_line(const char* line);
void shell_handle_key(int key);
void shell_prompt(void);
const char* shell_input_buf(void);
void kpanic(const char* reason, regs_t* r);
void power_shutdown(void);
void power_reboot(void);

#endif
