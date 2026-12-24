/* apps/demo.c — Premier programme externe ELF32 pour CaillouOS ! */
#include <stdint.h>

static inline void sys_print(const char* msg) {
    __asm__ volatile ("int $0x80" : : "a"(1), "b"(msg));
}

static inline void sys_sfx(const char* sfx) {
    __asm__ volatile ("int $0x80" : : "a"(2), "b"(sfx));
}

static inline void sys_rect(int x, int y, int w, int h, uint32_t rgb) {
    uint32_t wh = ((uint32_t)w << 16) | ((uint32_t)h & 0xFFFFU);
    __asm__ volatile ("int $0x80" : : "a"(4), "b"(x), "c"(y), "d"(wh), "S"(rgb));
}

int _start(void) {
    sys_print("\n[ELF APP] Salut lockss ! Je suis un vrai programme externe ELF32 !\n");
    sys_sfx("powerup");
    sys_rect(50, 50, 120, 80, 0x22C55EU);
    sys_rect(70, 70, 80, 40, 0xFACC15U);
    sys_sfx("coin");
    return 42;
}
