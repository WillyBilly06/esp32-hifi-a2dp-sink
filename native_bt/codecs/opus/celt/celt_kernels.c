/* Opus decoder, CELT layer: inverse MDCT and portable versions of the inner loops (see celt_kernels.h).
 * Derived from libopus 1.5.2 (BSD license, see celt_dec.c). */
#include "celt_kernels.h"
#include <string.h>

static opus_int32 q15(opus_int32 factor, opus_int32 x) { return (opus_int32)((opus_int64)factor * x >> 15); }
#define ADD(a, b) ((opus_int32)((opus_uint32)(a) + (opus_uint32)(b)))
#define SUB(a, b) ((opus_int32)((opus_uint32)(a) - (opus_uint32)(b)))

#if !defined(__XTENSA__)
void celt_rotate(celt_norm *x, int len, int stride, int c, int s)
{
   int i;
   for (i = 0; i < len - stride; i++) {
      const int x1 = x[i], x2 = x[i + stride];
      x[i + stride] = (celt_norm)((c * x2 + s * x1 + 16384) >> 15);
      x[i] = (celt_norm)((c * x1 - s * x2 + 16384) >> 15);
   }
   for (i = len - 2 * stride - 1; i >= 0; i--) {
      const int x1 = x[i], x2 = x[i + stride];
      x[i + stride] = (celt_norm)((c * x2 + s * x1 + 16384) >> 15);
      x[i] = (celt_norm)((c * x1 - s * x2 + 16384) >> 15);
   }
}
void celt_scale(celt_norm *x, int n, int g, int shift)
{
   for (; n--; x++) *x = (celt_norm)((g * *x + (1 << shift >> 1)) >> shift);
}
void celt_scale_to(celt_norm *to, const celt_norm *from, int n, int g)
{
   while (n--) *to++ = (celt_norm)(g * *from++ >> 15);
}
opus_val32 celt_dot(const celt_norm *x, const celt_norm *y, int n)
{
   opus_uint32 sum = 0;
   while (n--) sum += (opus_uint32)(*x++ * *y++);
   return (opus_val32)sum;
}
void celt_merge(celt_norm *x, celt_norm *y, int n, int mid, int left, int right, int shift_l, int shift_r)
{
   for (; n--; x++, y++) {
      const int l = (mid * *x + 16384) >> 15, r = *y;
      *x = (celt_norm)((left * (celt_norm)(l - r) + (1 << shift_l >> 1)) >> shift_l);
      *y = (celt_norm)((right * (celt_norm)(l + r) + (1 << shift_r >> 1)) >> shift_r);
   }
}
void celt_haar(celt_norm *x, int n0, int stride)
{
   int i, j;
   for (i = 0; i < stride; i++) {
      celt_norm *a = x + i;
      for (j = n0 >> 1; j--; a += 2 * stride) {
         const int u = 23170 * a[0], v = 23170 * a[stride];
         a[0] = (celt_norm)((u + v + 16384) >> 15);
         a[stride] = (celt_norm)((u - v + 16384) >> 15);
      }
   }
}
typedef celt_norm __attribute__((may_alias)) any_norm;            /* the result may overwrite values that were read before */
void celt_denormalise_band(celt_sig *f, const celt_norm *x_, int n, int g, int shift)
{
   const any_norm *x = x_;
   if (shift < 0) while (n--) *f++ = (opus_int32)((opus_uint32)(*x++ * g) << -shift);
   else while (n--) *f++ = *x++ * g >> shift;
}

typedef struct { opus_int32 a, b; } cpx;
static cpx turn(cpx x, const opus_int16 *w) { cpx y = {SUB(q15(w[0], x.a), q15(w[1], x.b)), ADD(q15(w[1], x.a), q15(w[0], x.b))}; return y; }
static cpx plus(cpx x, cpx y) { cpx z = {ADD(x.a, y.a), ADD(x.b, y.b)}; return z; }
static cpx minus(cpx x, cpx y) { cpx z = {SUB(x.a, y.a), SUB(x.b, y.b)}; return z; }

