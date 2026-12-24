/* drivers/pcspeaker.c — Mixeur Audio Hybride (AC'97 Polyphonique Doux + Fallback PCSPK) */
#include "types.h"

static int audio_volume = 75;
static int audio_muted  = 0;
static int audio_output = 0; /* 0 = auto (AC97 prioritaire), 1 = pcspk, 2 = aux (AC97) */

static void speaker_delay(uint32_t ticks) {
    uint32_t start = pit_ticks();
    while ((pit_ticks() - start) < ticks) {
        __asm__ volatile ("hlt");
    }
}

void audio_set_volume(int vol) {
    if (vol < 0) vol = 0;
    if (vol > 100) vol = 100;
    audio_volume = vol;
    ac97_set_hw_volume(audio_muted ? 0 : audio_volume);
}

int audio_get_volume(void) { return audio_volume; }

void audio_set_mute(int mute) {
    audio_muted = mute ? 1 : 0;
    ac97_set_hw_volume(audio_muted ? 0 : audio_volume);
}

int audio_is_muted(void) { return audio_muted; }

void audio_set_output(int out) {
    if (out >= 0 && out <= 2) audio_output = out;
}

int audio_get_output(void) { return audio_output; }

void pcspeaker_tone(uint32_t freq_hz, uint32_t duration_ticks) {
    if (audio_muted || audio_volume <= 0 || freq_hz == 0) {
        speaker_delay(duration_ticks);
        return;
    }
    if (ac97_is_ready() && audio_output != 1) {
        uint32_t f[1] = { freq_hz };
        ac97_play_chord(f, 1, duration_ticks * 12U, audio_volume);
        speaker_delay(duration_ticks);
        return;
    }
    uint32_t div = 1193180U / freq_hz;
    if (div == 0) div = 1;
    outb(0x43, 0xB6);
    outb(0x42, (uint8_t)(div & 0xFFU));
    outb(0x42, (uint8_t)((div >> 8) & 0xFFU));
    uint8_t tmp = inb(0x61);
    if ((tmp & 3U) != 3U) outb(0x61, (uint8_t)(tmp | 3U));
    speaker_delay(duration_ticks);
    outb(0x61, (uint8_t)(inb(0x61) & ~3U));
}

void pcspeaker_notify(void) {
    if (audio_muted || audio_volume <= 0) return;
    if (ac97_is_ready() && audio_output != 1) {
        uint32_t chord[] = { 523U, 659U, 784U, 1046U }; /* Accord Do Majeur doux */
        ac97_play_chord(chord, 4, 320U, audio_volume);
        return;
    }
    pcspeaker_tone(1046U, 4U);
}

void audio_play_sfx(const char* name) {
    if (audio_muted || audio_volume <= 0) return;

    if (ac97_is_ready() && audio_output != 1) {
        if (kstrcmp(name, "startup") == 0) {
            /* Carillon d'accueil harmonieux en 2 accords doux (Fa Maj7 -> Do Maj9) */
            uint32_t c1[] = { 349U, 440U, 523U, 659U };
            uint32_t c2[] = { 523U, 659U, 784U, 1174U };
            ac97_play_chord(c1, 4, 280U, audio_volume);
            speaker_delay(24U);
            ac97_play_chord(c2, 4, 520U, audio_volume);
            speaker_delay(30U);
        } else if (kstrcmp(name, "coin") == 0) {
            uint32_t c1[] = { 988U, 1976U };
            uint32_t c2[] = { 1319U, 2637U };
            ac97_play_chord(c1, 2, 90U, audio_volume);
            speaker_delay(8U);
            ac97_play_chord(c2, 2, 260U, audio_volume);
        } else if (kstrcmp(name, "laser") == 0) {
            uint32_t c1[] = { 880U, 440U };
            uint32_t c2[] = { 330U, 165U };
            ac97_play_chord(c1, 2, 80U, audio_volume);
            speaker_delay(6U);
            ac97_play_chord(c2, 2, 160U, audio_volume);
        } else if (kstrcmp(name, "error") == 0) {
            uint32_t c1[] = { 261U, 311U, 392U }; /* Accord mineur doux */
            ac97_play_chord(c1, 3, 300U, audio_volume);
        } else if (kstrcmp(name, "click") == 0) {
            uint32_t c1[] = { 1200U };
            ac97_play_chord(c1, 1, 25U, audio_volume);
        } else if (kstrcmp(name, "powerup") == 0) {
            uint32_t c1[] = { 440U, 554U, 659U };
            uint32_t c2[] = { 587U, 740U, 880U };
            uint32_t c3[] = { 659U, 830U, 987U, 1318U };
            ac97_play_chord(c1, 3, 140U, audio_volume);
            speaker_delay(12U);
            ac97_play_chord(c2, 3, 140U, audio_volume);
            speaker_delay(12U);
            ac97_play_chord(c3, 4, 340U, audio_volume);
        } else if (kstrcmp(name, "melody") == 0) {
            uint32_t n1[] = { 523U, 659U, 784U };
            uint32_t n2[] = { 587U, 740U, 880U };
            uint32_t n3[] = { 659U, 784U, 987U };
            uint32_t n4[] = { 523U, 659U, 1046U };
            ac97_play_chord(n1, 3, 240U, audio_volume); speaker_delay(22U);
            ac97_play_chord(n2, 3, 240U, audio_volume); speaker_delay(22U);
            ac97_play_chord(n3, 3, 280U, audio_volume); speaker_delay(26U);
            ac97_play_chord(n4, 3, 500U, audio_volume);
        } else {
            pcspeaker_notify();
        }
        return;
    }

    pcspeaker_tone(1046U, 4U);
}
