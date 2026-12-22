/* drivers/fb.c — Moteur graphique CaillouOS 0.9 (wallpapers caches, icones, arrondis) */
#include "types.h"

#define MAX_FB_W 1024U
#define MAX_FB_H 768U
#define VGA_MEM  ((volatile uint16_t*)0xB8000)

static fb_info_t g_fb;
static int g_graphic = 0, g_theme_id = 0, g_wall_id = 0, g_wall_dirty = 1;
static uint32_t backbuf[MAX_FB_W * MAX_FB_H];
static uint32_t wallbuf[MAX_FB_W * MAX_FB_H];
static uint32_t vga_row = 0, vga_col = 0;
static uint8_t  vga_attr = 0x0F;

static const theme_t THEMES[5] = {
    { "Graphite", 0x0D1524U,0x1B2B44U, 0x0D131DU,0x0C1119U,0x151D29U,0x1C2839U, 0x263449U,0x38BDF8U, 0xE2E8F0U,0x94A3B8U,0x38BDF8U,0x34D399U,0xFBBF24U,0xFB7185U, 0x17202EU,0x243347U, 0 },
    { "Bleu Nuit",0x060E21U,0x112B59U, 0x081226U,0x08101FU,0x101F3BU,0x183059U, 0x243C66U,0x60A5FAU, 0xEFF6FFU,0x93C5FDU,0x60A5FAU,0x4ADE80U,0xFCD34DU,0xF87171U, 0x152645U,0x223E6DU, 0 },
    { "Clair Pro",0xD5E1F0U,0xB8CAE0U, 0xF1F5F9U,0x0F172AU,0xE2E8F0U,0xFFFFFFU, 0x94A3B8U,0x0284C7U, 0x0F172AU,0x475569U,0x0284C7U,0x059669U,0xD97706U,0xE11D48U, 0xE2E8F0U,0xCBD5E1U, 1 },
    { "Emeraude", 0x071614U,0x10332CU, 0x081815U,0x071210U,0x102521U,0x173831U, 0x204A41U,0x34D399U, 0xECFDF5U,0x86EFACU,0x34D399U,0x6EE7B7U,0xFBBF24U,0xFB7185U, 0x132F29U,0x1C463DU, 0 },
    { "Ambre",    0x16100BU,0x2E2014U, 0x17110CU,0x0F0B08U,0x211912U,0x2E2218U, 0x473526U,0xF59E0BU, 0xFEF3C7U,0xD6C0A1U,0xF59E0BU,0x4ADE80U,0xFBBF24U,0xFB7185U, 0x291F15U,0x3D2D1FU, 0 }
};

/* Logo pixel-art CaillouOS (12x12) */
static const char* logo_grid[12] = {
    "   ######   ",
    "  #..CC..#  ",
    " #..CCCC..# ",
    "#..CC  CC..#",
    "#..C    C..#",
    "#..C    C..#",
    "#..C    C..#",
    "#..CC  CC..#",
    " #..CCCC..# ",
    "  #..CC..#  ",
    "   ######   ",
    "    ====    "
};

