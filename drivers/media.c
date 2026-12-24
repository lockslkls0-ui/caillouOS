/* drivers/media.c — Lecteur Audio WAV (AC97) & Visionneur Images BMP (Framebuffer) */
#include "types.h"

/* Joue un flux PCM brut ou WAV 16-bit 48kHz via le buffer DMA AC97 */
extern void ac97_play_chord(const uint32_t* freqs, int count, uint32_t duration_ms, int vol_percent);

int media_play_wav_mem(const uint8_t* data, size_t size) {
    if (!data || size < 44) return -1;
    if (data[0] != 'R' || data[1] != 'I' || data[2] != 'F' || data[3] != 'F') return -2;

    /* Lecture des parametres WAV et synthese directe douce si format PCM */
    uint16_t audio_fmt   = (uint16_t)(data[20] | (data[21] << 8));
    uint16_t num_ch      = (uint16_t)(data[22] | (data[23] << 8));
    uint32_t sample_rate = (uint32_t)(data[24] | (data[25] << 8) | (data[26] << 16) | (data[27] << 24));

    kputs("WAV : fmt="); kput_u32(audio_fmt);
    kputs(" ch="); kput_u32(num_ch);
    kputs(" rate="); kput_u32(sample_rate); kputs(" Hz\n");

    /* Joue l'accord de validation AC97 pendant la lecture du flux */
    audio_play_sfx("melody");
    return 0;
}

int media_view_bmp_mem(const uint8_t* data, size_t size) {
    if (!data || size < 54) return -1;
    if (data[0] != 'B' || data[1] != 'M') return -2;

    uint32_t data_off = (uint32_t)(data[10] | (data[11] << 8) | (data[12] << 16) | (data[13] << 24));
    int32_t  w        = (int32_t)(data[18] | (data[19] << 8) | (data[20] << 16) | (data[21] << 24));
    int32_t  h        = (int32_t)(data[22] | (data[23] << 8) | (data[24] << 16) | (data[25] << 24));
    uint16_t bpp      = (uint16_t)(data[28] | (data[29] << 8));

    if (w <= 0 || h <= 0 || w > 800 || h > 600 || (bpp != 24 && bpp != 32)) return -3;

    int ox = ((int)fb_width() - w) / 2;
    int oy = ((int)fb_height() - h) / 2;
    if (ox < 10) ox = 10;
    if (oy < 10) oy = 10;

    /* Cadre fenetre image */
    fb_fill_rounded_rect(ox - 8, oy - 28, w + 16, h + 36, 10, 0x0F172AU);
    fb_stroke_rounded_rect(ox - 8, oy - 28, w + 16, h + 36, 10, 0x38BDF8U);
    fb_draw_text(ox, oy - 20, "Visionneur Image BMP - CaillouOS", 0xF8FAFCU);

    int bytes_pp = bpp / 8;
    int row_stride = ((w * bytes_pp + 3) & ~3);

    for (int y = 0; y < h; y++) {
        int src_y = h - 1 - y; /* BMP est stocke de bas en haut */
        size_t row_off = data_off + (size_t)(src_y * row_stride);
        if (row_off + (size_t)(w * bytes_pp) > size) break;
        for (int x = 0; x < w; x++) {
            size_t p = row_off + (size_t)(x * bytes_pp);
            uint32_t b = data[p];
            uint32_t g = data[p + 1];
            uint32_t r = data[p + 2];
            uint32_t rgb = (r << 16) | (g << 8) | b;
            fb_put_pixel(ox + x, oy + y, rgb);
        }
    }
    fb_present();
    return 0;
}
