/* drivers/ac97.c — Pilote Carte Son Numerique Intel AC'97 (PCM 48kHz Stereo Doux) */
#include "types.h"

#define AC97_NAM_RESET      0x00U
#define AC97_NAM_MASTER_VOL 0x02U
#define AC97_NAM_PCM_VOL    0x18U
#define AC97_NAM_EXT_CTRL   0x2AU
#define AC97_NAM_FRONT_RATE 0x2CU

#define AC97_NABM_PO_BDBAR  0x10U
#define AC97_NABM_PO_LVI    0x15U
#define AC97_NABM_PO_SR     0x16U
#define AC97_NABM_PO_CR     0x1BU
#define AC97_NABM_GLOB_CNT  0x2CU

typedef struct {
    uint32_t addr;
    uint16_t len;
    uint16_t flags;
} __attribute__((packed)) ac97_bdl_entry_t;

static uint16_t nam_base  = 0;
static uint16_t nabm_base = 0;
static int      ac97_ok   = 0;

/* 32 descripteurs DMA + buffer PCM 48kHz stereo (~0.7s de son haute qualite) */
#define AC97_SAMPLES 262144
static ac97_bdl_entry_t bdl[32] __attribute__((aligned(16)));
static int16_t pcm_buf[AC97_SAMPLES * 2] __attribute__((aligned(16)));

/* Table de sinus 256 entrees (onde pure sans aucun gresillement carre) */
static int16_t sin_tab[256];

static void build_sin_table(void) {
    /* Approximation parabolique ultra-precise d'un sinus [-32000, +32000] */
    for (int i = 0; i < 256; i++) {
        int x = (i < 128) ? i : (i - 128);
        int y = (x * (128 - x)) * 8; /* max = 64*64*8 = 32768 */
        if (y > 32000) y = 32000;
        sin_tab[i] = (int16_t)((i < 128) ? y : -y);
    }
}