/* 8 icones pixel-art 12x12 pour le bureau, le Menu et la barre des taches */
static const char* app_icons[8][12] = {
    /* 0: Terminal */
    {
        "BBBBBBBBBBBB",
        "BDDDDDDDDDDB",
        "BDGGGGGGDDDB",
        "BDDDDDDDDDDB",
        "BDGDDDDDDDDB",
        "BDDGDDDDDDDB",
        "BDGDDWWWWDDB",
        "BDDDDDDDDDDB",
        "BDDDDDDDDDDB",
        "BDDDDDDDDDDB",
        "BDDDDDDDDDDB",
        "BBBBBBBBBBBB"
    },
    /* 1: Centre de Controle */
    {
        "  CCCCCCCC  ",
        " CBBBBBBBBC ",
        "CBWWCCCCWWBC",
        "CBCCCOOCCBBC",
        "CBWWWWWWWWBC",
        "CBBBBBBBBCBC",
        "CBWWWWWWWWBC",
        "CBCOOCCCCCBC",
        "CBWWWWWWWWBC",
        "CBBBBBCCBBBC",
        " CBBBBBBBBC ",
        "  CCCCCCCC  "
    },
    /* 2: Explorateur (dossier dore) */
    {
        "            ",
        " YYYYY      ",
        "YYYYYYY     ",
        "YYYYYYYYYYYY",
        "YOOOOOOOOOOY",
        "YOOOOOOOOOOY",
        "YOOYYYYYYOOY",
        "YOOYYYYYYOOY",
        "YOOOOOOOOOOY",
        "YOOOOOOOOOOY",
        "YYYYYYYYYYYY",
        "            "
    },
    /* 3: Bloc-notes */
    {
        " WWWWWWWWWW ",
        " WCCCCCCCCW ",
        " WWWWWWWWWW ",
        " WBBBBBWWWW ",
        " WWWWWWWWWW ",
        " WBBBBBBBBW ",
        " WWWWWWWWWW ",
        " WBBBBBBWWW ",
        " WWWWWWWWWW ",
        " WBBBBBWWWW ",
        " WWWWWWWWWW ",
        " YYYYYYYYYY "
    },
    /* 4: Moniteur / Materiel (puce CPU) */
    {
        "  G G G G   ",
        " DDDDDDDDDD ",
        "GDDGGGGGGDDG",
        " DGGDDDDGGD ",
        "GDGDCCCCDGDG",
        " DGDCCCCDGD ",
        "GDGDCCCCDGDG",
        " DGGDDDDGGD ",
        "GDDGGGGGGDDG",
        " DDDDDDDDDD ",
        "  G G G G   ",
        "            "
    },
    /* 5: Calculatrice */
    {
        " DDDDDDDDDD ",
        " DCCCCCCCCD ",
        " DCCCCCCCCD ",
        " DDDDDDDDDD ",
        " DWW DWW OOD",
        " DWW DWW OOD",
        " DDDDDDDDDD ",
        " DWW DWW OOD",
        " DWW DWW OOD",
        " DDDDDDDDDD ",
        " DWW DWW GGD",
        " DDDDDDDDDD "
    },
    /* 6: CaillouPaint (palette) */
    {
        "   YYYYYY   ",
        "  YWWWWWWY  ",
        " YWRRWWGGWY ",
        " YWRRWWGGWY ",
        " YWBBWWWWWY ",
        " YWBBWPPWWY ",
        " YWWWWPPWWY ",
        " YWWOOWWWY  ",
        "  YWWWWWY   ",
        "   YWWWY    ",
        "    YYY     ",
        "            "
    },
    /* 7: A propos */
    {
        "   CCCCCC   ",
        "  CBBBBBBC  ",
        " CBBBWWBBBC ",
        " CBBBWWBBBC ",
        " CBBBBBBBBC ",
        " CBBBWWBBBC ",
        " CBBBWWBBBC ",
        " CBBBWWBBBC ",
        " CBBBWWBBBC ",
        "  CBBBBBBC  ",
        "   CCCCCC   ",
        "            "
    }
};

static uint32_t icon_color(char ch) {
    switch (ch) {
        case 'B': return 0x1E293BU;
        case 'D': return 0x0F172AU;
        case 'G': return 0x34D399U;
        case 'C': return 0x38BDF8U;
        case 'W': return 0xF8FAFCU;
        case 'Y': return 0xFBBF24U;
        case 'O': return 0xF59E0BU;
        case 'R': return 0xFB7185U;
        case 'P': return 0xA78BFAU;
        default:  return 0xFFFFFFFFU;
    }
}

