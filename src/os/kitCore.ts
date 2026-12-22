export interface BareMetalFile {
  name: string;
  lang: string;
  group: string;
  summary: string;
  content: string;
}

export const KIT_CORE_FILES: BareMetalFile[] = [
  {
    name: "include/types.h",
    lang: "c",
    group: "include",
    summary: "Types freestanding, CPUID, I/O 8/16/32-bit, API graphique et bureau CaillouOS 0.9",
    content: `#ifndef CAILLOU_TYPES_H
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
#define KEY_TAB   ('\\t')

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
    uint8_t  class_code, subclass;
} pci_dev_t;

void             pci_scan(void);
int              pci_count(void);
const pci_dev_t* pci_get(int idx);
const char*      pci_class_name(uint8_t class_code, uint8_t subclass);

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
void     heap_init(void);
void*    kmalloc(size_t size);
void     kfree(void* ptr);
size_t   heap_used_bytes(void);

/* fs */
void        vfs_init(void);
int         vfs_read(const char* path, char* out, size_t max_len);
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
`,
  },
  {
    name: "arch/x86/boot.s",
    lang: "asm",
    group: "arch/x86",
    summary: "Multiboot2 + Framebuffer 1024×768×32 + pile noyau 32 Ko",
    content: `; arch/x86/boot.s — Point d'entree Multiboot2 32-bit pour CaillouOS 0.9
BITS 32

section .multiboot_header
align 8
header_start:
    dd 0xE85250D6
    dd 0
    dd header_end - header_start
    dd 0x100000000 - (0xE85250D6 + 0 + (header_end - header_start))

    ; Tag 5 : demande un Framebuffer lineaire RGB 1024x768x32
    align 8
    dw 5
    dw 0
    dd 20
    dd 1024
    dd 768
    dd 32

    ; Tag 0 : fin obligatoire
    align 8
    dw 0
    dw 0
    dd 8
header_end:

section .bss
align 16
stack_bottom:
    resb 32768
stack_top:

section .text
global _start
extern kmain

_start:
    cli
    mov esp, stack_top
    push ebx
    push eax
    call kmain
.hang:
    cli
    hlt
    jmp .hang

section .note.GNU-stack noalloc noexec nowrite progbits
`,
  },
  {
    name: "arch/x86/isr.s",
    lang: "asm",
    group: "arch/x86",
    summary: "Stubs ASM ISR (0–31), IRQ PIC (32–47), INT 0x80 et pile non exécutable",
    content: `; arch/x86/isr.s — Stubs d'interruptions propres avec pusha / iret
BITS 32

section .text
extern isr_handler
extern irq_handler

%macro ISR_NOERR 1
global isr%1
isr%1:
    push dword 0
    push dword %1
    jmp isr_common
%endmacro

%macro ISR_ERR 1
global isr%1
isr%1:
    push dword %1
    jmp isr_common
%endmacro

%macro IRQ_STUB 2
global irq%1
irq%1:
    push dword 0
    push dword %2
    jmp irq_common
%endmacro

ISR_NOERR 0
ISR_NOERR 1
ISR_NOERR 2
ISR_NOERR 3
ISR_NOERR 4
ISR_NOERR 5
ISR_NOERR 6
ISR_NOERR 7
ISR_ERR   8
ISR_NOERR 9
ISR_ERR   10
ISR_ERR   11
ISR_ERR   12
ISR_ERR   13
ISR_ERR   14
ISR_NOERR 15
ISR_NOERR 16
ISR_ERR   17
ISR_NOERR 18
ISR_NOERR 19
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31
ISR_NOERR 128

IRQ_STUB 0, 32
IRQ_STUB 1, 33
IRQ_STUB 2, 34
IRQ_STUB 3, 35
IRQ_STUB 4, 36
IRQ_STUB 5, 37
IRQ_STUB 6, 38
IRQ_STUB 7, 39
IRQ_STUB 8, 40
IRQ_STUB 9, 41
IRQ_STUB 10, 42
IRQ_STUB 11, 43
IRQ_STUB 12, 44
IRQ_STUB 13, 45
IRQ_STUB 14, 46
IRQ_STUB 15, 47

isr_common:
    pusha
    mov ax, ds
    push eax
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    push esp
    call isr_handler
    add esp, 4
    pop eax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    popa
    add esp, 8
    iret

irq_common:
    pusha
    mov ax, ds
    push eax
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    push esp
    call irq_handler
    add esp, 4
    pop eax
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    popa
    add esp, 8
    iret

section .note.GNU-stack noalloc noexec nowrite progbits
`,
  },
  {
    name: "arch/x86/gdt.c",
    lang: "c",
    group: "arch/x86",
    summary: "Table GDT (Ring 0 / Ring 3) avec rechargement far-jump CS/DS/SS",
    content: `/* arch/x86/gdt.c — Isolation Ring 0 / Ring 3 */
#include "types.h"

struct __attribute__((packed)) gdt_entry {
    uint16_t limit_low, base_low;
    uint8_t  base_mid, access, granularity, base_high;
};
struct __attribute__((packed)) gdt_ptr { uint16_t limit; uint32_t base; };

static struct gdt_entry gdt[5];
static struct gdt_ptr   gdtp;

static void gdt_set_gate(int i, uint32_t base, uint32_t limit, uint8_t access, uint8_t gran) {
    gdt[i].base_low    = (uint16_t)(base & 0xFFFFU);
    gdt[i].base_mid    = (uint8_t)((base >> 16) & 0xFFU);
    gdt[i].base_high   = (uint8_t)((base >> 24) & 0xFFU);
    gdt[i].limit_low   = (uint16_t)(limit & 0xFFFFU);
    gdt[i].granularity = (uint8_t)(((limit >> 16) & 0x0FU) | (gran & 0xF0U));
    gdt[i].access      = access;
}

void gdt_init(void) {
    gdtp.limit = (uint16_t)(sizeof(gdt) - 1);
    gdtp.base  = (uint32_t)&gdt;
    gdt_set_gate(0, 0, 0, 0, 0);
    gdt_set_gate(1, 0, 0xFFFFFFFFU, 0x9AU, 0xCFU);
    gdt_set_gate(2, 0, 0xFFFFFFFFU, 0x92U, 0xCFU);
    gdt_set_gate(3, 0, 0xFFFFFFFFU, 0xFAU, 0xCFU);
    gdt_set_gate(4, 0, 0xFFFFFFFFU, 0xF2U, 0xCFU);
    __asm__ volatile (
        "lgdt %0\\n\\t"
        "mov $0x10, %%ax\\n\\t"
        "mov %%ax, %%ds\\n\\t"
        "mov %%ax, %%es\\n\\t"
        "mov %%ax, %%fs\\n\\t"
        "mov %%ax, %%gs\\n\\t"
        "mov %%ax, %%ss\\n\\t"
        "ljmp $0x08, $1f\\n\\t"
        "1:\\n\\t"
        : : "m"(gdtp) : "eax", "memory"
    );
}
`,
  },
  {
    name: "arch/x86/idt.c",
    lang: "c",
    group: "arch/x86",
    summary: "IDT 256 entrées + PIC 8259A remappé (IRQ0, IRQ1, IRQ2 cascade, IRQ12 souris)",
    content: `/* arch/x86/idt.c — Interrupt Descriptor Table + PIC 8259A */
#include "types.h"

struct __attribute__((packed)) idt_entry {
    uint16_t offset_low, selector;
    uint8_t  zero, type_attr;
    uint16_t offset_high;
};
struct __attribute__((packed)) idt_ptr { uint16_t limit; uint32_t base; };

static struct idt_entry idt[256];
static struct idt_ptr   idtp;
static isr_callback_t   irq_handlers[16];

extern void isr0(void);  extern void isr1(void);  extern void isr2(void);  extern void isr3(void);
extern void isr4(void);  extern void isr5(void);  extern void isr6(void);  extern void isr7(void);
extern void isr8(void);  extern void isr9(void);  extern void isr10(void); extern void isr11(void);
extern void isr12(void); extern void isr13(void); extern void isr14(void); extern void isr15(void);
extern void isr16(void); extern void isr17(void); extern void isr18(void); extern void isr19(void);
extern void isr20(void); extern void isr21(void); extern void isr22(void); extern void isr23(void);
extern void isr24(void); extern void isr25(void); extern void isr26(void); extern void isr27(void);
extern void isr28(void); extern void isr29(void); extern void isr30(void); extern void isr31(void);
extern void isr128(void);
extern void irq0(void);  extern void irq1(void);  extern void irq2(void);  extern void irq3(void);
extern void irq4(void);  extern void irq5(void);  extern void irq6(void);  extern void irq7(void);
extern void irq8(void);  extern void irq9(void);  extern void irq10(void); extern void irq11(void);
extern void irq12(void); extern void irq13(void); extern void irq14(void); extern void irq15(void);

static const char* exc_names[32] = {
    "Division par zero (#DE)","Debug (#DB)","NMI","Breakpoint (#BP)","Overflow (#OF)",
    "Bound Range (#BR)","Opcode invalide (#UD)","FPU absente (#NM)","Double Fault (#DF)",
    "Coprocessor","TSS invalide (#TS)","Segment absent (#NP)","Stack Fault (#SS)",
    "General Protection (#GP)","Page Fault (#PF)","Reserve","x87 FP (#MF)",
    "Alignment (#AC)","Machine Check (#MC)","SIMD (#XM)","Virt (#VE)","Control (#CP)",
    "Reserve","Reserve","Reserve","Reserve","Reserve","Reserve","HV","VC","SX","Reserve"
};

void idt_set_gate(uint8_t num, uint32_t handler, uint16_t sel, uint8_t flags) {
    idt[num].offset_low  = (uint16_t)(handler & 0xFFFFU);
    idt[num].selector    = sel;
    idt[num].zero        = 0;
    idt[num].type_attr   = flags;
    idt[num].offset_high = (uint16_t)((handler >> 16) & 0xFFFFU);
}

static void pic_remap(void) {
    outb(0x20, 0x11); io_wait(); outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait(); outb(0xA1, 0x28); io_wait();
    outb(0x21, 0x04); io_wait(); outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait(); outb(0xA1, 0x01); io_wait();
    outb(0x21, 0xF8); /* IRQ0, IRQ1, IRQ2 cascade */
    outb(0xA1, 0xEF); /* IRQ12 souris PS/2 */
}

void irq_register_handler(uint8_t irq, isr_callback_t cb) { if (irq < 16) irq_handlers[irq] = cb; }

void isr_handler(regs_t* r) {
    if (r->int_no == 128) { serial_puts("[SYSCALL] INT 0x80\\n"); return; }
    kpanic((r->int_no < 32) ? exc_names[r->int_no] : "Exception", r);
}

void irq_handler(regs_t* r) {
    if (r->int_no >= 32 && r->int_no < 48) {
        uint8_t irq = (uint8_t)(r->int_no - 32);
        if (irq_handlers[irq]) irq_handlers[irq](r);
    }
    if (r->int_no >= 40) outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void idt_init(void) {
    kmemset(idt, 0, sizeof(idt));
    kmemset(irq_handlers, 0, sizeof(irq_handlers));
    pic_remap();
    uint32_t isrs[32] = {
        (uint32_t)isr0,(uint32_t)isr1,(uint32_t)isr2,(uint32_t)isr3,(uint32_t)isr4,(uint32_t)isr5,
        (uint32_t)isr6,(uint32_t)isr7,(uint32_t)isr8,(uint32_t)isr9,(uint32_t)isr10,(uint32_t)isr11,
        (uint32_t)isr12,(uint32_t)isr13,(uint32_t)isr14,(uint32_t)isr15,(uint32_t)isr16,(uint32_t)isr17,
        (uint32_t)isr18,(uint32_t)isr19,(uint32_t)isr20,(uint32_t)isr21,(uint32_t)isr22,(uint32_t)isr23,
        (uint32_t)isr24,(uint32_t)isr25,(uint32_t)isr26,(uint32_t)isr27,(uint32_t)isr28,(uint32_t)isr29,
        (uint32_t)isr30,(uint32_t)isr31
    };
    for (uint8_t i = 0; i < 32; i++) idt_set_gate(i, isrs[i], 0x08, 0x8E);
    idt_set_gate(128, (uint32_t)isr128, 0x08, 0xEE);
    uint32_t irqs[16] = {
        (uint32_t)irq0,(uint32_t)irq1,(uint32_t)irq2,(uint32_t)irq3,(uint32_t)irq4,(uint32_t)irq5,
        (uint32_t)irq6,(uint32_t)irq7,(uint32_t)irq8,(uint32_t)irq9,(uint32_t)irq10,(uint32_t)irq11,
        (uint32_t)irq12,(uint32_t)irq13,(uint32_t)irq14,(uint32_t)irq15
    };
    for (uint8_t i = 0; i < 16; i++) idt_set_gate((uint8_t)(32 + i), irqs[i], 0x08, 0x8E);
    idtp.limit = (uint16_t)(sizeof(idt) - 1);
    idtp.base  = (uint32_t)&idt;
    __asm__ volatile ("lidt %0" : : "m"(idtp));
}
`,
  },
  {
    name: "mm/pmm.c",
    lang: "c",
    group: "mm",
    summary: "Gestionnaire de mémoire physique (bitmap frames 4 Ko, réservations noyau)",
    content: `/* mm/pmm.c — Physical Memory Manager (bitmap 4 Ko) */
#include "types.h"

#define PAGE_SIZE    4096U
#define MAX_FRAMES   32768U
#define BITMAP_BYTES (MAX_FRAMES / 8U)

static uint8_t  pmm_bitmap[BITMAP_BYTES];
static uint32_t total_frames = 0;
static uint32_t used_frames  = 0;

static inline void bm_set(uint32_t f)   { pmm_bitmap[f >> 3] |=  (uint8_t)(1U << (f & 7U)); }
static inline void bm_clear(uint32_t f) { pmm_bitmap[f >> 3] &= (uint8_t)~(1U << (f & 7U)); }
static inline int  bm_test(uint32_t f)  { return (pmm_bitmap[f >> 3] & (uint8_t)(1U << (f & 7U))) != 0; }

void pmm_init(uint32_t total_kb, uint32_t kernel_end_addr) {
    uint32_t frames = (total_kb * 1024U) / PAGE_SIZE;
    if (frames > MAX_FRAMES) frames = MAX_FRAMES;
    if (frames < 4096U) frames = 4096U;
    total_frames = frames;
    kmemset(pmm_bitmap, 0, sizeof(pmm_bitmap));
    used_frames = 0;
    uint32_t reserve_end = (kernel_end_addr + PAGE_SIZE - 1U) & ~(PAGE_SIZE - 1U);
    if (reserve_end < 0x00200000U) reserve_end = 0x00200000U;
    uint32_t reserve_frames = reserve_end / PAGE_SIZE;
    if (reserve_frames > total_frames) reserve_frames = total_frames;
    for (uint32_t i = 0; i < reserve_frames; i++) { bm_set(i); used_frames++; }
}

uint32_t pmm_alloc_frame(void) {
    for (uint32_t i = 0; i < total_frames; i++) {
        if (!bm_test(i)) { bm_set(i); used_frames++; return i * PAGE_SIZE; }
    }
    return 0;
}

void pmm_free_frame(uint32_t phys_addr) {
    uint32_t f = phys_addr / PAGE_SIZE;
    if (f < total_frames && bm_test(f)) { bm_clear(f); used_frames--; }
}

uint32_t pmm_used_frames(void)  { return used_frames; }
uint32_t pmm_total_frames(void) { return total_frames; }
`,
  },
  {
    name: "mm/paging.c",
    lang: "c",
    group: "mm",
    summary: "Vraie pagination x86 4 Ko (CR3/CR0) + mapping dynamique du Framebuffer",
    content: `/* mm/paging.c — Vraie pagination x86 (CR3 + CR0.PG) */
#include "types.h"

#define PAGE_PRESENT 0x001U
#define PAGE_RW      0x002U
#define PAGE_SIZE    4096U

static uint32_t page_dir[1024]      __attribute__((aligned(4096)));
static uint32_t low_tables[8][1024] __attribute__((aligned(4096)));
static uint32_t fb_tables[4][1024]  __attribute__((aligned(4096)));

static void map_4mb_table(uint32_t dir_idx, uint32_t* table, uint32_t phys_base) {
    for (uint32_t i = 0; i < 1024U; i++) table[i] = (phys_base + i * PAGE_SIZE) | PAGE_PRESENT | PAGE_RW;
    page_dir[dir_idx] = ((uint32_t)table) | PAGE_PRESENT | PAGE_RW;
}

void paging_init(uint32_t fb_phys_addr, uint32_t fb_size_bytes) {
    kmemset(page_dir, 0, sizeof(page_dir));
    for (uint32_t t = 0; t < 8U; t++) map_4mb_table(t, low_tables[t], t * 0x00400000U);
    if (fb_phys_addr >= 0x02000000U && fb_size_bytes > 0) {
        uint32_t first_dir = fb_phys_addr >> 22;
        uint32_t last_dir  = (fb_phys_addr + fb_size_bytes - 1U) >> 22;
        for (uint32_t d = first_dir, u = 0; d <= last_dir && u < 4U; d++, u++) {
            map_4mb_table(d, fb_tables[u], d << 22);
        }
    }
    __asm__ volatile (
        "mov %0, %%cr3\\n\\t"
        "mov %%cr0, %%eax\\n\\t"
        "or $0x80000000, %%eax\\n\\t"
        "mov %%eax, %%cr0\\n\\t"
        : : "r"(page_dir) : "eax", "memory"
    );
}
`,
  },
  {
    name: "mm/heap.c",
    lang: "c",
    group: "mm",
    summary: "Allocateur tas noyau (kmalloc / kfree) avec découpe et fusion de blocs",
    content: `/* mm/heap.c — Allocateur freestanding kmalloc / kfree (2 Mo) */
#include "types.h"

#define HEAP_SIZE (2U * 1024U * 1024U)
typedef struct heap_block { size_t size; int free; struct heap_block* next; } heap_block_t;

static uint8_t heap_buf[HEAP_SIZE] __attribute__((aligned(16)));
static heap_block_t* heap_head = NULL;

void heap_init(void) {
    heap_head = (heap_block_t*)heap_buf;
    heap_head->size = HEAP_SIZE - sizeof(heap_block_t);
    heap_head->free = 1;
    heap_head->next = NULL;
}

void* kmalloc(size_t size) {
    if (size == 0) return NULL;
    size = (size + 15U) & ~15U;
    for (heap_block_t* cur = heap_head; cur; cur = cur->next) {
        if (cur->free && cur->size >= size) {
            if (cur->size >= size + sizeof(heap_block_t) + 16U) {
                heap_block_t* s = (heap_block_t*)((uint8_t*)cur + sizeof(heap_block_t) + size);
                s->size = cur->size - size - sizeof(heap_block_t);
                s->free = 1; s->next = cur->next;
                cur->size = size; cur->next = s;
            }
            cur->free = 0;
            return (void*)((uint8_t*)cur + sizeof(heap_block_t));
        }
    }
    return NULL;
}

void kfree(void* ptr) {
    if (!ptr) return;
    heap_block_t* blk = (heap_block_t*)((uint8_t*)ptr - sizeof(heap_block_t));
    blk->free = 1;
    for (heap_block_t* c = heap_head; c && c->next; ) {
        if (c->free && c->next->free) { c->size += sizeof(heap_block_t) + c->next->size; c->next = c->next->next; }
        else c = c->next;
    }
}

size_t heap_used_bytes(void) {
    size_t u = 0;
    for (heap_block_t* c = heap_head; c; c = c->next) if (!c->free) u += c->size;
    return u;
}
`,
  },
];