static void four(cpx *f, int m, const opus_int16 *w, int step)     /* one radix-4 group; w: NULL without rotations */
{
   int j;
   for (j = 0; j < m; j++, f++) {
      const cpx s0 = w ? turn(f[m], w) : f[m], s1 = w ? turn(f[2 * m], w + 2) : f[2 * m], s2 = w ? turn(f[3 * m], w + 4) : f[3 * m];
      const cpx s5 = minus(f[0], s1), t = plus(f[0], s1), s3 = plus(s0, s2), s4 = minus(s0, s2);
      f[2 * m] = minus(t, s3);
      f[0] = plus(t, s3);
      f[m].a = ADD(s5.a, s4.b);
      f[m].b = SUB(s5.b, s4.a);
      f[3 * m].a = SUB(s5.a, s4.b);
      f[3 * m].b = ADD(s5.b, s4.a);
      if (w) w += step;
   }
}
void celt_fft4(celt_sig *y, int count) { for (; count--; y += 8) four((cpx *)y, 1, NULL, 0); }
void celt_fft2(celt_sig *y, int count)
{
   int k;
   for (; count--; y += 16) {
      cpx *g = (cpx *)y, t[4];
      t[0] = g[4];
      t[1].a = q15(23170, ADD(g[5].a, g[5].b));
      t[1].b = q15(23170, SUB(g[5].b, g[5].a));
      t[2].a = g[6].b;
      t[2].b = SUB(0, g[6].a);
      t[3].a = q15(23170, SUB(g[7].b, g[7].a));
      t[3].b = q15(23170, SUB(0, ADD(g[7].b, g[7].a)));
      for (k = 0; k < 4; k++) {
         g[k + 4] = minus(g[k], t[k]);
         g[k] = plus(g[k], t[k]);
      }
   }
}
void celt_turn4(celt_sig *y, int size, const opus_int16 *tw4)
{
   const int m = 8 >> size;
   int i;
   for (i = 0; i < 15; i++) four((cpx *)y + 4 * m * i, m, tw4, 6 << size);
}
void celt_turn3(celt_sig *y, int size, const opus_int16 *tw3)
{
   const int m = 32 >> size;
   int i, k;
   for (i = 0; i < 5; i++) {
      cpx *g = (cpx *)y + 3 * m * i;
      const opus_int16 *w = tw3;
      for (k = 0; k < m; k++, g++, w += 4 << size) {
         const cpx s1 = turn(g[m], w), s2 = turn(g[2 * m], w + 2), s3 = plus(s1, s2), s0 = minus(s1, s2), g0 = *g;
         const cpx u = {SUB(g0.a, s3.a >> 1), SUB(g0.b, s3.b >> 1)}, v = {q15(-28378, s0.a), q15(-28378, s0.b)};
         g[0] = plus(g0, s3);
         g[2 * m].a = ADD(u.a, v.b);
         g[2 * m].b = SUB(u.b, v.a);
         g[m].a = SUB(u.a, v.b);
         g[m].b = ADD(u.b, v.a);
      }
   }
}
void celt_turn5(celt_sig *y, int size, const opus_int16 *tw5)
{
   enum { AR = 10126, AI = -31164, BR = -26510, BI = -19261 };
   const int m = 96 >> size;
   const opus_int16 *w = tw5;
   cpx *f = (cpx *)y;
   int k;
   for (k = 0; k < m; k++, f++, w += 8 << size) {
      const cpx f0 = f[0], s1 = turn(f[m], w), s2 = turn(f[2 * m], w + 2), s3 = turn(f[3 * m], w + 4), s4 = turn(f[4 * m], w + 6);
      const cpx s7 = plus(s1, s4), s10 = minus(s1, s4), s8 = plus(s2, s3), s9 = minus(s2, s3);
      const cpx s5 = {ADD(f0.a, ADD(q15(AR, s7.a), q15(BR, s8.a))), ADD(f0.b, ADD(q15(AR, s7.b), q15(BR, s8.b)))};
      const cpx s6 = {ADD(q15(AI, s10.b), q15(BI, s9.b)), SUB(0, ADD(q15(AI, s10.a), q15(BI, s9.a)))};
      const cpx s11 = {ADD(f0.a, ADD(q15(BR, s7.a), q15(AR, s8.a))), ADD(f0.b, ADD(q15(BR, s7.b), q15(AR, s8.b)))};
      const cpx s12 = {SUB(q15(AI, s9.b), q15(BI, s10.b)), SUB(q15(BI, s10.a), q15(AI, s9.a))};
      f[0] = plus(f0, plus(s7, s8));
      f[m] = minus(s5, s6);
      f[4 * m] = plus(s5, s6);
      f[2 * m] = plus(s11, s12);
      f[3 * m] = minus(s11, s12);
   }
}
void celt_turn_in(const celt_sig *up, const celt_sig *down, const opus_int16 *rot, const opus_int16 *rev, celt_sig *y, int step, int n4)
{
   for (step /= 4; n4--; rot += 2, up += step, down -= step) {
      celt_sig *const to = y + 2 * *rev++;
      to[1] = ADD(q15(rot[0], *down), q15(rot[1], *up));
      to[0] = SUB(q15(rot[0], *up), q15(rot[1], *down));
   }
}
void celt_turn_out(celt_sig *y, int n4, const opus_int16 *rot)
{
   const opus_int16 *back = rot + 2 * n4 - 2;
   celt_sig *z = y + 2 * n4 - 2;
   int i;
   for (i = 0; i < n4 / 2; i++, y += 2, z -= 2, rot += 2, back -= 2) {
      const opus_int32 re = y[1], im = y[0], re2 = z[1], im2 = z[0];
      y[0] = ADD(q15(rot[0], re), q15(rot[1], im));
      z[1] = SUB(q15(rot[1], re), q15(rot[0], im));
      z[0] = ADD(q15(back[0], re2), q15(back[1], im2));
      y[1] = SUB(q15(back[1], re2), q15(back[0], im2));
   }
}
void celt_overlap(celt_sig *x)
{
   celt_sig *z = x + 119;
   int i;
   for (i = 0; i < 60; i++) {
      const opus_int32 x1 = *z, x2 = *x;
      *x++ = SUB(q15(celt_window[119 - i], x2), q15(celt_window[i], x1));
      *z-- = ADD(q15(celt_window[i], x2), q15(celt_window[119 - i], x1));
   }
}