static const uint8_t font8x8[95][8] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},{0x18,0x3C,0x3C,0x18,0x18,0x00,0x18,0x00},
    {0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00},{0x6C,0x6C,0xFE,0x6C,0xFE,0x6C,0x6C,0x00},
    {0x18,0x3E,0x60,0x3C,0x06,0x7C,0x18,0x00},{0x00,0xC6,0xCC,0x18,0x30,0x66,0xC6,0x00},
    {0x38,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00},{0x18,0x18,0x30,0x00,0x00,0x00,0x00,0x00},
    {0x0C,0x18,0x30,0x30,0x30,0x18,0x0C,0x00},{0x30,0x18,0x0C,0x0C,0x0C,0x18,0x30,0x00},
    {0x00,0x66,0x3C,0xFF,0x3C,0x66,0x00,0x00},{0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x30},{0x00,0x00,0x00,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00},{0x06,0x0C,0x18,0x30,0x60,0xC0,0x80,0x00},
    {0x3C,0x66,0x6E,0x76,0x66,0x66,0x3C,0x00},{0x18,0x38,0x18,0x18,0x18,0x18,0x7E,0x00},
    {0x3C,0x66,0x06,0x1C,0x30,0x66,0x7E,0x00},{0x3C,0x66,0x06,0x1C,0x06,0x66,0x3C,0x00},
    {0x0C,0x1C,0x3C,0x6C,0x7E,0x0C,0x0C,0x00},{0x7E,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00},
    {0x1C,0x30,0x60,0x7C,0x66,0x66,0x3C,0x00},{0x7E,0x66,0x0C,0x18,0x18,0x18,0x18,0x00},
    {0x3C,0x66,0x66,0x3C,0x66,0x66,0x3C,0x00},{0x3C,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00},
    {0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x00},{0x00,0x18,0x18,0x00,0x00,0x18,0x18,0x30},
    {0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00},{0x00,0x00,0x7E,0x00,0x7E,0x00,0x00,0x00},
    {0x30,0x18,0x0C,0x06,0x0C,0x18,0x30,0x00},{0x3C,0x66,0x0C,0x18,0x18,0x00,0x18,0x00},
    {0x3C,0x66,0x6E,0x6E,0x60,0x62,0x3C,0x00},{0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x00},
    {0x7C,0x66,0x66,0x7C,0x66,0x66,0x7C,0x00},{0x3C,0x66,0x60,0x60,0x60,0x66,0x3C,0x00},
    {0x78,0x6C,0x66,0x66,0x66,0x6C,0x78,0x00},{0x7E,0x60,0x60,0x78,0x60,0x60,0x7E,0x00},
    {0x7E,0x60,0x60,0x78,0x60,0x60,0x60,0x00},{0x3C,0x66,0x60,0x6E,0x66,0x66,0x3E,0x00},
    {0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x00},{0x3C,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},
    {0x1E,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00},{0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x00},
    {0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00},{0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0x00},
    {0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x00},{0x3C,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    {0x7C,0x66,0x66,0x7C,0x60,0x60,0x60,0x00},{0x3C,0x66,0x66,0x66,0x6E,0x3C,0x0E,0x00},
    {0x7C,0x66,0x66,0x7C,0x78,0x6C,0x66,0x00},{0x3C,0x66,0x60,0x3C,0x06,0x66,0x3C,0x00},
    {0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x00},{0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00},
    {0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00},{0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00},
    {0x66,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00},{0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x00},
    {0x7E,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00},{0x3C,0x30,0x30,0x30,0x30,0x30,0x3C,0x00},
    {0xC0,0x60,0x30,0x18,0x0C,0x06,0x02,0x00},{0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00},
    {0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x00,0x00,0x00,0x00,0xFE,0x00},
    {0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x3C,0x06,0x3E,0x66,0x3E,0x00},
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x7C,0x00},{0x00,0x00,0x3C,0x66,0x60,0x66,0x3C,0x00},
    {0x06,0x06,0x3E,0x66,0x66,0x66,0x3E,0x00},{0x00,0x00,0x3C,0x66,0x7E,0x60,0x3C,0x00},
    {0x1C,0x30,0x7C,0x30,0x30,0x30,0x30,0x00},{0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x3C},
    {0x60,0x60,0x7C,0x66,0x66,0x66,0x66,0x00},{0x18,0x00,0x38,0x18,0x18,0x18,0x3C,0x00},
    {0x0C,0x00,0x1C,0x0C,0x0C,0x6C,0x38,0x00},{0x60,0x60,0x66,0x6C,0x78,0x6C,0x66,0x00},
    {0x38,0x18,0x18,0x18,0x18,0x18,0x3C,0x00},{0x00,0x00,0xEC,0xFE,0xD6,0xC6,0xC6,0x00},
    {0x00,0x00,0x7C,0x66,0x66,0x66,0x66,0x00},{0x00,0x00,0x3C,0x66,0x66,0x66,0x3C,0x00},
    {0x00,0x00,0x7C,0x66,0x66,0x7C,0x60,0x60},{0x00,0x00,0x3E,0x66,0x66,0x3E,0x06,0x06},
    {0x00,0x00,0x7C,0x66,0x60,0x60,0x60,0x00},{0x00,0x00,0x3E,0x60,0x3C,0x06,0x7C,0x00},
    {0x30,0x30,0x7C,0x30,0x30,0x36,0x1C,0x00},{0x00,0x00,0x66,0x66,0x66,0x66,0x3E,0x00},
    {0x00,0x00,0x66,0x66,0x66,0x3C,0x18,0x00},{0x00,0x00,0xC6,0xD6,0xFE,0xFE,0x6C,0x00},
    {0x00,0x00,0x66,0x3C,0x18,0x3C,0x66,0x00},{0x00,0x00,0x66,0x66,0x66,0x3E,0x06,0x3C},
    {0x00,0x00,0x7E,0x0C,0x18,0x30,0x7E,0x00},{0x0E,0x18,0x18,0x70,0x18,0x18,0x0E,0x00},
    {0x18,0x18,0x18,0x00,0x18,0x18,0x18,0x00},{0x70,0x18,0x18,0x0E,0x18,0x18,0x70,0x00},
    {0x76,0xDC,0x00,0x00,0x00,0x00,0x00,0x00}
};

