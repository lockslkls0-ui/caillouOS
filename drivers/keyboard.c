/* drivers/keyboard.c — Clavier PS/2 IRQ1 (AZERTY/QWERTY + fleches) */
#include "types.h"
#define KBD_BUF_SIZE 128

static volatile int kbd_buf[KBD_BUF_SIZE];
static volatile uint32_t kbd_head = 0, kbd_tail = 0;
static volatile int shift_down = 0;
static volatile int ext_prefix = 0;
static int g_azerty = 1;

static const char qwerty_n[128] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
   'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s',
   'd','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v',
   'b','n','m',',','.','/',0,'*',0,' '
};
static const char qwerty_s[128] = {
    0,27,'!','@','#','$','%','^','&','*','(',')','_','+','\b','\t',
   'Q','W','E','R','T','Y','U','I','O','P','{','}','\n',0,'A','S',
   'D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V',
   'B','N','M','<','>','?',0,'*',0,' '
};
static const char azerty_n[128] = {
    0,27,'&','e','"','\'','(','-','e','_','c','a',')','=','\b','\t',
   'a','z','e','r','t','y','u','i','o','p','^','$','\n',0,'q','s',
   'd','f','g','h','j','k','l','m','u','*',0,'*','w','x','c','v',
   'b','n',',',';',':','!',0,'*',0,' '
};
static const char azerty_s[128] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','o','+','\b','\t',
   'A','Z','E','R','T','Y','U','I','O','P','"',0,'\n',0,'Q','S',
   'D','F','G','H','J','K','L','M','%','u',0,'u','W','X','C','V',
   'B','N','?','.','/','!',0,'*',0,' '
};

static void push_evt(int ev) {
    uint32_t next = (kbd_head + 1U) % KBD_BUF_SIZE;
    if (next != kbd_tail) { kbd_buf[kbd_head] = ev; kbd_head = next; }
}

static int ctrl_down = 0;

static void kbd_irq(regs_t* r) {
    (void)r;
    uint8_t sc = inb(0x60);
    if (sc == 0xE0) { ext_prefix = 1; return; }
    if (ext_prefix) {
        ext_prefix = 0;
        if (sc == 0x1D) { ctrl_down = 1; return; }
        if (sc == 0x9D) { ctrl_down = 0; return; }
        if (sc == 0x48) push_evt(KEY_UP);
        else if (sc == 0x50) push_evt(KEY_DOWN);
        return;
    }
    if (sc == 0x1D) { ctrl_down = 1; return; }
    if (sc == 0x9D) { ctrl_down = 0; return; }
    if (sc == 0x2A || sc == 0x36) { shift_down = 1; return; }
    if (sc == 0xAA || sc == 0xB6) { shift_down = 0; return; }
    if (sc & 0x80) return;
    char c = g_azerty ? (shift_down ? azerty_s[sc] : azerty_n[sc])
                      : (shift_down ? qwerty_s[sc] : qwerty_n[sc]);
    if (ctrl_down && (c == 'c' || c == 'C')) { push_evt(0x101); return; }
    if (ctrl_down && (c == 'v' || c == 'V')) { push_evt(0x102); return; }
    if (ctrl_down && (c == 'x' || c == 'X')) { push_evt(0x103); return; }
    if (c) push_evt((unsigned char)c);
}

void kbd_init(void) { kbd_head = 0; kbd_tail = 0; irq_register_handler(1, kbd_irq); }
void kbd_set_azerty(int azerty) { g_azerty = azerty ? 1 : 0; }
int  kbd_is_azerty(void)        { return g_azerty; }

int kbd_pop_event(void) {
    if (kbd_head == kbd_tail) return 0;
    int ev = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1U) % KBD_BUF_SIZE;
    return ev;
}