void celt_move(celt_sig *to, const celt_sig *from, int n) { while (n--) *to++ = *from++; }
void celt_saturate(celt_sig *x, int n)
{
   for (; n--; x++) *x = *x > SIG_SAT ? SIG_SAT : *x < -SIG_SAT ? -SIG_SAT : *x;
}
void celt_comb(celt_sig *x, int T, int n, int g0, int g1, int g2)
{
   for (; n--; x++) {
      const celt_sig *p = x - T;
      const opus_int32 y = ADD(ADD(ADD(*x, q15(g0, p[0])), q15(g1, ADD(p[1], p[-1]))), q15(g2, ADD(p[2], p[-2])));
      *x = y > SIG_SAT ? SIG_SAT : y < -SIG_SAT ? -SIG_SAT : y;
   }
}
static opus_int16 word(opus_int32 x)
{
   x = ADD(x, 1 << SIG_SHIFT >> 1) >> SIG_SHIFT;
   return (opus_int16)(x < -32768 ? -32768 : x > 32767 ? 32767 : x);
}
void celt_deemphasis(const celt_sig *x, opus_int16 *pcm, int step, int n, celt_sig *mem)
{
   opus_int32 m = *mem;
   for (; n--; pcm += step) {
      const opus_int32 v = ADD(*x++, m);
      m = q15(27853, v);
      *pcm = word(v);
   }
   *mem = m;
}
void celt_deemphasis_stereo(const celt_sig *x0, const celt_sig *x1, opus_int16 *pcm, int n, celt_sig *mem)
{
   celt_deemphasis(x0, pcm, 2, n, mem);
   celt_deemphasis(x1, pcm + 1, 2, n, mem + 1);
}
#endif

