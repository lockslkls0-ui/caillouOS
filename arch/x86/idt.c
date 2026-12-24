/* arch/x86/idt.c — Interrupt Descriptor Table + PIC 8259A */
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

extern void audio_play_sfx(const char* name);
extern void pcspeaker_tone(uint32_t freq_hz, uint32_t duration_ticks);

void isr_handler(regs_t* r) {
    if (r->int_no == 128) {
        switch (r->eax) {
            case 1: /* CaillouOS sys_print(str) OU Linux sys_exit(code) */
                if (r->ebx > 0x1000U) kputs((const char*)r->ebx);
                else { kputs("[LINUX ABI] Exit code="); kput_u32(r->ebx); kputc('\n'); }
                break;
            case 3: /* Linux sys_read(fd, buf, count) OU CaillouOS sys_kbd_pop() */
                if (r->ecx == 0) { r->eax = (uint32_t)kbd_pop_event(); }
                else if (r->ebx == 0 && r->ecx > 0x1000U) {
                    int k = kbd_pop_event();
                    if (k > 0) { *(char*)r->ecx = (char)k; r->eax = 1; }
                    else r->eax = 0;
                }
                break;
            case 4: /* Linux sys_write(fd=1/2, buf, len) OU CaillouOS sys_fb_rect */
                if ((r->ebx == 1 || r->ebx == 2) && r->ecx > 0x1000U) {
                    const char* p = (const char*)r->ecx;
                    for (uint32_t i = 0; i < r->edx; i++) kputc(p[i]);
                    r->eax = r->edx;
                } else {
                    fb_fill_rect((int)r->ebx, (int)r->ecx, (int)(r->edx >> 16), (int)(r->edx & 0xFFFFU), r->esi);
                    fb_present();
                }
                break;
            case 45: /* Linux sys_brk(addr) -> Allocation memoire dynamique */
                if (r->ebx == 0) r->eax = 0x01000000U;
                else r->eax = r->ebx;
                break;
            case 2: /* sys_audio_sfx(const char* name) */
                if (r->ebx) audio_play_sfx((const char*)r->ebx);
                break;
            case 5: /* sys_tone(freq, ticks) */
                pcspeaker_tone(r->ebx, r->ecx);
                break;
            default:
                serial_puts("[SYSCALL] INT 0x80 inconnu\n");
                break;
        }
        return;
    }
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
