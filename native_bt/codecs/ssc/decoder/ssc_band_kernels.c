/* Part of the SSC decoder: portable versions of the band decoder's loops (see ssc_band_kernels.h). Not compiled into Xtensa builds.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#include "ssc_band_kernels.h"
#include <string.h>
#if !defined(__XTENSA__)

void ssc_rotate(float *X, int len, int stride, float c, float s)
{
   int i;
   for (i = 0; i < len - stride; i++) {
      const float x1 = X[i], x2 = X[i + stride];
      X[i + stride] = c * x2 + s * x1;
      X[i] = c * x1 - s * x2;
   }
   for (i = len - 2 * stride - 1; i >= 0; i--) {
      const float x1 = X[i], x2 = X[i + stride];
      X[i + stride] = c * x2 + s * x1;
      X[i] = c * x1 - s * x2;
   }
}
void ssc_pulses(float *x, int n, float g)
{
   for (; n--; x++) { int32_t v; memcpy(&v, x, 4); *x = g * (float)v; }
}
void ssc_products(const float *x, const float *y, int n, float *sum)
{
   float xp = 0, side = 0;
   for (int j = 0; j < n; j++) { xp += y[j] * x[j]; side += y[j] * y[j]; }
   sum[0] = xp; sum[1] = side;
}
void ssc_merge(float *x, float *y, int n, float mid, float left, float right)
{
   for (int j = 0; j < n; j++) { const float l = mid * x[j], r = y[j]; x[j] = left * (l - r); y[j] = right * (l + r); }
}
void ssc_scale_to(float *to, const float *from, int n, float g) { while (n--) *to++ = g * *from++; }
#endif