static const char* cursor_sprite[14] = {
    "#           ","##          ","#.#         ","#..#        ",
    "#...#       ","#....#      ","#.....#     ","#......#    ",
    "#.......#   ","#.....####  ","#..#..#     ","#.# #..#    ",
    "##   #..#   ","      ##    "
};

void fb_init(const fb_info_t* info) {
    g_fb = *info;
    if (g_fb.width > MAX_FB_W) g_fb.width = MAX_FB_W;
    if (g_fb.height > MAX_FB_H) g_fb.height = MAX_FB_H;
    g_graphic = (info->is_rgb && info->bpp == 32 && info->addr != 0 && g_fb.width >= 640);
    g_wall_dirty = 1;
}

int            fb_is_graphic(void)    { return g_graphic; }
uint32_t       fb_width(void)         { return g_graphic ? g_fb.width : 80; }
uint32_t       fb_height(void)        { return g_graphic ? g_fb.height : 25; }
int            fb_get_theme_id(void)  { return g_theme_id; }
int            fb_get_wallpaper(void) { return g_wall_id; }
const theme_t* fb_theme(void)         { return &THEMES[g_theme_id]; }
void fb_invalidate_wallpaper(void)    { g_wall_dirty = 1; }
void fb_set_theme(int id)     { g_theme_id = (id >= 0 && id < 5) ? id : 0; g_wall_dirty = 1; desktop_mark_dirty(); }
void fb_set_wallpaper(int id) { g_wall_id  = (id >= 0 && id < 4) ? id : 0; g_wall_dirty = 1; desktop_mark_dirty(); }

static uint32_t lerp_rgb(uint32_t a, uint32_t b, int num, int den) {
    if (den <= 0) return a;
    if (num < 0) num = 0;
    if (num > den) num = den;
    int ar = (int)((a >> 16) & 0xFFU), ag = (int)((a >> 8) & 0xFFU), ab = (int)(a & 0xFFU);
    int br = (int)((b >> 16) & 0xFFU), bg = (int)((b >> 8) & 0xFFU), bb = (int)(b & 0xFFU);
    return ((uint32_t)(ar + ((br - ar) * num) / den) << 16)
         | ((uint32_t)(ag + ((bg - ag) * num) / den) << 8)
         | ((uint32_t)(ab + ((bb - ab) * num) / den));
}

static uint32_t blend_rgb(uint32_t dst, uint32_t src, int alpha255) {
    int sr = (int)((src >> 16) & 0xFFU), sg = (int)((src >> 8) & 0xFFU), sb = (int)(src & 0xFFU);
    int dr = (int)((dst >> 16) & 0xFFU), dg = (int)((dst >> 8) & 0xFFU), db = (int)(dst & 0xFFU);
    int inv = 255 - alpha255;
    return ((uint32_t)((sr * alpha255 + dr * inv) / 255) << 16)
         | ((uint32_t)((sg * alpha255 + dg * inv) / 255) << 8)
         | ((uint32_t)((sb * alpha255 + db * inv) / 255));
}

/* Fonctions triangle/vague deterministes pour les paysages proceduraux */
static int tri_wave(int x, int period) {
    int m = x % period;
    if (m < 0) m += period;
    int half = period / 2;
    return (m < half) ? m : (period - m);
}

static int ridge_height(int x, int base, int amp1, int p1, int amp2, int p2, int phase) {
    int a = (tri_wave(x + phase, p1) * amp1) / (p1 / 2);
    int b = (tri_wave(x * 2 + phase * 3, p2) * amp2) / (p2 / 2);
    return base - a - b;
}

