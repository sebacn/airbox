#include "tone.h"

#include <math.h>

#define LEFT_BOTH_HZ 440U
#define RIGHT_ONLY_HZ 660U
#define TABLE_BITS 8
#define TABLE_SIZE (1U << TABLE_BITS)

/* One sine period, plus one entry so interpolation can read past the end. */
static int16_t s_sine[TABLE_SIZE + 1U];

/* Integer only: this runs in the audio interrupt, and the default PlatformIO
 * build for this board does floating point in (slow) software. */
static int32_t sine(uint32_t phase)
{
    uint32_t index = phase >> (32 - TABLE_BITS);
    int32_t frac = (int32_t)((phase >> (32 - TABLE_BITS - 15)) & 0x7FFFU);
    int32_t a = s_sine[index];
    int32_t b = s_sine[index + 1U];
    return a + (((b - a) * frac) >> 15);
}

static uint32_t phase_step(const tone_t *t, uint32_t hz)
{
    return (uint32_t)(((uint64_t)hz << 32) / t->sample_rate);
}

void tone_init(tone_t *t, uint32_t sample_rate)
{
    for (uint32_t i = 0; i <= TABLE_SIZE; i++)
        s_sine[i] = (int16_t)lrintf(32767.0f * sinf(6.28318530718f * (float)i / (float)TABLE_SIZE));

    *t = (tone_t){0};
    t->sample_rate = sample_rate;
    tone_set_mode(t, TONE_BOTH);
}

void tone_set_mode(tone_t *t, tone_mode_t mode)
{
    t->step[0] = phase_step(t, LEFT_BOTH_HZ);
    /* Keep the old right pitch while it fades out, so the change is click-free. */
    if (mode == TONE_BOTH) {
        t->step[1] = phase_step(t, LEFT_BOTH_HZ);
        t->phase[1] = t->phase[0];
    } else if (mode == TONE_RIGHT) {
        t->step[1] = phase_step(t, RIGHT_ONLY_HZ);
    }
    t->target[0] = (mode == TONE_BOTH || mode == TONE_LEFT) ? TONE_AMPLITUDE : 0;
    t->target[1] = (mode == TONE_BOTH || mode == TONE_RIGHT) ? TONE_AMPLITUDE : 0;
}

void tone_render(tone_t *t, int16_t *out, size_t frames)
{
    for (size_t i = 0; i < frames; i++) {
        for (int ch = 0; ch < 2; ch++) {
            /* A step of 4 per sample gives a fade of about 26 ms at 32 kHz. */
            int32_t diff = t->target[ch] - t->level[ch];
            if (diff > 4) diff = 4;
            if (diff < -4) diff = -4;
            t->level[ch] += diff;

            *out++ = (int16_t)((sine(t->phase[ch]) * t->level[ch]) / 32767);
            t->phase[ch] += t->step[ch];
        }
    }
}
