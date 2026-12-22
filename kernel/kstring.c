/* kernel/kstring.c — Utilitaires sans LibC */
#include "types.h"

size_t kstrlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
int kstrcmp(const char* a, const char* b) { while (*a && (*a == *b)) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
int kstrncmp(const char* a, const char* b, size_t n) {
    for (size_t i = 0; i < n; i++) if (a[i] != b[i] || a[i] == '\0') return (unsigned char)a[i] - (unsigned char)b[i];
    return 0;
}
char* kstrncpy(char* dst, const char* src, size_t n) {
    size_t i = 0; for (; i < n && src[i]; i++) dst[i] = src[i]; if (i < n) dst[i] = '\0'; return dst;
}
char* kstrncat(char* dst, const char* src, size_t max_len) {
    size_t l = kstrlen(dst);
    size_t i = 0;
    while (src[i] && l + i + 1 < max_len) { dst[l + i] = src[i]; i++; }
    if (l + i < max_len) dst[l + i] = '\0';
    return dst;
}
void* kmemcpy(void* dst, const void* src, size_t n) { uint8_t* d = (uint8_t*)dst; const uint8_t* s = (const uint8_t*)src; for (size_t i = 0; i < n; i++) d[i] = s[i]; return dst; }
void* kmemset(void* dst, int val, size_t n) { uint8_t* d = (uint8_t*)dst; for (size_t i = 0; i < n; i++) d[i] = (uint8_t)val; return dst; }
void kuitoa(uint32_t val, char* buf) {
    char tmp[16]; int i = 0;
    if (val == 0) { buf[0] = '0'; buf[1] = '\0'; return; }
    while (val > 0) { tmp[i++] = (char)('0' + (val % 10U)); val /= 10U; }
    int j = 0; while (i > 0) buf[j++] = tmp[--i]; buf[j] = '\0';
}
void kuitoa_hex(uint32_t val, char* buf) {
    const char* h = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 8; i++) {
        buf[2 + i] = h[(val >> (28 - i * 4)) & 0xFU];
    }
    buf[10] = '\0';
}
void kuitoa_hex16(uint16_t val, char* buf) {
    const char* h = "0123456789ABCDEF";
    for (int i = 0; i < 4; i++) {
        buf[i] = h[(val >> (12 - i * 4)) & 0xFU];
    }
    buf[4] = '\0';
}
int katoi(const char* s) {
    int sign = 1, v = 0;
    while (*s == ' ') s++;
    if (*s == '-') { sign = -1; s++; }
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); s++; }
    return v * sign;
}