static void render_wallpaper_cache(void) {
    if (!g_graphic) return;
    int w = (int)g_fb.width, h = (int)g_fb.height;
    const theme_t* t = fb_theme();
    g_wall_dirty = 0;

    if (g_wall_id == 0) {
        /* 0: Montagnes au crepuscule + etoiles + lune + lac */
        int horizon = (h * 64) / 100;
        int lake_y  = (h * 84) / 100;
        uint32_t sky_top = t->light_ui ? 0x1E3A5FU : 0x070E1DU;
        uint32_t sky_mid = t->light_ui ? 0x3B82A6U : 0x122645U;
        uint32_t sky_low = t->light_ui ? 0xF5B982U : 0x2F4668U;

        for (int y = 0; y < h; y++) {
            uint32_t c;
            if (y < horizon / 2) c = lerp_rgb(sky_top, sky_mid, y, horizon / 2);
            else if (y < horizon) c = lerp_rgb(sky_mid, sky_low, y - horizon / 2, horizon - horizon / 2);
            else c = lerp_rgb(0x16263DU, 0x0B1322U, y - horizon, h - horizon);
            uint32_t* row = &wallbuf[(uint32_t)y * (uint32_t)w];
            for (int x = 0; x < w; x++) row[x] = c;
        }

        /* Halo lunaire discret + lune */
        int mx = (w * 74) / 100, my = (h * 22) / 100;
        for (int dy = -92; dy <= 92; dy++) {
            int py = my + dy; if (py < 0 || py >= h) continue;
            uint32_t* row = &wallbuf[(uint32_t)py * (uint32_t)w];
            for (int dx = -92; dx <= 92; dx++) {
                int px = mx + dx; if (px < 0 || px >= w) continue;
                int d2 = dx * dx + dy * dy;
                if (d2 <= 28 * 28) row[px] = 0xEEF6FFU;
                else if (d2 <= 92 * 92) {
                    int a = 55 - (d2 * 55) / (92 * 92);
                    row[px] = blend_rgb(row[px], 0x93C5FDU, a);
                }
            }
        }

        /* Etoiles discretes */
        uint32_t rng = 0xC0A11009U;
        for (int i = 0; i < 95; i++) {
            rng = rng * 1664525U + 1013904223U;
            int sx = (int)((rng >> 8) % (uint32_t)w);
            rng = rng * 1664525U + 1013904223U;
            int sy = (int)((rng >> 8) % (uint32_t)(horizon - 40));
            uint32_t sc = (i % 5 == 0) ? 0xFFFFFFU : ((i % 3 == 0) ? 0xBAE6FDU : 0x94A3B8U);
            wallbuf[(uint32_t)sy * (uint32_t)w + (uint32_t)sx] = sc;
            if (i % 9 == 0 && sx + 1 < w && sy + 1 < h) {
                wallbuf[(uint32_t)sy * (uint32_t)w + (uint32_t)(sx + 1)] = 0xCBD5E1U;
            }
        }

        /* 3 chaines de montagnes superposees */
        uint32_t c_m1 = lerp_rgb(0x1E3554U, t->accent, 1, 6);
        uint32_t c_m2 = 0x132238U;
        uint32_t c_m3 = 0x0B1526U;
        for (int x = 0; x < w; x++) {
            int y1 = ridge_height(x, horizon + 18, 128, 340, 34, 96, 40);
            int y2 = ridge_height(x, horizon + 58, 108, 270, 26, 78, 130);
            int y3 = ridge_height(x, lake_y + 12,  76, 210, 18, 56, 220);
            for (int y = (y1 < 0 ? 0 : y1); y < lake_y && y < h; y++) {
                uint32_t* p = &wallbuf[(uint32_t)y * (uint32_t)w + (uint32_t)x];
                if (y >= y3) *p = c_m3;
                else if (y >= y2) *p = c_m2;
                else *p = lerp_rgb(c_m1, 0x162942U, y - y1, 140);
            }
            /* Reflet doux dans le lac */
            for (int y = lake_y; y < h; y++) {
                int src_y = lake_y - (y - lake_y) / 2;
                if (src_y < 0) src_y = 0;
                uint32_t col = wallbuf[(uint32_t)src_y * (uint32_t)w + (uint32_t)x];
                uint32_t out = blend_rgb(0x091322U, col, 110);
                if ((y & 3) == 0) out = blend_rgb(out, t->accent, 18);
                wallbuf[(uint32_t)y * (uint32_t)w + (uint32_t)x] = out;
            }
        }
    } else if (g_wall_id == 1) {
        /* 1: Aurore boreale */
        for (int y = 0; y < h; y++) {
            uint32_t base = lerp_rgb(0x050A16U, 0x0C1C2FU, y, h);
            uint32_t* row = &wallbuf[(uint32_t)y * (uint32_t)w];
            for (int x = 0; x < w; x++) {
                int band1 = (h * 34) / 100 + tri_wave(x + 90, 520) / 3 - 45;
                int band2 = (h * 46) / 100 - tri_wave(x + 210, 640) / 3 + 25;
                int d1 = y - band1; if (d1 < 0) d1 = -d1;
                int d2 = y - band2; if (d2 < 0) d2 = -d2;
                uint32_t c = base;
                if (d1 < 110) c = blend_rgb(c, 0x10B981U, (110 - d1) * 125 / 110);
                if (d2 < 95)  c = blend_rgb(c, 0x38BDF8U, (95 - d2) * 100 / 95);
                if (d2 < 45)  c = blend_rgb(c, 0xA78BFAU, (45 - d2) * 75 / 45);
                row[x] = c;
            }
        }
        for (int x = 0; x < w; x++) {
            int y3 = ridge_height(x, (h * 84) / 100, 68, 220, 22, 44, 70);
            for (int y = (y3 < 0 ? 0 : y3); y < h; y++) wallbuf[(uint32_t)y * (uint32_t)w + (uint32_t)x] = 0x060D16U;
        }
    } else if (g_wall_id == 2) {
        /* 2: Grille Pro architecturale */
        for (int y = 0; y < h; y++) {
            uint32_t c = lerp_rgb(t->bg_top, t->bg_bot, y, h);
            uint32_t* row = &wallbuf[(uint32_t)y * (uint32_t)w];
            for (int x = 0; x < w; x++) {
                if ((x % 40) == 0 || (y % 40) == 0) row[x] = blend_rgb(c, t->accent, 22);
                else row[x] = c;
            }
        }
    } else {
        /* 3: Uni Sobre degrade */
        for (int y = 0; y < h; y++) {
            uint32_t c = lerp_rgb(t->bg_top, t->bg_bot, y, h);
            uint32_t* row = &wallbuf[(uint32_t)y * (uint32_t)w];
            for (int x = 0; x < w; x++) row[x] = c;
        }
    }
}

