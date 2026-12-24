/* kernel/main.c — Boot, ACPI Poweroff QEMU & boucle CaillouOS 0.9 */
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
    serial_puts("[POWER] Reboot...\n");
    outb(0x64, 0xFE);
    __asm__ volatile ("cli; hlt");
}

void power_shutdown(void) {
    serial_puts("[POWER] ACPI Shutdown...\n");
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
    kputs("\n=== KERNEL PANIC ===\nCause : "); kputs(reason); kputc('\n');
    if (r) { kputs("INT="); kput_u32(r->int_no); kputs(" EIP="); kput_hex(r->eip); kputc('\n'); }
    kputs("Systeme arrete (cli + hlt).\n");
    desktop_render();
    __asm__ volatile ("cli; hlt");
    while (1) {}
}

void kmain(uint32_t magic, uint32_t mb_info_addr) {
    serial_init();
    serial_puts("[BOOT] CaillouOS 0.9.5 starting...\n");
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
    serial_puts("[OK] GDT/IDT/PMM/Paging/Heap\n");
    pci_scan();
    if (ahci_init() == 0) serial_puts("[OK] Disque SATA AHCI detecte et actif\n");
    else serial_puts("[WARN] Aucun disque AHCI (mode RAM/ATA)\n");
    hw_probe();
    vfs_init();
    pit_init(100U);
    sched_init();
    if (ac97_init() == 0) serial_puts("[OK] Carte son Intel AC97 PCM 48kHz active\n");
    if (e1000_init() == 0) serial_puts("[OK] Carte reseau Intel e1000 Gigabit active\n");
    if (uhci_init() == 0) serial_puts("[OK] Controleur USB PCI actif\n");
    kbd_init();
    fb_init(&fb_info);
    hw_set_mouse_ok(mouse_init((int)fb_width(), (int)fb_height()));
    desktop_init();
    shell_init();
    serial_puts("[OK] Drivers/VFS/Desktop initialized\n");

    __asm__ volatile ("sti");

    desktop_play_splash();
    desktop_show_login();
    audio_play_sfx("startup");
    serial_puts("[OK] CaillouOS login screen ready\n");

    kset_color(0x38BDF8U, 0x0B);
    kputs("=== CaillouOS 0.9.5 (Bureau Fluide) ===\n");
    kset_color(0xE2E8F0U, 0x0F);
    kputs("CPU : "); kputs(hw_info()->vendor); kputc('\n');
    kputs("      "); kputs(hw_info()->brand); kputc('\n');
    kputs("Tape help, neofetch ou poweroff.\n\n");
    shell_prompt();
    desktop_render();

    uint32_t last_sec = 0;
    while (1) {
        int ev;
        int need_render = 0;
        while ((ev = kbd_pop_event()) != 0) {
            need_render = 1;
            if (desktop_mode() == MODE_SLEEP) {
                desktop_enter_desktop();
            } else if (desktop_mode() == MODE_LOGIN) {
                if (ev == '\n' || ev == ' ') desktop_enter_desktop();
            } else if (ev == 27 && desktop_has_modal()) {
                desktop_close_popups();
            } else if (desktop_start_is_open()) {
                desktop_start_handle_key(ev);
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
            need_render = 1;
        }
        if (need_render) desktop_render();
        __asm__ volatile ("hlt");
    }
}
