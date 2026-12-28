/* Part of the SSC decoder: inner loops of the band decoder. ssc_band_kernels.c has portable versions; on the Xtensa LX6 (ESP32)
 * ssc_bands_lx6.S replaces them with the same operations scheduled for that pipeline.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#ifndef SSC_BAND_KERNELS_H
#define SSC_BAND_KERNELS_H
#include <stdint.h>

/* exp_rotation1: turns the pairs (x[i], x[i + stride]) upwards and downwards. */
void ssc_rotate(float *x, int len, int stride, float c, float s);
/* x holds n integers: x[i] = g * x[i] */
void ssc_pulses(float *x, int n, float g);
/* sum[0] = y . x, sum[1] = y . y; n a multiple of 4 */
void ssc_products(const float *x, const float *y, int n, float *sum);
/* x, y = left * (mid * x - y), right * (mid * x + y); n a multiple of 4 */
void ssc_merge(float *x, float *y, int n, float mid, float left, float right);
/* to[i] = g * from[i]; n a multiple of 4 */
void ssc_scale_to(float *to, const float *from, int n, float g);
#endif
