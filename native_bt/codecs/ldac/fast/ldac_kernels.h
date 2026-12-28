/* LDAC decoder: the inner loops. ldac_kernels.c has portable versions; on the Xtensa LX6 (ESP32) ldac_loops_lx6.S and ldac_fft_lx6.S
 * replace them with the same operations scheduled for that pipeline (bit-identical output). */
#ifndef LDAC_KERNELS_H
#define LDAC_KERNELS_H
#include <stdint.h>

#if defined(__XTENSA__)
#define LDAC_LX6 1
#else
#define LDAC_LX6 0
#endif
#define LDAC_QUS 34                          /* quantization units of a channel */

/* One channel's units: scale factor, word length index, word length index of the residual (offsets are used by the assembly). */
typedef struct { int8_t sf[36], wl[36], rl[36]; } ldac_qu_t;
/* Spectrum reader (field order is used by the assembly). The bit buffer holds big-endian words and 10 words of zeros behind the frame;
 * reading stops before a unit that starts behind `limit`. */
typedef struct {
    const uint32_t *bits;
    uint32_t pos, limit;
    const ldac_qu_t *qu;
    int32_t qus;
    float *out;                              /* line 0; every second float. The float two before it is read and written back. */
} ldac_spec_t;
/* Reads and dequantizes all units; out is left behind the last line. Returns 0, or 1 for an invalid code or a frame that is too short. */
int ldac_spec_run(ldac_spec_t *s);
/* Adds the residual of the units that have one (rl > 0); step: float bits for scale factor and quantizer, see ldac_rstep. */
int ldac_residual_run(ldac_spec_t *s, uint32_t step);

/* Inverse transform of N lines: spec (every second float) -> work (N floats). tab: ldac_tab_N, order: ldac_order. */
void ldac_fft_128(const float *spec, float *work, const float *tab, const uint8_t *order);
void ldac_fft_256(const float *spec, float *work, const float *tab, const uint8_t *order);
/* Last rotation, window, overlap-add and conversion to 32-bit PCM (every second word). overlap: N/2 floats. */
void ldac_synth(const float *work, const float *tab, float *overlap, int32_t *pcm, int n);

/* 32 bits from bit position pos on */
static inline __attribute__((always_inline)) uint32_t ldac_peek32(const uint32_t *bits, uint32_t pos)
{
    const uint32_t *const w = bits + (pos >> 5), hi = w[0], lo = w[1];
#if LDAC_LX6
    uint32_t v; __asm__("ssl %1\n\tsrc %0, %2, %3" : "=&a"(v) : "a"(pos), "a"(hi), "a"(lo)); return v;
#else
    return pos & 31 ? hi << (pos & 31) | lo >> (32 - (pos & 31)) : hi;
#endif
}
#endif