static inline void outw_io(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

static inline uint16_t inw_io(uint16_t port) {
    uint16_t ret;
    __asm__ volatile ("inw %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

int ac97_init(void) {
    ac97_ok = 0;
    const pci_dev_t* dev = pci_find_device(0x04, 0x01);
    if (!dev) return -1;

    nam_base  = (uint16_t)(dev->bar[0] & 0xFFFCU);
    nabm_base = (uint16_t)(dev->bar[1] & 0xFFFCU);
    if (nam_base == 0 || nabm_base == 0) return -2;

    pci_enable_bus_master(dev);
    build_sin_table();

    /* Sortir le controleur AC97 du reset et activer les canaux PCM */
    outl(nabm_base + AC97_NABM_GLOB_CNT, 0x00000002U);
    for (int w = 0; w < 5000; w++) io_wait();
    outw_io(nam_base + AC97_NAM_RESET, 0x0001U);
    for (int w = 0; w < 5000; w++) io_wait();

    /* Regler volume Master et PCM au maximum (0x0000 = 0dB attenuation) */
    outw_io(nam_base + AC97_NAM_MASTER_VOL, 0x0000U);
    outw_io(nam_base + AC97_NAM_PCM_VOL,    0x0000U);

    /* Activer le taux d'echantillonnage variable (VRA) a 48000 Hz */
    uint16_t ext = inw_io(nam_base + AC97_NAM_EXT_CTRL);
    outw_io(nam_base + AC97_NAM_EXT_CTRL, (uint16_t)(ext | 1U));
    outw_io(nam_base + AC97_NAM_FRONT_RATE, 48000U);

    ac97_ok = 1;
    return 0;
}

int ac97_is_ready(void) { return ac97_ok; }

void ac97_set_hw_volume(int vol_percent) {
    if (!ac97_ok) return;
    if (vol_percent <= 0) {
        outw_io(nam_base + AC97_NAM_MASTER_VOL, 0x8000U); /* Mute materiel */
        return;
    }
    /* Attenuation AC97: 0 = max, 31 = min */
    uint16_t att = (uint16_t)(((100 - vol_percent) * 24) / 100);
    uint16_t reg = (uint16_t)((att << 8) | att);
    outw_io(nam_base + AC97_NAM_MASTER_VOL, reg);
}

/* Joue un accord polyphonique doux (jusqu'a 4 notes simultanees) avec fondu naturel */
void ac97_play_chord(const uint32_t* freqs, int count, uint32_t duration_ms, int vol_percent) {
    if (!ac97_ok || vol_percent <= 0 || count <= 0) return;
    outw_io(nam_base + AC97_NAM_FRONT_RATE, 48000U);

    uint32_t total_samples = (48000U * duration_ms) / 1000U;
    if (total_samples > AC97_SAMPLES) total_samples = AC97_SAMPLES;
    if (total_samples < 480U) total_samples = 480U;

    uint32_t phase[4] = {0, 0, 0, 0};
    uint32_t step[4]  = {0, 0, 0, 0};
    if (count > 4) count = 4;
    for (int c = 0; c < count; c++) {
        step[c] = (freqs[c] * 256U * 256U) / 48000U;
    }

    uint32_t attack  = total_samples / 10U; /* Fondu d'entree doux 10% */
    uint32_t release = total_samples / 3U;  /* Fondu de sortie long 33% (effet piano/cloche) */

    for (uint32_t i = 0; i < total_samples; i++) {
        int32_t mix = 0;
        for (int c = 0; c < count; c++) {
            if (freqs[c] == 0) continue;
            uint8_t idx = (uint8_t)((phase[c] >> 8) & 0xFFU);
            mix += sin_tab[idx];
            phase[c] += step[c];
        }
        mix /= count;

        /* Enveloppe ADSR douce pour supprimer tout clic */
        int32_t env = 256;
        if (i < attack) {
            env = (int32_t)((i * 256U) / attack);
        } else if (i > (total_samples - release)) {
            uint32_t rem = total_samples - i;
            env = (int32_t)((rem * 256U) / release);
        }

        int32_t sample = (mix * env * vol_percent) / (256 * 120);
        if (sample > 32000) sample = 32000;
        if (sample < -32000) sample = -32000;

        pcm_buf[i * 2]     = (int16_t)sample; /* Canal Gauche */
        pcm_buf[i * 2 + 1] = (int16_t)sample; /* Canal Droit */
    }

    /* Reset du moteur DMA PCM Out */
    outb(nabm_base + AC97_NABM_PO_CR, 0x02U);
    for (int t = 0; t < 10000; t++) {
        if (!(inb(nabm_base + AC97_NABM_PO_CR) & 0x02U)) break;
    }

    /* Decouper en blocs DMA de 2048 echantillons (4096 mots 16-bit) */
    uint32_t chunk_samples = 2048U;
    uint32_t num_blocks = (total_samples + chunk_samples - 1U) / chunk_samples;
    if (num_blocks > 32U) num_blocks = 32U;

    for (uint32_t b = 0; b < num_blocks; b++) {
        uint32_t off = b * chunk_samples;
        uint32_t rem = total_samples - off;
        if (rem > chunk_samples) rem = chunk_samples;
        bdl[b].addr  = (uint32_t)&pcm_buf[off * 2U];
        bdl[b].len   = (uint16_t)(rem * 2U); /* Nombre d'echantillons 16-bit (L+R) */
        bdl[b].flags = 0;
    }

    outl(nabm_base + AC97_NABM_PO_BDBAR, (uint32_t)bdl);
    outb(nabm_base + AC97_NABM_PO_LVI, (uint8_t)(num_blocks - 1U));
    outw_io(nabm_base + AC97_NABM_PO_SR, 0x1CU); /* Nettoyer flags statut */
    outb(nabm_base + AC97_NABM_PO_CR, 0x01U);   /* Demarrer lecture DMA */
}

void ac97_play_raw_pcm(const int16_t* samples, uint32_t num_samples, int channels, int vol_percent) {
    if (!ac97_ok || !samples || num_samples == 0 || vol_percent <= 0) return;
    if (num_samples > AC97_SAMPLES) num_samples = AC97_SAMPLES;

    for (uint32_t i = 0; i < num_samples; i++) {
        int32_t l = (channels == 2) ? samples[i * 2] : samples[i];
        int32_t r = (channels == 2) ? samples[i * 2 + 1] : samples[i];
        l = (l * vol_percent) / 100;
        r = (r * vol_percent) / 100;
        if (l > 32000) l = 32000;
        if (l < -32000) l = -32000;
        if (r > 32000) r = 32000;
        if (r < -32000) r = -32000;
        pcm_buf[i * 2]     = (int16_t)l;
        pcm_buf[i * 2 + 1] = (int16_t)r;
    }

    outb(nabm_base + AC97_NABM_PO_CR, 0x02U);
    for (int t = 0; t < 10000; t++) {
        if (!(inb(nabm_base + AC97_NABM_PO_CR) & 0x02U)) break;
    }

    uint32_t chunk_samples = 2048U;
    uint32_t num_blocks = (num_samples + chunk_samples - 1U) / chunk_samples;
    if (num_blocks > 32U) num_blocks = 32U;

    for (uint32_t b = 0; b < num_blocks; b++) {
        uint32_t off = b * chunk_samples;
        uint32_t rem = num_samples - off;
        if (rem > chunk_samples) rem = chunk_samples;
        bdl[b].addr  = (uint32_t)&pcm_buf[off * 2U];
        bdl[b].len   = (uint16_t)(rem * 2U);
        bdl[b].flags = 0;
    }

    outl(nabm_base + AC97_NABM_PO_BDBAR, (uint32_t)bdl);
    outb(nabm_base + AC97_NABM_PO_LVI, (uint8_t)(num_blocks - 1U));
    outw_io(nabm_base + AC97_NAM_PCM_VOL, 0x0000U);
    outw_io(nabm_base + AC97_NABM_PO_SR, 0x1CU);
    outb(nabm_base + AC97_NABM_PO_CR, 0x01U);
}

void ac97_stop(void) {
    if (!ac97_ok) return;
    outb(nabm_base + AC97_NABM_PO_CR, 0x00U);
}

void ac97_play_wav_offset(const int16_t* samples, uint32_t total_samples, uint32_t start_sample, uint32_t rate, int channels, int vol_percent) {
    if (!ac97_ok || !samples || start_sample >= total_samples || vol_percent <= 0) return;
    outw_io(nam_base + AC97_NAM_FRONT_RATE, (uint16_t)(rate > 0 ? rate : 48000U));
    uint32_t rem_samples = total_samples - start_sample;
    if (rem_samples > AC97_SAMPLES) rem_samples = AC97_SAMPLES;

    const int16_t* src = samples + (start_sample * (uint32_t)(channels == 2 ? 2 : 1));
    for (uint32_t i = 0; i < rem_samples; i++) {
        int32_t l = (channels == 2) ? src[i * 2] : src[i];
        int32_t r = (channels == 2) ? src[i * 2 + 1] : src[i];
        l = (l * vol_percent) / 100;
        r = (r * vol_percent) / 100;
        if (l > 32000) l = 32000;
        if (l < -32000) l = -32000;
        if (r > 32000) r = 32000;
        if (r < -32000) r = -32000;
        pcm_buf[i * 2]     = (int16_t)l;
        pcm_buf[i * 2 + 1] = (int16_t)r;
    }

    outb(nabm_base + AC97_NABM_PO_CR, 0x02U);
    for (int t = 0; t < 10000; t++) {
        if (!(inb(nabm_base + AC97_NABM_PO_CR) & 0x02U)) break;
    }

    uint32_t chunk_samples = 4096U;
    uint32_t num_blocks = (rem_samples + chunk_samples - 1U) / chunk_samples;
    if (num_blocks > 32U) num_blocks = 32U;

    for (uint32_t b = 0; b < num_blocks; b++) {
        uint32_t off = b * chunk_samples;
        uint32_t rem = rem_samples - off;
        if (rem > chunk_samples) rem = chunk_samples;
        bdl[b].addr  = (uint32_t)&pcm_buf[off * 2U];
        bdl[b].len   = (uint16_t)(rem * 2U);
        bdl[b].flags = 0;
    }

    outl(nabm_base + AC97_NABM_PO_BDBAR, (uint32_t)bdl);
    outb(nabm_base + AC97_NABM_PO_LVI, (uint8_t)(num_blocks - 1U));
    outw_io(nam_base + AC97_NAM_PCM_VOL, 0x0000U);
    outw_io(nabm_base + AC97_NABM_PO_SR, 0x1CU);
    outb(nabm_base + AC97_NABM_PO_CR, 0x01U);
}