static inline void fast_copy32(uint32_t* dst, const uint32_t* src, uint32_t count) {
    __asm__ volatile ("rep movsl" : "+D"(dst), "+S"(src), "+c"(count) : : "memory");
}

static int prev_cx = -1, prev_cy = -1;

void fb_blit_wallpaper(int taskbar_h) {
    if (!g_graphic) return;
    if (g_wall_dirty) render_wallpaper_cache();
    uint32_t max_y = g_fb.height;
    if (taskbar_h > 0 && (uint32_t)taskbar_h < max_y) max_y -= (uint32_t)taskbar_h;
    fast_copy32(backbuf, wallbuf, g_fb.width * max_y);
}

void fb_put_pixel(int x, int y, uint32_t rgb) {
    if (!g_graphic || x < 0 || y < 0 || (uint32_t)x >= g_fb.width || (uint32_t)y >= g_fb.height) return;
    backbuf[(uint32_t)y * g_fb.width + (uint32_t)x] = rgb;
}

void fb_blit_row(int x, int y, const uint32_t* src, int count) {
    if (!g_graphic || y < 0 || (uint32_t)y >= g_fb.height || count <= 0) return;
    if (x < 0) { src -= x; count += x; x = 0; }
    if (x + count > (int)g_fb.width) count = (int)g_fb.width - x;
    if (count <= 0) return;
    fast_copy32(&backbuf[(uint32_t)y * g_fb.width + (uint32_t)x], src, (uint32_t)count);
}

void fb_fill_rect(int x, int y, int w, int h, uint32_t rgb) {
    if (!g_graphic || w <= 0 || h <= 0) return;
    int x0 = (x < 0) ? 0 : x, y0 = (y < 0) ? 0 : y;
    int x1 = x + w; if (x1 > (int)g_fb.width) x1 = (int)g_fb.width;
    int y1 = y + h; if (y1 > (int)g_fb.height) y1 = (int)g_fb.height;
    for (int py = y0; py < y1; py++) {
        uint32_t* row = &backbuf[(uint32_t)py * g_fb.width];
        for (int px = x0; px < x1; px++) row[px] = rgb;
    }
}

void fb_stroke_rect(int x, int y, int w, int h, uint32_t rgb) {
    fb_fill_rect(x, y, w, 1, rgb); fb_fill_rect(x, y + h - 1, w, 1, rgb);
    fb_fill_rect(x, y, 1, h, rgb); fb_fill_rect(x + w - 1, y, 1, h, rgb);
}

