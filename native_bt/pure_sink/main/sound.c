/* Deep bass and loudness, computed right on the output samples.
 *
 * Bass: one low shelf per channel (state-variable form, exact enough for 20 Hz at 192 kHz in single precision).
 * Loudness: the volume plus SOUND_LOUD_DB, as long as the loudest peak of this song still fits below full scale. The level therefore moves
 * once, when a louder song starts, and then holds still: nothing works on single beats and nothing clips. A song peak is forgotten 45 s
 * after it was last nearly reached, at 0.5 dB per second. */
#include "sound.h"

#include <math.h>
#include <string.h>

#define BLOCK 96         /* frames at a time */
#define LEVEL_TOP 0.97f  /* -0.26 dBFS */

/* sound_lx6.S */
float sound_low(const int32_t *in, float *out, int frames, const float k[5], float s[4]);
void sound_gain(const float *in, int32_t *out, int pairs, const float g[2]);

static struct {
    unsigned rate;
    float k[5], s[4]; /* shelf: coefficients, two states per channel */
    float loud;
    float song, hold; /* loudest peak (1 = full scale), seconds it still holds */
    float now;        /* gain of the last sample */
} z;
static float work[2 * BLOCK];

static bool prepare(unsigned rate) {
    if (z.rate == rate) return true;
    if (!rate) return false;
    const float a = powf(10.0f, SOUND_BASS_DB / 40.0f), g = tanf(3.14159265f * SOUND_BASS_HZ / (float)rate) / sqrtf(a), q = 1.41421356f;
    const float a1 = 1.0f / (1.0f + g * (g + q)), m1 = q * (a - 1.0f), m2 = a * a - 1.0f;
    z.k[0] = 2.0f * a1 - 1.0f;
    z.k[1] = 2.0f * g * a1;
    z.k[2] = g;
    z.k[3] = 0.5f * (m1 + m2 * g);
    z.k[4] = m2;
    memset(z.s, 0, sizeof(z.s));
    z.loud = powf(10.0f, SOUND_LOUD_DB / 20.0f);
    z.now = 0.0f;
    z.rate = rate;
    return true;
}

static void block(int32_t *io, int n, float volume) {
    const float peak = sound_low(io, work, n, z.k, z.s) * 0x1p-31f, seconds = (float)n / (float)z.rate;
    for (unsigned i = 0; i < 4; ++i)
        if (fabsf(z.s[i]) < 1e-3f) z.s[i] = 0.0f; /* a silent stream ends in exact zeros */
    if (peak > z.song) z.song = peak;
    if (peak > 0.84f * z.song) z.hold = 45.0f;
    else if (z.hold > 0.0f) z.hold -= seconds;
    else z.song *= 1.0f - 0.0576f * seconds;
    float gain = volume * z.loud;
    if (z.song * gain > LEVEL_TOP) gain = LEVEL_TOP / z.song;
    const float most = z.now * (1.0f + 6.0f * seconds) + 1e-4f; /* up by at most 50 dB per second */
    if (gain > most) gain = most;
    int pairs = n / 2, ramp = pairs;
    if (peak * z.now > LEVEL_TOP) { /* down: the new gain is reached before the first sample that would not fit any more */
        const float fits = LEVEL_TOP / z.now * 0x1p31f;
        for (ramp = 0; ramp < pairs; ++ramp) {
            const float *const f = work + 4 * ramp;
            if (fabsf(f[0]) > fits || fabsf(f[1]) > fits || fabsf(f[2]) > fits || fabsf(f[3]) > fits) break;
        }
    }
    const float first[2] = {z.now * 0x1p-15f, ramp ? (gain - z.now) * 0x1p-15f / (float)ramp : 0.0f}, then[2] = {gain * 0x1p-15f, 0.0f};
    if (ramp) sound_gain(work, io, ramp, first);
    if (ramp < pairs) sound_gain(work + 4 * ramp, io + 4 * ramp, pairs - ramp, then);
    z.now = gain;
}
static void run(int32_t *frames, int count, float volume) {
    for (int n; count > 0; count -= n, frames += 2 * n) {
        n = count < BLOCK ? count : BLOCK;
        block(frames, n, volume);
    }
}
const audio_out_stage_t sound_stage = {"bass + loudness", prepare, run};