void celt_imdct(const celt_sig *in, int stride, celt_sig *out, int n4, const celt_tables_t *t)
{
   const int size = n4 == 480 ? 0 : n4 == 240 ? 1 : n4 == 120 ? 2 : 3;
   celt_sig *const y = out + 60;
   celt_turn_in(in, in + stride * (2 * n4 - 1), t->rot[size], t->rev[size], y, 8 * stride, n4);
   celt_fft4(y, n4 / 4);
   if (!(size & 1)) celt_fft2(y, n4 / 8);
   if (size < 2) celt_turn4(y, size, t->tw4);
   celt_turn3(y, size, t->tw3);
   celt_turn5(y, size, t->tw5);
   celt_turn_out(y, n4, t->rot[size]);
   celt_overlap(out);
}

/* Reading them from flash would push out the program, which runs from the same cache. The rotations of the FFT take 1.9 KB and are worth it
 * from frames of 10 ms. The table of the pulse codebooks is read at random for every band. */
enum { TW5 = 96 * 8 * 2, TW3 = 32 * 4 * 2, TW4 = 8 * 6 * 2, PULSES = 1272 * 4 };
int celt_tables_size(int samples)
{
   const int n4 = samples >= 960 ? 480 : samples / 2;
   return PULSES + 6 * n4 + (n4 > 60 ? 6 * 60 : 0) + (n4 >= 240 ? TW5 + TW3 + TW4 : 0);
}
static const void *keep(char **memory, const void *from, int bytes)
{
   void *const to = memcpy(*memory, from, (size_t)bytes);
   *memory += bytes;
   return to;
}
void celt_tables_copy(celt_tables_t *t, void *memory, int samples)
{
   const int n4 = samples >= 960 ? 480 : samples / 2;
   char *m = memory;
   int size;
   *t = celt_flash_tables;
   t->pulses[0] = keep(&m, t->pulses[0], PULSES);
   for (size = 1; size < 15; size++) t->pulses[size] = t->pulses[0] + (celt_flash_tables.pulses[size] - celt_flash_tables.pulses[0]);
   for (size = 0; size < 4; size++) if (480 >> size == n4 || size == 3) {
      t->rot[size] = keep(&m, t->rot[size], 4 * (480 >> size));
      t->rev[size] = keep(&m, t->rev[size], 2 * (480 >> size));
   }
   if (n4 >= 240) {
      t->tw5 = keep(&m, t->tw5, TW5);
      t->tw3 = keep(&m, t->tw3, TW3);
      t->tw4 = keep(&m, t->tw4, TW4);
   }
}

void celt_comb_fade(celt_sig *x, int T0, int T1, int n, const int *g)
{
   int i;
   for (i = 0; i < n; i++, x++) {
      const int f = celt_window[i] * celt_window[i] >> 15, r = 32767 - f;
      const celt_sig *p = x - T0, *q = x - T1;
      opus_int32 y = ADD(*x, q15(r * g[0] >> 15, p[0]));
      y = ADD(y, q15(r * g[1] >> 15, ADD(p[1], p[-1])));
      y = ADD(y, q15(r * g[2] >> 15, ADD(p[2], p[-2])));
      y = ADD(y, q15(f * g[3] >> 15, q[0]));
      y = ADD(y, q15(f * g[4] >> 15, ADD(q[1], q[-1])));
      y = ADD(y, q15(f * g[5] >> 15, ADD(q[2], q[-2])));
      *x = y > SIG_SAT ? SIG_SAT : y < -SIG_SAT ? -SIG_SAT : y;
   }
}