void fb_fill_circle(int cx, int cy, int r, uint32_t rgb) {
    if (!g_graphic || r <= 0) return;
    int r2 = r * r;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= r2) fb_put_pixel(cx + dx, cy + dy, rgb);
        }
    }
}

void fb_fill_rounded_rect(int x, int y, int w, int h, int r, uint32_t rgb) {
    if (!g_graphic || w <= 0 || h <= 0) return;
    if (r <= 1) { fb_fill_rect(x, y, w, h, rgb); return; }
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    fb_fill_rect(x + r, y, w - 2 * r, h, rgb);
    fb_fill_rect(x, y + r, r, h - 2 * r, rgb);
    fb_fill_rect(x + w - r, y + r, r, h - 2 * r, rgb);
    int r2 = r * r;
    for (int dy = 0; dy < r; dy++) {
        for (int dx = 0; dx < r; dx++) {
            int ox = r - 1 - dx, oy = r - 1 - dy;
            if (ox * ox + oy * oy <= r2) {
                fb_put_pixel(x + dx, y + dy, rgb);
                fb_put_pixel(x + w - 1 - dx, y + dy, rgb);
                fb_put_pixel(x + dx, y + h - 1 - dy, rgb);
                fb_put_pixel(x + w - 1 - dx, y + h - 1 - dy, rgb);
            }
        }
    }
}

void fb_stroke_rounded_rect(int x, int y, int w, int h, int r, uint32_t rgb) {
    if (!g_graphic || w <= 2 || h <= 2) return;
    if (r <= 1) { fb_stroke_rect(x, y, w, h, rgb); return; }
    fb_fill_rect(x + r, y, w - 2 * r, 1, rgb);
    fb_fill_rect(x + r, y + h - 1, w - 2 * r, 1, rgb);
    fb_fill_rect(x, y + r, 1, h - 2 * r, rgb);
    fb_fill_rect(x + w - 1, y + r, 1, h - 2 * r, rgb);
    /* Coins legers */
    fb_put_pixel(x + 1, y + 1, rgb); fb_put_pixel(x + w - 2, y + 1, rgb);
    fb_put_pixel(x + 1, y + h - 2, rgb); fb_put_pixel(x + w - 2, y + h - 2, rgb);
}

void fb_fill_gradient(int x, int y, int w, int h, uint32_t c_top, uint32_t c_bot) {
    if (!g_graphic || h <= 0) return;
    for (int dy = 0; dy < h; dy++) fb_fill_rect(x, y + dy, w, 1, lerp_rgb(c_top, c_bot, dy, h));
}

void fb_draw_char(int px, int py, char c, uint32_t fg, uint32_t bg, int transparent) {
    if (!g_graphic) return;
    if ((uint8_t)c < 32 || (uint8_t)c > 126) c = '?';
    const uint8_t* rows = font8x8[(uint8_t)(c - 32)];
    for (int r = 0; r < 8; r++) {
        for (int col = 0; col < 8; col++) {
            if (rows[r] & (0x80U >> col)) fb_put_pixel(px + col, py + r, fg);
            else if (!transparent)        fb_put_pixel(px + col, py + r, bg);
        }
    }
}

void fb_draw_char_scaled(int px, int py, char c, uint32_t fg, int scale) {
    if (!g_graphic) return;
    if ((uint8_t)c < 32 || (uint8_t)c > 126) c = '?';
    const uint8_t* rows = font8x8[(uint8_t)(c - 32)];
    for (int r = 0; r < 8; r++) {
        for (int col = 0; col < 8; col++) {
            if (rows[r] & (0x80U >> col)) fb_fill_rect(px + col * scale, py + r * scale, scale, scale, fg);
        }
    }
}

void fb_draw_text(int px, int py, const char* s, uint32_t fg) {
    while (*s) { fb_draw_char(px, py, *s++, fg, 0, 1); px += 8; }
}

void fb_draw_text_scaled(int px, int py, const char* s, uint32_t fg, int scale) {
    while (*s) { fb_draw_char_scaled(px, py, *s++, fg, scale); px += 8 * scale; }
}

