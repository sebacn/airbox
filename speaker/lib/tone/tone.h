/* Stereo test-tone generator. No hardware dependencies, so it also runs on a PC. */
#ifndef TONE_H
#define TONE_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    TONE_BOTH,   /* 440 Hz on left and right */
    TONE_LEFT,   /* 440 Hz on left only */
    TONE_RIGHT,  /* 660 Hz on right only */
    TONE_SILENCE,
    TONE_MODE_COUNT
} tone_mode_t;

typedef struct {
    uint32_t sample_rate;
    uint32_t phase[2];
    uint32_t step[2];
    int32_t level[2];  /* current level, ramps towards target to avoid clicks */
    int32_t target[2];
} tone_t;

/* Peak sample value. 3277 is 10% of full scale (-20 dBFS). */
#define TONE_AMPLITUDE 3277

void tone_init(tone_t *t, uint32_t sample_rate);
void tone_set_mode(tone_t *t, tone_mode_t mode);

/* Writes `frames` interleaved L, R sample pairs. */
void tone_render(tone_t *t, int16_t *out, size_t frames);

#endif
