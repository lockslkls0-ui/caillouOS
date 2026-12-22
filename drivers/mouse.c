/* drivers/mouse.c — Pilote souris PS/2 (IRQ12) */
#include "types.h"

static int g_sw = 1024, g_sh = 768;
static volatile int g_mx = 512, g_my = 384;
static volatile int g_left = 0, g_right = 0, g_dirty = 1;
static uint8_t packet[3];
static int cycle = 0;

static void m_wait_w(void) { uint32_t t = 100000U; while (t-- && (inb(0x64) & 0x02)) {} }
static int  m_wait_r(void) { uint32_t t = 100000U; while (t--) { if (inb(0x64) & 0x01) return 1; } return 0; }
static void m_write(uint8_t v) { m_wait_w(); outb(0x64, 0xD4); m_wait_w(); outb(0x60, v); }
static void m_drain_ack(void)  { if (m_wait_r()) (void)inb(0x60); }

static void mouse_irq(regs_t* r) {
    (void)r;
    if (!(inb(0x64) & 0x20)) return;
    uint8_t b = inb(0x60);
    if (cycle == 0 && !(b & 0x08)) return;
    packet[cycle++] = b;
    if (cycle < 3) return;
    cycle = 0;
    if (packet[0] & 0xC0) return;
    int nx = g_mx + (int)(int8_t)packet[1];
    int ny = g_my - (int)(int8_t)packet[2];
    if (nx < 0) nx = 0;
    if (ny < 0) ny = 0;
    if (nx >= g_sw) nx = g_sw - 1;
    if (ny >= g_sh) ny = g_sh - 1;
    g_mx = nx; g_my = ny;
    g_left = (packet[0] & 0x01) ? 1 : 0;
    g_right = (packet[0] & 0x02) ? 1 : 0;
    g_dirty = 1;
}

int mouse_init(int screen_w, int screen_h) {
    g_sw = (screen_w > 0) ? screen_w : 1024;
    g_sh = (screen_h > 0) ? screen_h : 768;
    g_mx = g_sw / 2; g_my = g_sh / 2; cycle = 0;
    m_wait_w(); outb(0x64, 0xA8);
    m_wait_w(); outb(0x64, 0x20);
    if (!m_wait_r()) return 0;
    uint8_t cmd = (uint8_t)((inb(0x60) | 0x02) & ~0x20);
    m_wait_w(); outb(0x64, 0x60);
    m_wait_w(); outb(0x60, cmd);
    m_write(0xF6); m_drain_ack();
    m_write(0xF4); m_drain_ack();
    irq_register_handler(12, mouse_irq);
    return 1;
}

void mouse_poll_events(mouse_state_t* out) {
    static int prev_left = 0, prev_right = 0;
    out->x = g_mx; out->y = g_my;
    out->left_down = g_left; out->right_down = g_right;
    out->left_pressed = (g_left && !prev_left) ? 1 : 0;
    out->left_released = (!g_left && prev_left) ? 1 : 0;
    out->right_pressed = (g_right && !prev_right) ? 1 : 0;
    out->right_released = (!g_right && prev_right) ? 1 : 0;
    out->moved = g_dirty;
    g_dirty = 0; prev_left = g_left; prev_right = g_right;
}

int mouse_x(void) { return g_mx; }
int mouse_y(void) { return g_my; }
