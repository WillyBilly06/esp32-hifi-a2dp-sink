/* Part of the SSC decoder: inner loops of the synthesis. ssc_synth_kernels.c has portable versions; on the Xtensa LX6 (ESP32)
 * ssc_synth_lx6.S replaces them with the same operations scheduled for that pipeline.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#ifndef SSC_SYNTH_KERNELS_H
#define SSC_SYNTH_KERNELS_H
#include <stdint.h>

/* Inverse transform. A long block has 432 complex values (432 = 9 * 12 * 4), a short one 54 (9 * 6).
 *   first pass   rotation of the input pairs up[2 k s], down[-2 k s] (s: 1 long, 8 short), two radix-3 stages: 9 values per block
 *   long block   radix 3 and radix 4 in work, then radix 4 + last rotation + output
 *   short block  radix 3, radix 2 and last rotation in work, then the values go to their places */
#define SSC_LONG_TABLES (864 + 198 + 864)     /* first rotation, second pass, last rotation */
extern const float ssc_w3[10], ssc_long_tables[SSC_LONG_TABLES], ssc_short_tables[108 + 198];
extern const uint8_t ssc_order_long[48], ssc_order_short[6];
void ssc_fft_first(const float *up, const float *down, float *work, const float *rot, const uint8_t *order, int blocks);
void ssc_fft_long(float *work, const float *tab);
/* Third pass of a long block, steps k .. k + count - 1 (field order is used by the assembly) */
typedef struct {
    const float *work, *work2;                /* quarters 0 and 1, 2 and 3 */
    float *up0, *up1, *up3, *down0, *down1, *down3;    /* imaginary parts, rising, and negated real parts, falling, by quarter (up1: 1, 2; down1: 2, 1) */
    const float *post0, *post2;               /* last rotation, quarters 0 and 1, 2 and 3 */
    const float *w1, *w2, *w3;                /* input rotations: entries 4 k, 8 k, 12 k of the last rotation's table (modulo a quarter turn) */
    int32_t count;
} ssc_out_t;
/* names: quarter turns that are missing in w2 and w3 */
void ssc_fft_out_00(const ssc_out_t *p);
void ssc_fft_out_01(const ssc_out_t *p);
void ssc_fft_out_11(const ssc_out_t *p);
void ssc_fft_out_12(const ssc_out_t *p);
void ssc_fft_short(float *work, const float *tab);
void ssc_short_out(const float *work, float *frame, float *tail);
/* First 108 values of a block: the inner half of the window part lies mirrored in frame[54..107]; tail: 54 values for the next overlap. */
void ssc_overlap(float *frame, const float *tail, float *overlap);

/* Comb filter in place. steady: gain[0..2], n a multiple of 8, period >= 15. fade: 108 values from gain[0..2] to gain[3..5]. */
void ssc_comb(float *y, int period, int n, const float *gain);
void ssc_comb_fade(float *y, int old_period, int new_period, const float *gain);
/* Forward copy of n (a multiple of 6) values; the areas may overlap if to < from. */
void ssc_copy(float *to, const float *from, int n);
/* n a multiple of 8 */
void ssc_scale(float *x, int n, float gain);
/* Interleaved output, rounded to nearest (ties to even) and limited; n even. s32: 16-bit scale << 16. */
void ssc_out_s32(const float *l, const float *r, int32_t *pcm, int n);
void ssc_out_s16(const float *l, const float *r, int16_t *pcm, int n);
#endif