void fb_draw_logo(int cx, int cy, int scale) {
    const theme_t* t = fb_theme();
    int ox = cx - (12 * scale) / 2;
    int oy = cy - (12 * scale) / 2;
    for (int r = 0; r < 12; r++) {
        for (int c = 0; c < 12; c++) {
            char ch = logo_grid[r][c];
            if (ch == '#')      fb_fill_rect(ox + c * scale, oy + r * scale, scale, scale, t->accent);
            else if (ch == '.') fb_fill_rect(ox + c * scale, oy + r * scale, scale, scale, t->ok);
            else if (ch == 'C') fb_fill_rect(ox + c * scale, oy + r * scale, scale, scale, 0xF8FAFCU);
            else if (ch == '=') fb_fill_rect(ox + c * scale, oy + r * scale, scale, scale, t->muted);
        }
    }
}

void fb_draw_icon(int icon_id, int x, int y, int scale) {
    if (icon_id < 0 || icon_id >= 8) return;
    for (int r = 0; r < 12; r++) {
        for (int c = 0; c < 12; c++) {
            char ch = app_icons[icon_id][r][c];
            if (ch == ' ') continue;
            uint32_t col = icon_color(ch);
            if (col != 0xFFFFFFFFU) fb_fill_rect(x + c * scale, y + r * scale, scale, scale, col);
        }
    }
}

void fb_draw_cursor(int mx, int my) {
    prev_cx = mx;
    prev_cy = my;
    for (int r = 0; r < 14; r++) {
        int py = my + r;
        if (py < 0 || (uint32_t)py >= g_fb.height) continue;
        for (int c = 0; c < 12; c++) {
            char ch = cursor_sprite[r][c];
            if (ch == ' ') continue;
            int px = mx + c;
            if (px < 0 || (uint32_t)px >= g_fb.width) continue;
            volatile uint32_t* dst = (volatile uint32_t*)(g_fb.addr + (uint32_t)py * g_fb.pitch);
            dst[px] = (ch == '#') ? 0x090D14U : 0xF8FAFCU;
        }
    }
}

void fb_present_rect(int x, int y, int w, int h) {
    if (!g_graphic || w <= 0 || h <= 0) return;
    int x0 = (x < 0) ? 0 : x, y0 = (y < 0) ? 0 : y;
    int x1 = x + w; if (x1 > (int)g_fb.width) x1 = (int)g_fb.width;
    int y1 = y + h; if (y1 > (int)g_fb.height) y1 = (int)g_fb.height;
    int rw = x1 - x0;
    if (rw <= 0) return;
    for (int py = y0; py < y1; py++) {
        uint32_t* dst = (uint32_t*)(g_fb.addr + (uint32_t)py * g_fb.pitch) + x0;
        const uint32_t* src = &backbuf[(uint32_t)py * g_fb.width + (uint32_t)x0];
        fast_copy32(dst, src, (uint32_t)rw);
    }
}

void fb_move_cursor_fast(int mx, int my) {
    if (!g_graphic) return;
    /* Restaure instantanement les 14x12 px sous l'ancien curseur depuis backbuf */
    if (prev_cx >= 0 && prev_cy >= 0) {
        fb_present_rect(prev_cx, prev_cy, 12, 14);
    }
    /* Dessine directement le nouveau curseur en VRAM (zero copie 3 Mo !) */
    fb_draw_cursor(mx, my);
}

void fb_present(void) {
    if (!g_graphic) return;
    for (uint32_t y = 0; y < g_fb.height; y++) {
        uint32_t* dst = (uint32_t*)(g_fb.addr + y * g_fb.pitch);
        const uint32_t* src = &backbuf[y * g_fb.width];
        fast_copy32(dst, src, g_fb.width);
    }
}

void kset_color(uint32_t rgb, uint8_t attr) {
    vga_attr = attr;
    if (g_graphic) desktop_term_set_color(rgb);
}

void kputc(char c) {
    serial_putc(c);
    if (g_graphic) { desktop_term_putc(c); return; }
    if (c == '\n') { vga_col = 0; vga_row++; }
    else if (c == '\b') { if (vga_col > 0) { vga_col--; VGA_MEM[vga_row * 80 + vga_col] = ((uint16_t)vga_attr << 8) | ' '; } }
    else { VGA_MEM[vga_row * 80 + vga_col] = ((uint16_t)vga_attr << 8) | (uint8_t)c; if (++vga_col >= 80) { vga_col = 0; vga_row++; } }
    if (vga_row >= 25) vga_row = 24;
}

void kputs(const char* s) { while (*s) kputc(*s++); }
void kput_u32(uint32_t v) { char b[16]; kuitoa(v, b); kputs(b); }
void kput_hex(uint32_t v) { char b[16]; kuitoa_hex(v, b); kputs(b); }
