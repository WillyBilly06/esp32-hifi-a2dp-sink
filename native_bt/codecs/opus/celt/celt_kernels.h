/* Opus decoder, CELT layer: inner loops. celt_kernels.c has portable versions; on the Xtensa LX6 (ESP32) celt_kernels_lx6.S replaces
 * them with the same arithmetic scheduled for that pipeline. Products of a 16-bit factor (Q15) and a 32-bit value are exact and rounded
 * down, sums wrap around, as in libopus 1.5.2 (BSD license, see celt_dec.c). */
#ifndef CELT_KERNELS_H
#define CELT_KERNELS_H
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "celt_tables.h"

/* bands; X, Y: 16-bit values */
void celt_rotate(celt_norm *x, int len, int stride, int c, int s);                                       /* exp_rotation1 */
void celt_scale(celt_norm *x, int n, int g, int shift);                                                  /* x = (g x + rounding) >> shift */
void celt_scale_to(celt_norm *to, const celt_norm *from, int n, int g);                                  /* to = g from >> 15 */
opus_val32 celt_dot(const celt_norm *x, const celt_norm *y, int n);
void celt_merge(celt_norm *x, celt_norm *y, int n, int mid, int left, int right, int shift_l, int shift_r); /* n even */
void celt_haar(celt_norm *x, int n0, int stride);
void celt_denormalise_band(celt_sig *f, const celt_norm *x, int n, int g, int shift);                    /* f = g x >> shift, shift >= -2 */

/* synthesis */
/* inverse MDCT of 2 n4 lines, stride apart, with the overlap of 120 values; n4: 480, 240, 120, 60 */
void celt_imdct(const celt_sig *in, int stride, celt_sig *out, int n4, const celt_tables_t *t);
/* its steps; size 0 .. 3 for n4 = 480, 240, 120, 60 */
void celt_turn_in(const celt_sig *up, const celt_sig *down, const opus_int16 *rot, const opus_int16 *rev, celt_sig *y, int step, int n4);
void celt_fft4(celt_sig *y, int count);                                                                  /* radix 4 without rotations */
void celt_fft2(celt_sig *y, int count);
void celt_turn4(celt_sig *y, int size, const opus_int16 *tw4);                                           /* size 0, 1 */
void celt_turn3(celt_sig *y, int size, const opus_int16 *tw3);
void celt_turn5(celt_sig *y, int size, const opus_int16 *tw5);
void celt_turn_out(celt_sig *y, int n4, const opus_int16 *rot);
void celt_overlap(celt_sig *x);

void celt_move(celt_sig *to, const celt_sig *from, int n);                                               /* to < from, n a multiple of 8 */
void celt_saturate(celt_sig *x, int n);
void celt_comb(celt_sig *x, int T, int n, int g0, int g1, int g2);                                       /* in place, T >= 15, n a multiple of 15 */
/* cross-fade with the window from period T0, gains g[0 .. 2] to T1, g[3 .. 5]; n = 120 */
void celt_comb_fade(celt_sig *x, int T0, int T1, int n, const int *g);
void celt_deemphasis_stereo(const celt_sig *x0, const celt_sig *x1, opus_int16 *pcm, int n, celt_sig *mem);
void celt_deemphasis(const celt_sig *x, opus_int16 *pcm, int step, int n, celt_sig *mem);                /* one channel, step 1 or 2 */
#endif
