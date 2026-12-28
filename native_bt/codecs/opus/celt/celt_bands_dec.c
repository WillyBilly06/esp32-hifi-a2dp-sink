/* Copyright (c) 2007-2008 CSIRO
   Copyright (c) 2007-2009 Xiph.Org Foundation
   Copyright (c) 2008-2009 Gregory Maxwell
   Written by Jean-Marc Valin and Gregory Maxwell

   Decoder half of the CELT layer: energies, bit allocation, pulse decoding and band reconstruction (from bands.c, vq.c, cwrs.c, rate.c, quant_bands.c and laplace.c of
   libopus 1.5.2). Same results as the originals; the encoder's branches are gone and the loops are in celt_kernels. */
/*
   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions
   are met:

   - Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.

   - Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
   ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
   A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
   OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
   EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
   PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
   PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
   LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
   NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include "celt_dec.h"
#include "celt_kernels.h"
#include "mathops.h"
#include "mfrngcod.h"
#include "rate.h"

static const unsigned char log2_frac[24] = {0, 8, 13, 16, 19, 21, 23, 24, 26, 27, 28, 29, 30, 31, 32, 32, 33, 34, 34, 35, 36, 36, 37, 37};

/* A miss in the flash cache costs almost 500 cycles, and functions 16 KB apart push each other out. Everything that runs per band is in this
 * file one after the other, with own copies of the small helpers; the loops follow in celt_kernels_lx6.S. */

/* ------------------------------------------------------------------ range decoder (entdec.c, entcode.c) */

#define ec_tell_frac band_tell_frac
#define ec_dec_bits band_bits
#define ec_dec_bit_logp band_bit_logp
#define ec_dec_icdf band_icdf

static __attribute__((noinline)) opus_uint32 ec_tell_frac(const ec_dec *d)
{
   static const opus_uint16 limit[8] = {35733, 38967, 42495, 46340, 50535, 55109, 60097, 65535};
   const int l = EC_ILOG(d->rng);
   const opus_uint32 r = d->rng >> (l - 16);
   opus_uint32 b = (r >> 12) - 8;
   b += r > limit[b];
   return ((opus_uint32)d->nbits_total << BITRES) - ((opus_uint32)(l << 3) + b);
}
static __attribute__((noinline)) opus_uint32 ec_dec_bits(ec_dec *d, unsigned bits)
{
   ec_window window = d->end_window;
   int available = d->nend_bits;
   if ((unsigned)available < bits) do {
      window |= (ec_window)(d->end_offs < d->storage ? d->buf[d->storage - ++d->end_offs] : 0) << available;
      available += EC_SYM_BITS;
   } while (available <= EC_WINDOW_SIZE - EC_SYM_BITS);
   d->end_window = window >> bits;
   d->nend_bits = available - (int)bits;
   d->nbits_total += (int)bits;
   return window & ((1u << bits) - 1);
}
static __attribute__((noinline)) void normalize(ec_dec *d)
{
   while (d->rng <= EC_CODE_BOT) {
      const int last = d->rem, next = d->offs < d->storage ? d->buf[d->offs++] : 0;
      d->rem = next;
      d->nbits_total += EC_SYM_BITS;
      d->rng <<= EC_SYM_BITS;
      d->val = ((d->val << EC_SYM_BITS) + (EC_SYM_MAX & ~((last << EC_SYM_BITS | next) >> (EC_SYM_BITS - EC_CODE_EXTRA)))) & (EC_CODE_TOP - 1);
   }
}
static __attribute__((noinline)) unsigned decode_fs(ec_dec *d, unsigned ft)
{
   const opus_uint32 ext = d->ext = d->rng / ft, s = d->val / ext + 1;
   return ft - (s < ft ? s : ft);
}
static __attribute__((noinline)) void take(ec_dec *d, unsigned fl, unsigned fh, unsigned ft)
{
   const opus_uint32 s = d->ext * (ft - fh);
   d->val -= s;
   d->rng = fl > 0 ? d->ext * (fh - fl) : d->rng - s;
   normalize(d);
}
static __attribute__((noinline)) opus_uint32 decode_uint(ec_dec *d, opus_uint32 ft)
{
   const int bits = EC_ILOG(ft - 1) - EC_UINT_BITS;
   const opus_uint32 top = ft - 1;
   opus_uint32 s;
   if (bits > 0) ft = (top >> bits) + 1;
   s = decode_fs(d, ft);
   take(d, s, s + 1, ft);
   if (bits > 0) {
      s = s << bits | ec_dec_bits(d, (unsigned)bits);
      if (s > top) {
         d->error = 1;
         s = top;
      }
   }
   return s;
}
static __attribute__((noinline)) int ec_dec_bit_logp(ec_dec *d, unsigned logp)
{
   const opus_uint32 s = d->rng >> logp;
   const int bit = d->val < s;
   if (bit) d->rng = s;
   else {
      d->val -= s;
      d->rng -= s;
   }
   normalize(d);
   return bit;
}
static __attribute__((noinline)) int ec_dec_icdf(ec_dec *d, const unsigned char *icdf, unsigned ftb)
{
   const opus_uint32 r = d->rng >> ftb;
   opus_uint32 s = d->rng, t;
   int i = -1;
   do {
      t = s;
      s = r * icdf[++i];
   } while (d->val < s);
   d->val -= s;
   d->rng = t - s;
   normalize(d);
   return i;
}

/* ------------------------------------------------------------------ mathematics (mathops.c) */

#define P15(a, b) ((16384 + (opus_int32)(opus_int16)(a) * (opus_int16)(b)) >> 15)
#define Q15(a, b) ((opus_int32)(opus_int16)(a) * (opus_int16)(b) >> 15)

/* 1 / sqrt(x), x 0.25 .. 1 in Q16, result in Q14 */
static __attribute__((noinline)) int rsqrt_norm(opus_int32 x)
{
   const int n = (opus_int16)(x - 32768), r = (opus_int16)(23557 + Q15(n, -13490 + Q15(n, 6713))), r2 = Q15(r, r);
   const int y = (opus_int16)((Q15(r2, n) + r2 - 16384) * 2);
   return (opus_int16)(r + Q15(r, Q15(y, Q15(y, 12288) - 16384)));
}
static int square_root(opus_int32 x)                   /* x > 0 */
{
   int k, n;
   if (x >= 1073741824) return 32767;
   k = (celt_ilog2(x) >> 1) - 7;
   x = VSHR32(x, 2 * k);
   n = (opus_int16)(x - 32768);
   x = (opus_int16)(23175 + Q15(n, 11561 + Q15(n, -3011 + Q15(n, 1699 + Q15(n, -664)))));
   return VSHR32(x, 7 - k);
}
static __attribute__((noinline)) int cos_quarter(int x)                          /* cos(pi / 2 x), x 0 .. 1 in Q15 */
{
   int x2;
   if (x == 0) return 32767;
   if (x == 32768) return 0;
   x2 = P15(x, x);
   x2 = (opus_int16)(32767 - x2) + P15(x2, -7651 + P15(x2, 8277 + P15(-626, x2)));
   return (opus_int16)(1 + (x2 < 32766 ? x2 : 32766));
}
static __attribute__((noinline)) opus_int32 reciprocal(int x)                    /* 1 / x, Q15 to Q16 */
{
   const int i = celt_ilog2(x), n = (opus_int16)(VSHR32(x, i - 15) - 32768);
   int r = (opus_int16)(30840 + Q15(-15420, n));
   r = (opus_int16)(r - Q15(r, Q15(r, n) + r - 32768));
   r = (opus_int16)(r - (1 + Q15(r, Q15(r, n) + r - 32768)));
   return VSHR32((opus_int32)r, i - 16);
}
static unsigned root(opus_uint32 x)                    /* integer part of the square root, x > 0 */
{
   int shift = (EC_ILOG(x) - 1) >> 1;
   unsigned g = 0, b = 1u << shift;
   do {
      const opus_uint32 t = ((g << 1) + b) << shift;
      if (t <= x) {
         g += b;
         x -= t;
      }
      b >>= 1;
   } while (--shift >= 0);
   return g;
}

/* ------------------------------------------------------------------ pulses */

/* U(n, k) = celt_tables_t.pulses[min][max] is in the table from min = 3; U(n, 2) = 2 n - 1, U(n, 1) = 1, U(n, 0) = 0.
 * codewords: U(n, k) + U(n, k + 1). n >= 2, k >= 1 */
static opus_uint32 codewords(int n, int k, const opus_uint32 *const *rows)
{
   if (k < 3) return k == 1 ? 2 * (opus_uint32)n : 2 * (opus_uint32)(n * n);
   if (n == 2) return 4 * (opus_uint32)k;
   return n <= k ? rows[n][k] + rows[n][k + 1] : rows[k][n] + rows[k + 1][n];
}

/* Takes k down to the largest one with U(n, k) <= index and returns that U. n > 2, k > 1 */
static inline opus_uint32 fewer(int *k, int n, opus_uint32 index, const opus_uint32 *const *rows)
{
   int j = *k;
   opus_uint32 p;
   while (--j > 2) {
      p = rows[j][n];
      if (p <= index) { *k = j; return p; }
   }
   p = 2 * (opus_uint32)n - 1;
   if (j == 2 && p <= index) { *k = 2; return p; }
   return (opus_uint32)(*k = index != 0);
}

/* Writes the index-th combination of k pulses in n places; returns the sum of the squares. n >= 2, k >= 1. */
static opus_uint32 place_pulses(celt_norm *y, int n, int k, opus_uint32 index, const opus_uint32 *const *rows)
{
   opus_uint32 p, q, yy = 0;
   while (n > 2) {
      const int k0 = k;
      int s, v;
      if (k >= n) {                                    /* many pulses */
         const opus_uint32 *const row = rows[n];
         p = row[k + 1];
         s = -(index >= p);
         index -= p & (opus_uint32)s;
         if (row[n] > index) {
            k = n;
            p = fewer(&k, n, index, rows);
         } else {                                      /* largest k with row[k] <= index; row[n] is one */
            int step;
            while (k - 8 >= n && row[k - 8] > index) k -= 8;
            for (step = 4; step; step >>= 1) if (k - step >= n && row[k - step] > index) k -= step;
            p = row[k];
            if (p > index) p = row[--k];
         }
      } else if (k > 1) {                              /* many places */
         const opus_uint32 *high = rows[k + 1] + n;
         if (k > 2) {
            const opus_uint32 *low = rows[k] + n;
            for (;;) {
               p = *low--;
               q = *high--;
               if (index < p || index >= q) break;
               index -= p;
               *y++ = 0;
               if (--n == k) goto next;
            }
         } else {
            p = 2 * (opus_uint32)n - 1;
            for (;;) {
               q = *high--;
               if (index < p || index >= q) break;
               index -= p;
               p -= 2;
               *y++ = 0;
               if (--n == 2) goto next;
            }
         }
         s = -(index >= q);
         index -= q & (opus_uint32)s;
         p = fewer(&k, n, index, rows);
      } else {                                         /* the last pulse: n places upwards for +1, then downwards for -1 */
         for (v = 0; v < n; v++) y[v] = 0;
         if (k) {
            if (index < (opus_uint32)n) y[index] = 1;
            else y[2 * (opus_uint32)n - 1 - index] = -1;
         }
         return yy + (opus_uint32)k;
      }
      index -= p;
      v = k0 - k;
      yy += (opus_uint32)(v * v);
      *y++ = (celt_norm)((v + s) ^ s);
      n--;
   next:;
   }
   {
      const int k0 = k;
      int s, v;
      p = 2 * (opus_uint32)k + 1;
      s = -(index >= p);
      index -= p & (opus_uint32)s;
      k = (int)((index + 1) >> 1);
      if (k) index -= 2 * (opus_uint32)k - 1;
      v = k0 - k;
      yy += (opus_uint32)(v * v + k * k);
      *y++ = (celt_norm)((v + s) ^ s);
      s = -(int)index;
      *y = (celt_norm)((k + s) ^ s);
   }
   return yy;
}

static void unspread(celt_norm *X, int len, int stride, int K, int spread)
{
   static const unsigned char factor[3] = {15, 10, 5};
   int i, stride2 = 0;
   opus_val16 c, s, gain, theta;
   if (2 * K >= len || spread == SPREAD_NONE) return;
   gain = MULT32_32_Q31((opus_val32)MULT16_16(Q15_ONE, len), reciprocal(len + factor[spread - 1] * K));
   theta = HALF16(MULT16_16_Q15(gain, gain));
   c = cos_quarter(theta);
   s = cos_quarter(Q15ONE - theta);
   if (len >= 8 * stride) {                            /* rounded square root of len / stride */
      stride2 = 1;
      while ((stride2 * stride2 + stride2) * stride + (stride >> 2) < len) stride2++;
   }
   len = (int)((unsigned)len / (unsigned)stride);
   for (i = 0; i < stride; i++, X += len) {
      if (stride2) celt_rotate(X, len, stride2, s, c);
      celt_rotate(X, len, 1, c, s);
   }
}

static void set_norm(celt_norm *X, int N, opus_val32 energy, opus_val16 gain)
{
   const int k = celt_ilog2(energy) >> 1;
   const opus_val32 t = VSHR32(energy, 2 * (k - 7));
   celt_scale(X, N, MULT16_16_P15(rsqrt_norm(t), gain), k + 1);
}

static unsigned decode_pulse_band(celt_norm *X, int N, int K, int spread, int B, ec_dec *d, opus_val16 gain, const opus_uint32 *const *rows)
{
   const opus_uint32 yy = place_pulses(X, N, K, decode_uint(d, codewords(N, K, rows)), rows);
   unsigned mask = 1;
   if (B > 1) {
      const int N0 = (int)((unsigned)N / (unsigned)B);
      const celt_norm *x = X;
      int i, j;
      mask = 0;
      for (i = 0; i < B; i++) {
         int any = 0;
         for (j = 0; j < N0; j++) any |= *x++;
         mask |= (unsigned)(any != 0) << i;
      }
   }
   set_norm(X, N, (opus_val32)yy, gain);
   unspread(X, N, B, K, spread);
   return mask;
}

void renormalise_vector(celt_norm *X, int N, opus_val16 gain, int arch)
{
   (void)arch;
   set_norm(X, N, EPSILON + celt_dot(X, X, N), gain);
}

/* ------------------------------------------------------------------ bands */

typedef struct {
   const CELTMode *m;
   const opus_uint32 *const *pulses;
   ec_dec *ec;
   int i, spread, tf_change, intensity, disable_inv;
   opus_int32 remaining_bits;
   opus_uint32 seed;
} band_ctx;
typedef struct { int inv, imid, iside, delta, itheta, qalloc; } split_ctx;

opus_uint32 celt_lcg_rand(opus_uint32 seed) { return 1664525 * seed + 1013904223; }
#define lcg(seed) (1664525 * (seed) + 1013904223)

/* Integer cosine and log2(tan); they decide the bit allocation and must be exact. */
static int exact_cos(int x)
{
   const opus_int16 x2 = (opus_int16)((4096 + x * x) >> 13);
   return 1 + (opus_int16)((32767 - x2) + FRAC_MUL16(x2, (-7651 + FRAC_MUL16(x2, (8277 + FRAC_MUL16(-626, x2))))));
}
static int exact_log2tan(int isin, int icos)
{
   const int lc = EC_ILOG(icos), ls = EC_ILOG(isin);
   icos <<= 15 - lc;
   isin <<= 15 - ls;
   return (ls - lc) * (1 << 11) + FRAC_MUL16(isin, FRAC_MUL16(isin, -2597) + 7932) - FRAC_MUL16(icos, FRAC_MUL16(icos, -2597) + 7932);
}

static void merge_stereo(celt_norm *X, celt_norm *Y, opus_val16 mid, int N)
{
   const opus_val32 side = celt_dot(Y, Y, N), xp = MULT16_32_Q15(mid, celt_dot(Y, X, N));   /* |X+Y|^2 and |X-Y|^2 as |X|^2 + |Y|^2 +/- 2 X.Y */
   opus_val32 El, Er, t;
   opus_val16 mid2, left, right;
   int kl, kr;
   mid2 = SHR16(mid, 1);
   El = MULT16_16(mid2, mid2) + side - 2 * xp;
   Er = MULT16_16(mid2, mid2) + side + 2 * xp;
   if (Er < QCONST32(6e-4f, 28) || El < QCONST32(6e-4f, 28)) {
      OPUS_COPY(Y, X, N);
      return;
   }
   kl = celt_ilog2(El) >> 1;
   kr = celt_ilog2(Er) >> 1;
   t = VSHR32(El, (kl - 7) << 1);
   left = rsqrt_norm(t);
   t = VSHR32(Er, (kr - 7) << 1);
   right = rsqrt_norm(t);
   celt_merge(X, Y, N, mid, left, right, IMAX(kl, 7) + 1, IMAX(kr, 7) + 1);
}

/* Order of the short blocks for the Hadamard transform, for 2, 4, 8 and 16 blocks (from index stride - 2). */
static const unsigned char hadamard_order[] = {1, 0, 3, 0, 2, 1, 7, 0, 4, 3, 6, 1, 5, 2, 15, 0, 8, 7, 12, 3, 11, 4, 14, 1, 9, 6, 13, 2, 10, 5};

static void deinterleave(celt_norm *X, int N0, int stride, int hadamard)
{
   const int N = N0 * stride;
   int i, j;
   VARDECL(celt_norm, tmp);
   SAVE_STACK;
   ALLOC(tmp, N, celt_norm);
   for (i = 0; i < stride; i++) {
      celt_norm *to = tmp + (hadamard ? hadamard_order[stride - 2 + i] : i) * N0;
      const celt_norm *from = X + i;
      for (j = 0; j < N0; j++, from += stride) *to++ = *from;
   }
   OPUS_COPY(X, tmp, N);
   RESTORE_STACK;
}
static void interleave(celt_norm *X, int N0, int stride, int hadamard)
{
   const int N = N0 * stride;
   int i, j;
   VARDECL(celt_norm, tmp);
   SAVE_STACK;
   ALLOC(tmp, N, celt_norm);
   for (i = 0; i < stride; i++) {
      const celt_norm *from = X + (hadamard ? hadamard_order[stride - 2 + i] : i) * N0;
      celt_norm *to = tmp + i;
      for (j = 0; j < N0; j++, to += stride) *to = *from++;
   }
   OPUS_COPY(X, tmp, N);
   RESTORE_STACK;
}

static int theta_steps(int N, int b, int offset, int pulse_cap, int stereo)
{
   static const opus_int16 exp2_table8[8] = {16384, 17866, 19483, 21247, 23170, 25267, 27554, 30048};
   int qn, qb, N2 = 2 * N - 1;
   if (stereo && N == 2) N2--;
   qb = (b + N2 * offset) / N2;
   qb = IMIN(b - pulse_cap - (4 << BITRES), qb);
   qb = IMIN(8 << BITRES, qb);
   if (qb < (1 << BITRES >> 1)) return 1;
   qn = exp2_table8[qb & 7] >> (14 - (qb >> BITRES));
   return (qn + 1) >> 1 << 1;
}

static void decode_theta(band_ctx *c, split_ctx *s, int N, int *b, int B, int B0, int LM, int stereo, int *fill)
{
   ec_dec *const d = c->ec;
   const int pulse_cap = c->m->logN[c->i] + LM * (1 << BITRES);
   const int offset = (pulse_cap >> 1) - (stereo && N == 2 ? QTHETA_OFFSET_TWOPHASE : QTHETA_OFFSET);
   int qn = theta_steps(N, *b, offset, pulse_cap, stereo), itheta = 0, inv = 0;
   const opus_int32 tell = ec_tell_frac(d);
   if (stereo && c->i >= c->intensity) qn = 1;
   if (qn != 1) {
      if (stereo && N > 2) {                           /* step */
         const int p0 = 3, x0 = qn / 2, ft = p0 * (x0 + 1) + x0, fs = (int)decode_fs(d, ft), x = fs < (x0 + 1) * p0 ? fs / p0 : x0 + 1 + (fs - (x0 + 1) * p0);
         take(d, x <= x0 ? p0 * x : (x - 1 - x0) + (x0 + 1) * p0, x <= x0 ? p0 * (x + 1) : (x - x0) + (x0 + 1) * p0, ft);
         itheta = x;
      } else if (B0 > 1 || stereo) {                   /* uniform */
         itheta = (int)decode_uint(d, qn + 1);
      } else {                                         /* triangle */
         const int h = qn >> 1, ft = (h + 1) * (h + 1), fm = (int)decode_fs(d, ft);
         int fs, fl;
         if (fm < (h * (h + 1) >> 1)) {
            itheta = (int)(root(8 * (opus_uint32)fm + 1) - 1) >> 1;
            fs = itheta + 1;
            fl = itheta * (itheta + 1) >> 1;
         } else {
            itheta = (int)(2 * (qn + 1) - root(8 * (opus_uint32)(ft - fm - 1) + 1)) >> 1;
            fs = qn + 1 - itheta;
            fl = ft - ((qn + 1 - itheta) * (qn + 2 - itheta) >> 1);
         }
         take(d, fl, fl + fs, ft);
      }
      itheta = (int)((opus_uint32)(itheta * 16384) / (unsigned)qn);
   } else if (stereo) {
      if (*b > 2 << BITRES && c->remaining_bits > 2 << BITRES) inv = ec_dec_bit_logp(d, 2);
      if (c->disable_inv) inv = 0;
   }
   s->qalloc = (int)ec_tell_frac(d) - tell;
   *b -= s->qalloc;
   if (itheta == 0) {
      s->imid = 32767;
      s->iside = 0;
      *fill &= (1 << B) - 1;
      s->delta = -16384;
   } else if (itheta == 16384) {
      s->imid = 0;
      s->iside = 32767;
      *fill &= ((1 << B) - 1) << B;
      s->delta = 16384;
   } else {
      s->imid = exact_cos((opus_int16)itheta);
      s->iside = exact_cos((opus_int16)(16384 - itheta));
      s->delta = FRAC_MUL16((N - 1) << 7, exact_log2tan(s->iside, s->imid));
   }
   s->inv = inv;
   s->itheta = itheta;
}

static unsigned one_sample(band_ctx *c, celt_norm *X, celt_norm *Y, celt_norm *lowband_out)
{
   celt_norm *x = X;
   for (;;) {
      int sign = 0;
      if (c->remaining_bits >= 1 << BITRES) {
         sign = (int)ec_dec_bits(c->ec, 1);
         c->remaining_bits -= 1 << BITRES;
      }
      *x = sign ? -NORM_SCALING : NORM_SCALING;
      if (!Y) break;
      x = Y;
      Y = NULL;
   }
   if (lowband_out) lowband_out[0] = SHR16(X[0], 4);
   return 1;
}

/* Mono partition; splits itself in two (up to 8 parts) while there are more bits than one codebook can take. */
static unsigned decode_partition(band_ctx *c, celt_norm *X, int N, int b, int B, celt_norm *lowband, int LM, opus_val16 gain, int fill)
{
   const CELTMode *const m = c->m;
   const unsigned char *cache = m->cache.bits + m->cache.index[(LM + 1) * m->nbEBands + c->i];
   int lo, hi, i, bits;
   if (LM != -1 && b > cache[cache[0]] + 12 && N > 2) {
      const int B0 = B;
      int mbits, sbits, delta;
      split_ctx s;
      celt_norm *Y, *lowband2 = NULL;
      opus_int32 rebalance;
      unsigned cm;
      opus_val16 mid, side;
      N >>= 1;
      Y = X + N;
      LM -= 1;
      if (B == 1) fill = (fill & 1) | (fill << 1);
      B = (B + 1) >> 1;
      decode_theta(c, &s, N, &b, B, B0, LM, 0, &fill);
      delta = s.delta;
      mid = MULT16_16_P15(gain, (opus_val16)s.imid);
      side = MULT16_16_P15(gain, (opus_val16)s.iside);
      if (B0 > 1 && (s.itheta & 0x3fff)) {             /* more bits for the quieter MDCTs */
         if (s.itheta > 8192) delta -= delta >> (4 - LM);
         else delta = IMIN(0, delta + (N << BITRES >> (5 - LM)));
      }
      mbits = IMAX(0, IMIN(b, (b - delta) / 2));
      sbits = b - mbits;
      c->remaining_bits -= s.qalloc;
      if (lowband) lowband2 = lowband + N;
      rebalance = c->remaining_bits;
      if (mbits >= sbits) {
         cm = decode_partition(c, X, N, mbits, B, lowband, LM, mid, fill);
         rebalance = mbits - (rebalance - c->remaining_bits);
         if (rebalance > 3 << BITRES && s.itheta != 0) sbits += rebalance - (3 << BITRES);
         cm |= decode_partition(c, Y, N, sbits, B, lowband2, LM, side, fill >> B) << (B0 >> 1);
      } else {
         cm = decode_partition(c, Y, N, sbits, B, lowband2, LM, side, fill >> B) << (B0 >> 1);
         rebalance = sbits - (rebalance - c->remaining_bits);
         if (rebalance > 3 << BITRES && s.itheta != 16384) mbits += rebalance - (3 << BITRES);
         cm |= decode_partition(c, X, N, mbits, B, lowband, LM, mid, fill);
      }
      return cm;
   }
   /* bits2pulses */
   lo = 0;
   hi = cache[0];
   b--;
   for (i = 0; i < LOG_MAX_PSEUDO; i++) {
      const int middle = (lo + hi + 1) >> 1;
      if ((int)cache[middle] >= b) hi = middle; else lo = middle;
   }
   if (b - (lo == 0 ? -1 : (int)cache[lo]) > (int)cache[hi] - b) lo = hi;
   bits = lo ? cache[lo] + 1 : 0;
   c->remaining_bits -= bits;
   while (c->remaining_bits < 0 && lo > 0) {
      c->remaining_bits += bits;
      lo--;
      bits = lo ? cache[lo] + 1 : 0;
      c->remaining_bits -= bits;
   }
   if (lo) return decode_pulse_band(X, N, get_pulses(lo), c->spread, B, c->ec, gain, c->pulses);
   {
      /* no pulses: noise or a copy of lower bands */
      const unsigned all = (unsigned)(1UL << B) - 1;
      opus_uint32 seed = c->seed;
      fill &= all;
      if (!fill) {
         OPUS_CLEAR(X, N);
         return 0;
      }
      if (lowband) for (i = 0; i < N; i++) {
         seed = lcg(seed);
         X[i] = lowband[i] + (seed & 0x8000 ? QCONST16(1.0f / 256, 10) : -QCONST16(1.0f / 256, 10));
      } else for (i = 0; i < N; i++) {
         seed = lcg(seed);
         X[i] = (celt_norm)((opus_int32)seed >> 20);
      }
      c->seed = seed;
      renormalise_vector(X, N, gain, 0);
      return lowband ? (unsigned)fill : all;
   }
}

static unsigned decode_band(band_ctx *c, celt_norm *X, int N, int b, int B, celt_norm *lowband, int LM, celt_norm *lowband_out,
                            opus_val16 gain, celt_norm *lowband_scratch, int fill)
{
   static const unsigned char together[16] = {0, 1, 1, 1, 2, 3, 3, 3, 2, 3, 3, 3, 2, 3, 3, 3};
   static const unsigned char apart[16] = {0x00, 0x03, 0x0C, 0x0F, 0x30, 0x33, 0x3C, 0x3F, 0xC0, 0xC3, 0xCC, 0xCF, 0xF0, 0xF3, 0xFC, 0xFF};
   const int N0 = N, long_blocks = B == 1;
   int N_B, time_divide = 0, tf_change = c->tf_change, k;
   const int recombine = tf_change > 0 ? tf_change : 0;
   unsigned cm;
   if (N == 1) return one_sample(c, X, NULL, lowband_out);
   N_B = B == 1 ? N : (int)((unsigned)N / (unsigned)B);
   if (lowband_scratch && lowband && (recombine || ((N_B & 1) == 0 && tf_change < 0) || B > 1)) {
      OPUS_COPY(lowband_scratch, lowband, N);
      lowband = lowband_scratch;
   }
   for (k = 0; k < recombine; k++) {                   /* more frequency resolution */
      if (lowband) celt_haar(lowband, N >> k, 1 << k);
      fill = together[fill & 0xF] | together[fill >> 4] << 2;
   }
   B >>= recombine;
   N_B <<= recombine;
   while ((N_B & 1) == 0 && tf_change < 0) {           /* more time resolution */
      if (lowband) celt_haar(lowband, N_B, B);
      fill |= fill << B;
      B <<= 1;
      N_B >>= 1;
      time_divide++;
      tf_change++;
   }
   if (B > 1 && lowband) deinterleave(lowband, N_B >> recombine, B << recombine, long_blocks);

   cm = decode_partition(c, X, N, b, B, lowband, LM, gain, fill);

   if (B > 1) interleave(X, N_B >> recombine, B << recombine, long_blocks);
   for (k = 0; k < time_divide; k++) {
      B >>= 1;
      N_B <<= 1;
      cm |= cm >> B;
      celt_haar(X, N_B, B);
   }
   for (k = 0; k < recombine; k++) {
      cm = apart[cm];
      celt_haar(X, N0 >> k, 1 << k);
   }
   B <<= recombine;
   if (lowband_out) celt_scale_to(lowband_out, X, N0, square_root(SHL32(EXTEND32(N0), 22)));
   return cm & ((1u << B) - 1);
}

static unsigned decode_band_stereo(band_ctx *c, celt_norm *X, celt_norm *Y, int N, int b, int B, celt_norm *lowband, int LM,
                                   celt_norm *lowband_out, celt_norm *lowband_scratch, int fill)
{
   const int orig_fill = fill;
   split_ctx s;
   int mbits, sbits, i;
   unsigned cm;
   if (N == 1) return one_sample(c, X, Y, lowband_out);
   decode_theta(c, &s, N, &b, B, B, LM, 1, &fill);
   if (N == 2) {                                       /* mid and side are orthogonal: one bit for the side */
      const int swap = s.itheta > 8192;
      celt_norm *const x2 = swap ? Y : X, *const y2 = swap ? X : Y;
      const opus_val16 mid = (opus_val16)s.imid, side = (opus_val16)s.iside;
      int sign = 0;
      mbits = b;
      sbits = s.itheta != 0 && s.itheta != 16384 ? 1 << BITRES : 0;
      mbits -= sbits;
      c->remaining_bits -= s.qalloc + sbits;
      if (sbits) sign = (int)ec_dec_bits(c->ec, 1);
      sign = 1 - 2 * sign;
      cm = decode_band(c, x2, N, mbits, B, lowband, LM, lowband_out, Q15ONE, lowband_scratch, orig_fill);
      y2[0] = -sign * x2[1];
      y2[1] = sign * x2[0];
      for (i = 0; i < 2; i++) {
         const celt_norm x = MULT16_16_Q15(mid, X[i]), y = MULT16_16_Q15(side, Y[i]);
         X[i] = SUB16(x, y);
         Y[i] = ADD16(x, y);
      }
   } else {
      opus_int32 rebalance;
      mbits = IMAX(0, IMIN(b, (b - s.delta) / 2));
      sbits = b - mbits;
      c->remaining_bits -= s.qalloc;
      rebalance = c->remaining_bits;
      if (mbits >= sbits) {
         cm = decode_band(c, X, N, mbits, B, lowband, LM, lowband_out, Q15ONE, lowband_scratch, fill);
         rebalance = mbits - (rebalance - c->remaining_bits);
         if (rebalance > 3 << BITRES && s.itheta != 0) sbits += rebalance - (3 << BITRES);
         cm |= decode_band(c, Y, N, sbits, B, NULL, LM, NULL, (opus_val16)s.iside, NULL, fill >> B);
      } else {
         cm = decode_band(c, Y, N, sbits, B, NULL, LM, NULL, (opus_val16)s.iside, NULL, fill >> B);
         rebalance = sbits - (rebalance - c->remaining_bits);
         if (rebalance > 3 << BITRES && s.itheta != 16384) mbits += rebalance - (3 << BITRES);
         cm |= decode_band(c, X, N, mbits, B, lowband, LM, lowband_out, Q15ONE, lowband_scratch, fill);
      }
      merge_stereo(X, Y, (opus_val16)s.imid, N);
   }
   if (s.inv) for (i = 0; i < N; i++) Y[i] = -Y[i];
   return cm;
}

void celt_decode_bands(const CELTMode *m, int start, int end, celt_norm *X_, celt_norm *Y_, unsigned char *collapse_masks, const int *pulses,
                       int short_blocks, int spread, int dual_stereo, int intensity, const int *tf_res, opus_int32 total_bits, opus_int32 balance,
                       ec_dec *d, int LM, int coded_bands, opus_uint32 *seed, int disable_inv, const celt_tables_t *tables)
{
   const opus_int16 *const eBands = m->eBands;
   const int M = 1 << LM, B = short_blocks ? M : 1, C = Y_ != NULL ? 2 : 1, norm_offset = M * eBands[start], norm_size = M * eBands[m->nbEBands - 1] - norm_offset;
   celt_norm *norm, *norm2, *lowband_scratch = X_ + M * eBands[m->effEBands - 1];    /* the last band is decoded last: scratch space until then */
   int i, update_lowband = 1, lowband_offset = 0;
   band_ctx c;
   VARDECL(celt_norm, norm_);
   SAVE_STACK;
   ALLOC(norm_, C * norm_size, celt_norm);
   norm = norm_;
   norm2 = norm + norm_size;
   c.m = m;
   c.pulses = tables->pulses;
   c.ec = d;
   c.intensity = intensity;
   c.seed = *seed;
   c.spread = spread;
   c.disable_inv = disable_inv;
   for (i = start; i < end; i++) {
      const int last = i == end - 1, first = M * eBands[i], N = M * eBands[i + 1] - first;
      const opus_int32 tell = (opus_int32)ec_tell_frac(d);
      celt_norm *X = X_ + first, *Y = Y_ ? Y_ + first : NULL, *low = NULL, *low2 = NULL, *out;
      int b = 0;
      unsigned x_cm, y_cm;
      c.i = i;
      if (i != start) balance -= tell;
      c.remaining_bits = total_bits - tell - 1;
      if (i <= coded_bands - 1) {
         const opus_int32 share = balance / IMIN(3, coded_bands - i);
         b = IMAX(0, IMIN(16383, IMIN(c.remaining_bits + 1, pulses[i] + share)));
      }
      if ((first - N >= M * eBands[start] || i == start + 1) && (update_lowband || lowband_offset == 0)) lowband_offset = i;
      if (i == start + 1) {                            /* hybrid mode: enough of the first band to fold the second one */
         const int n1 = M * (eBands[start + 1] - eBands[start]), n2 = M * (eBands[start + 2] - eBands[start + 1]);
         OPUS_COPY(&norm[n1], &norm[2 * n1 - n2], n2 - n1);
         if (dual_stereo) OPUS_COPY(&norm2[n1], &norm2[2 * n1 - n2], n2 - n1);
      }
      c.tf_change = tf_res[i];
      if (i >= m->effEBands) {
         X = norm;
         if (Y_ != NULL) Y = norm;
         lowband_scratch = NULL;
      }
      if (last) lowband_scratch = NULL;
      if (lowband_offset != 0 && (spread != SPREAD_AGGRESSIVE || B > 1 || c.tf_change < 0)) {
         /* collapse masks of the bands this one is folded from */
         const int from = IMAX(0, M * eBands[lowband_offset] - norm_offset - N);
         int fold_start = lowband_offset, fold_end = lowband_offset - 1;
         while (M * eBands[--fold_start] > from + norm_offset);
         while (++fold_end < i && M * eBands[fold_end] < from + norm_offset + N);
         x_cm = y_cm = 0;
         do {
            x_cm |= collapse_masks[fold_start * C];
            y_cm |= collapse_masks[fold_start * C + C - 1];
         } while (++fold_start < fold_end);
         low = norm + from;
         low2 = norm2 + from;
      } else x_cm = y_cm = (1u << B) - 1;
      if (dual_stereo && i == intensity) {             /* from here on intensity stereo */
         int j;
         dual_stereo = 0;
         for (j = 0; j < first - norm_offset; j++) norm[j] = HALF32(norm[j] + norm2[j]);
      }
      out = last ? NULL : norm + first - norm_offset;
      if (dual_stereo) {
         x_cm = decode_band(&c, X, N, b / 2, B, low, LM, out, Q15ONE, lowband_scratch, (int)x_cm);
         y_cm = decode_band(&c, Y, N, b / 2, B, low2, LM, last ? NULL : norm2 + first - norm_offset, Q15ONE, lowband_scratch, (int)y_cm);
      } else {
         x_cm |= y_cm;
         x_cm = Y ? decode_band_stereo(&c, X, Y, N, b, B, low, LM, out, lowband_scratch, (int)x_cm)
                  : decode_band(&c, X, N, b, B, low, LM, out, Q15ONE, lowband_scratch, (int)x_cm);
         y_cm = x_cm;
      }
      collapse_masks[i * C] = (unsigned char)x_cm;
      collapse_masks[i * C + C - 1] = (unsigned char)y_cm;
      balance += pulses[i] + tell;
      update_lowband = b > (N << BITRES);              /* fold from here only with at least 1 bit per sample */
   }
   *seed = c.seed;
   RESTORE_STACK;
}

/* ------------------------------------------------------------------ band energies (from quant_bands.c, laplace.c) */

const signed char eMeans[25] = {103, 100, 92, 85, 81, 77, 72, 70, 78, 75, 73, 71, 78, 74, 69, 72, 70, 74, 76, 71, 60, 60, 60, 60, 60};   /* Q4 */
/* probability of 0 and decay (Q8) per frame size, prediction and band */
static const unsigned char e_prob_model[4][2][42] = {
   /*120 sample frames.*/
   {
      /*Inter*/
      {
          72, 127,  65, 129,  66, 128,  65, 128,  64, 128,  62, 128,  64, 128,
          64, 128,  92,  78,  92,  79,  92,  78,  90,  79, 116,  41, 115,  40,
         114,  40, 132,  26, 132,  26, 145,  17, 161,  12, 176,  10, 177,  11
      },
      /*Intra*/
      {
          24, 179,  48, 138,  54, 135,  54, 132,  53, 134,  56, 133,  55, 132,
          55, 132,  61, 114,  70,  96,  74,  88,  75,  88,  87,  74,  89,  66,
          91,  67, 100,  59, 108,  50, 120,  40, 122,  37,  97,  43,  78,  50
      }
   },
   /*240 sample frames.*/
   {
      /*Inter*/
      {
          83,  78,  84,  81,  88,  75,  86,  74,  87,  71,  90,  73,  93,  74,
          93,  74, 109,  40, 114,  36, 117,  34, 117,  34, 143,  17, 145,  18,
         146,  19, 162,  12, 165,  10, 178,   7, 189,   6, 190,   8, 177,   9
      },
      /*Intra*/
      {
          23, 178,  54, 115,  63, 102,  66,  98,  69,  99,  74,  89,  71,  91,
          73,  91,  78,  89,  86,  80,  92,  66,  93,  64, 102,  59, 103,  60,
         104,  60, 117,  52, 123,  44, 138,  35, 133,  31,  97,  38,  77,  45
      }
   },
   /*480 sample frames.*/
   {
      /*Inter*/
      {
          61,  90,  93,  60, 105,  42, 107,  41, 110,  45, 116,  38, 113,  38,
         112,  38, 124,  26, 132,  27, 136,  19, 140,  20, 155,  14, 159,  16,
         158,  18, 170,  13, 177,  10, 187,   8, 192,   6, 175,   9, 159,  10
      },
      /*Intra*/
      {
          21, 178,  59, 110,  71,  86,  75,  85,  84,  83,  91,  66,  88,  73,
          87,  72,  92,  75,  98,  72, 105,  58, 107,  54, 115,  52, 114,  55,
         112,  56, 129,  51, 132,  40, 150,  33, 140,  29,  98,  35,  77,  42
      }
   },
   /*960 sample frames.*/
   {
      /*Inter*/
      {
          42, 121,  96,  66, 108,  43, 111,  40, 117,  44, 123,  32, 120,  36,
         119,  33, 127,  33, 134,  34, 139,  21, 147,  23, 152,  20, 158,  25,
         154,  26, 166,  21, 173,  16, 184,  13, 184,  10, 150,  13, 139,  15
      },
      /*Intra*/
      {
          22, 178,  63, 114,  74,  82,  84,  83,  92,  82, 103,  62,  96,  72,
          96,  67, 101,  73, 107,  72, 113,  55, 118,  52, 125,  52, 118,  52,
         117,  55, 135,  49, 137,  39, 157,  32, 145,  29,  97,  33,  77,  40
      }
   }
};

static int laplace(ec_dec *d, unsigned fs, int decay)
{
   const opus_uint32 ext = d->ext = d->rng >> 15, s = d->val / ext + 1;
   const unsigned fm = 32768u - (s < 32768u ? s : 32768u);
   unsigned fl = 0;
   int val = 0;
   if (fm >= fs) {
      val = 1;
      fl = fs;
      fs = ((32768 - 32 - fs) * (opus_int32)(16384 - decay) >> 15) + 1;
      while (fs > 1 && fm >= fl + 2 * fs) {
         fs *= 2;
         fl += fs;
         fs = (((fs - 2) * (opus_int32)decay) >> 15) + 1;
         val++;
      }
      if (fs <= 1) {
         const int di = (int)(fm - fl) >> 1;
         val += di;
         fl += 2 * di;
      }
      if (fm < fl + fs) val = -val; else fl += fs;
   }
   take(d, fl, IMIN(fl + fs, 32768), 32768);
   return val;
}

void unquant_coarse_energy(const CELTMode *m, int start, int end, opus_val16 *oldEBands, int intra, ec_dec *d, int C, int LM)
{
   static const opus_val16 pred_coef[4] = {29440, 26112, 21248, 16384}, beta_coef[4] = {30147, 22282, 12124, 6554};
   static const unsigned char small_energy_icdf[3] = {2, 1, 0};
   const unsigned char *const model = e_prob_model[LM][intra];
   const opus_int32 coef = intra ? 0 : pred_coef[LM], beta = intra ? 4915 : beta_coef[LM], budget = d->storage * 8;
   opus_val32 prev[2] = {0, 0};
   int i, c;
   for (i = start; i < end; i++) for (c = 0; c < C; c++) {
      opus_val16 *const e = oldEBands + i + c * m->nbEBands;
      const opus_int32 left = budget - ec_tell(d);
      opus_val32 q, tmp;
      int qi;
      if (left >= 15) {
         const int pi = 2 * IMIN(i, 20);
         qi = laplace(d, model[pi] << 7, model[pi + 1] << 6);
      } else if (left >= 2) {
         qi = ec_dec_icdf(d, small_energy_icdf, 2);
         qi = (qi >> 1) ^ -(qi & 1);
      } else if (left >= 1) qi = -ec_dec_bit_logp(d, 1);
      else qi = -1;
      q = (opus_val32)SHL32(EXTEND32(qi), DB_SHIFT);
      tmp = PSHR32(coef * MAX16(-QCONST16(9.f, DB_SHIFT), *e), 8) + prev[c] + SHL32(q, 7);
      tmp = MAX32(-QCONST32(28.f, DB_SHIFT + 7), tmp);
      *e = PSHR32(tmp, 7);
      prev[c] = prev[c] + SHL32(q, 7) - beta * (opus_val16)PSHR32(q, 8);
   }
}
void unquant_fine_energy(const CELTMode *m, int start, int end, opus_val16 *oldEBands, int *fine_quant, ec_dec *d, int C)
{
   int i, c;
   for (i = start; i < end; i++) {
      const int bits = fine_quant[i];
      if (bits <= 0) continue;
      for (c = 0; c < C; c++) {
         const opus_int32 q2 = (opus_int32)ec_dec_bits(d, bits);
         oldEBands[i + c * m->nbEBands] += SUB16(SHR32(SHL32(EXTEND32(q2), DB_SHIFT) + QCONST16(.5f, DB_SHIFT), bits), QCONST16(.5f, DB_SHIFT));
      }
   }
}
void unquant_energy_finalise(const CELTMode *m, int start, int end, opus_val16 *oldEBands, int *fine_quant, int *fine_priority, int bits_left, ec_dec *d, int C)
{
   int i, prio, c;
   for (prio = 0; prio < 2; prio++) for (i = start; i < end && bits_left >= C; i++) {
      if (fine_quant[i] >= MAX_FINE_BITS || fine_priority[i] != prio) continue;
      for (c = 0; c < C; c++) {
         const int q2 = (int)ec_dec_bits(d, 1);
         oldEBands[i + c * m->nbEBands] += SHR16(SHL16(q2, DB_SHIFT) - QCONST16(.5f, DB_SHIFT), fine_quant[i] + 1);
         bits_left--;
      }
   }
}

/* X (unit energy per band) to signal levels. shift 0 .. 18, -2 .. -1 only for very loud bands. */
void celt_denormalise(const CELTMode *m, const celt_norm *X, celt_sig *freq, const opus_val16 *bandLogE, int start, int end, int M, int downsample, int silence)
{
   const opus_int16 *const eBands = m->eBands;
   const int N = M * m->shortMdctSize;
   int i, bound = M * eBands[end];
   if (downsample != 1) bound = IMIN(bound, N / downsample);
   if (silence) bound = start = end = 0;
   if (start) OPUS_CLEAR(freq, M * eBands[start]);
   for (i = start; i < end; i++) {
      const int first = M * eBands[i], n = M * eBands[i + 1] - first;
      const opus_val16 lg = SATURATE16(ADD32(bandLogE[i], SHL32((opus_val32)eMeans[i], 6)));
      int shift = 16 - (lg >> DB_SHIFT);
      opus_val16 g;
      if (shift > 31) {
         shift = 0;
         g = 0;
      } else g = (opus_val16)celt_exp2_frac(lg & ((1 << DB_SHIFT) - 1));
      if (shift <= -2) {                               /* damaged streams only: gain limited */
         g = 16384;
         shift = -2;
      }
      celt_denormalise_band(freq + first, X + first, n, g, shift);
   }
   OPUS_CLEAR(&freq[bound], N - bound);
}

/* Noise for short blocks that got no pulses. */
void celt_anti_collapse(const CELTMode *m, celt_norm *X_, const unsigned char *collapse_masks, int LM, int C, int size, int start, int end,
                        const opus_val16 *logE, const opus_val16 *prev1logE, const opus_val16 *prev2logE, const int *pulses, opus_uint32 seed)
{
   int c, i, j, k;
   for (i = start; i < end; i++) {
      const int N0 = m->eBands[i + 1] - m->eBands[i], depth = (int)((unsigned)(1 + pulses[i]) / (unsigned)N0) >> LM;
      const opus_val32 thresh32 = SHR32(celt_exp2(-SHL16(depth, 10 - BITRES)), 1);
      const opus_val16 thresh = MULT16_32_Q15(QCONST16(0.5f, 15), MIN32(32767, thresh32));
      const int shift = celt_ilog2(N0 << LM) >> 1;
      const opus_val16 sqrt_1 = rsqrt_norm(SHL32(N0 << LM, (7 - shift) << 1));
      for (c = 0; c < C; c++) {
         celt_norm *X = X_ + c * size + (m->eBands[i] << LM);
         opus_val16 prev1 = prev1logE[c * m->nbEBands + i], prev2 = prev2logE[c * m->nbEBands + i], r = 0;
         opus_val32 Ediff;
         int renormalize = 0;
         if (C == 1) {
            prev1 = MAX16(prev1, prev1logE[m->nbEBands + i]);
            prev2 = MAX16(prev2, prev2logE[m->nbEBands + i]);
         }
         Ediff = EXTEND32(logE[c * m->nbEBands + i]) - EXTEND32(MIN16(prev1, prev2));
         Ediff = MAX32(0, Ediff);
         if (Ediff < 16384) {
            const opus_val32 r32 = SHR32(celt_exp2(-EXTRACT16(Ediff)), 1);
            r = 2 * MIN16(16383, r32);
         }
         if (LM == 3) r = MULT16_16_Q14(23170, MIN32(23169, r));
         r = SHR16(MIN16(thresh, r), 1);
         r = SHR32(MULT16_16_Q15(sqrt_1, r), shift);
         for (k = 0; k < 1 << LM; k++) {
            if (collapse_masks[i * C + c] & 1 << k) continue;
            for (j = 0; j < N0; j++) {
               seed = lcg(seed);
               X[(j << LM) + k] = seed & 0x8000 ? r : -r;
            }
            renormalize = 1;
         }
         if (renormalize) renormalise_vector(X, N0 << LM, Q15ONE, 0);
      }
   }
}

/* ------------------------------------------------------------------ bit allocation */

#define ALLOC_STEPS 6

int celt_decode_allocation(const CELTMode *m, int start, int end, const int *offsets, const int *cap, int alloc_trim, int *intensity, int *dual_stereo,
                           opus_int32 total, opus_int32 *balance_, int *bits, int *ebits, int *fine_priority, int C, int LM, ec_dec *d)
{
   const opus_int16 *const eBands = m->eBands;
   const int stereo = C > 1, alloc_floor = C << BITRES, logM = LM << BITRES;
   int lo, hi, i, j, skip_start = start, skip_rsv, intensity_rsv = 0, dual_stereo_rsv = 0, coded, done;
   opus_int32 psum, left, percoeff, balance;
   int bits1[21], bits2[21], thresh[21], trim_offset[21];

   total = IMAX(total, 0);
   skip_rsv = total >= 1 << BITRES ? 1 << BITRES : 0;                  /* end of the skipped bands */
   total -= skip_rsv;
   if (stereo) {
      intensity_rsv = log2_frac[end - start];
      if (intensity_rsv > total) intensity_rsv = 0;
      else {
         total -= intensity_rsv;
         dual_stereo_rsv = total >= 1 << BITRES ? 1 << BITRES : 0;
         total -= dual_stereo_rsv;
      }
   }
   for (j = start; j < end; j++) {
      const int width = eBands[j + 1] - eBands[j];
      thresh[j] = IMAX(alloc_floor, (3 * width << LM << BITRES) >> 4);
      trim_offset[j] = C * width * (alloc_trim - 5 - LM) * (end - j - 1) * (1 << (LM + BITRES)) >> 6;
      if (width << LM == 1) trim_offset[j] -= alloc_floor;
   }
   lo = 1;
   hi = m->nbAllocVectors - 1;
   do {
      const int mid = (lo + hi) >> 1;
      const unsigned char *const vector = m->allocVectors + mid * m->nbEBands;
      done = 0;
      psum = 0;
      for (j = end; j-- > start;) {
         int b = C * (eBands[j + 1] - eBands[j]) * vector[j] << LM >> 2;
         if (b > 0) b = IMAX(0, b + trim_offset[j]);
         b += offsets[j];
         if (b >= thresh[j] || done) {
            done = 1;
            psum += IMIN(b, cap[j]);
         } else if (b >= alloc_floor) psum += alloc_floor;
      }
      if (psum > total) hi = mid - 1; else lo = mid + 1;
   } while (lo <= hi);
   hi = lo--;
   for (j = start; j < end; j++) {
      const int n = C * (eBands[j + 1] - eBands[j]);
      int b1 = n * m->allocVectors[lo * m->nbEBands + j] << LM >> 2, b2 = hi >= m->nbAllocVectors ? cap[j] : n * m->allocVectors[hi * m->nbEBands + j] << LM >> 2;
      if (b1 > 0) b1 = IMAX(0, b1 + trim_offset[j]);
      if (b2 > 0) b2 = IMAX(0, b2 + trim_offset[j]);
      if (lo > 0) b1 += offsets[j];
      b2 += offsets[j];
      if (offsets[j] > 0) skip_start = j;
      bits1[j] = b1;
      bits2[j] = IMAX(0, b2 - b1);
   }

   /* between the two vectors, in 64 steps */
   lo = 0;
   hi = 1 << ALLOC_STEPS;
   for (i = 0; i < ALLOC_STEPS; i++) {
      const int mid = (lo + hi) >> 1;
      psum = 0;
      done = 0;
      for (j = end; j-- > start;) {
         const int b = bits1[j] + (mid * (opus_int32)bits2[j] >> ALLOC_STEPS);
         if (b >= thresh[j] || done) {
            done = 1;
            psum += IMIN(b, cap[j]);
         } else if (b >= alloc_floor) psum += alloc_floor;
      }
      if (psum > total) hi = mid; else lo = mid;
   }
   psum = 0;
   done = 0;
   for (j = end; j-- > start;) {
      int b = bits1[j] + ((opus_int32)lo * bits2[j] >> ALLOC_STEPS);
      if (b < thresh[j] && !done) b = b >= alloc_floor ? alloc_floor : 0;
      else done = 1;
      b = IMIN(b, cap[j]);
      bits[j] = b;
      psum += b;
   }

   /* skipped bands, from the end */
   for (coded = end;; coded--) {
      int width, band_bits, rem, span;
      j = coded - 1;
      if (j <= skip_start) {
         total += skip_rsv;
         break;
      }
      span = eBands[coded] - eBands[start];
      left = total - psum;
      percoeff = (opus_int32)((opus_uint32)left / (unsigned)span);
      left -= span * percoeff;
      rem = IMAX(left - (eBands[j] - eBands[start]), 0);
      width = eBands[coded] - eBands[j];
      band_bits = (int)(bits[j] + percoeff * width + rem);
      if (band_bits >= IMAX(thresh[j], alloc_floor + (1 << BITRES))) {
         if (ec_dec_bit_logp(d, 1)) break;
         psum += 1 << BITRES;
         band_bits -= 1 << BITRES;
      }
      psum -= bits[j] + intensity_rsv;
      if (intensity_rsv > 0) intensity_rsv = log2_frac[j - start];
      psum += intensity_rsv;
      if (band_bits >= alloc_floor) {
         psum += alloc_floor;
         bits[j] = alloc_floor;
      } else bits[j] = 0;
   }

   *intensity = intensity_rsv > 0 ? start + (int)decode_uint(d, coded + 1 - start) : 0;
   if (*intensity <= start) {
      total += dual_stereo_rsv;
      dual_stereo_rsv = 0;
   }
   *dual_stereo = dual_stereo_rsv > 0 ? ec_dec_bit_logp(d, 1) : 0;

   /* the rest, evenly */
   left = total - psum;
   percoeff = (opus_int32)((opus_uint32)left / (unsigned)(eBands[coded] - eBands[start]));
   left -= (eBands[coded] - eBands[start]) * percoeff;
   for (j = start; j < coded; j++) bits[j] += (int)percoeff * (eBands[j + 1] - eBands[j]);
   for (j = start; j < coded; j++) {
      const int b = (int)IMIN(left, eBands[j + 1] - eBands[j]);
      bits[j] += b;
      left -= b;
   }
   balance = 0;
   for (j = start; j < coded; j++) {
      const int N = (eBands[j + 1] - eBands[j]) << LM;
      const opus_int32 bit = (opus_int32)bits[j] + balance;
      opus_int32 excess;
      if (N > 1) {
         const int den = C * N + (C == 2 && N > 2 && !*dual_stereo && j < *intensity ? 1 : 0), NClogN = den * (m->logN[j] + logM);
         int offset = (NClogN >> 1) - den * FINE_OFFSET, e;
         excess = MAX32(bit - cap[j], 0);
         bits[j] = bit - excess;
         if (N == 2) offset += den << BITRES >> 2;
         if (bits[j] + offset < den * 2 << BITRES) offset += NClogN >> 2;
         else if (bits[j] + offset < den * 3 << BITRES) offset += NClogN >> 3;
         e = IMAX(0, bits[j] + offset + (den << (BITRES - 1)));
         e = (int)((unsigned)e / (unsigned)den) >> BITRES;
         if (C * e > (bits[j] >> BITRES)) e = bits[j] >> stereo >> BITRES;
         e = IMIN(e, MAX_FINE_BITS);
         fine_priority[j] = e * (den << BITRES) >= bits[j] + offset;
         bits[j] -= C * e << BITRES;
         ebits[j] = e;
      } else {
         excess = MAX32(0, bit - (C << BITRES));
         bits[j] = bit - excess;
         ebits[j] = 0;
         fine_priority[j] = 1;
      }
      if (excess > 0) {
         const int extra_fine = IMIN(excess >> (stereo + BITRES), MAX_FINE_BITS - ebits[j]), extra_bits = extra_fine * C << BITRES;
         ebits[j] += extra_fine;
         fine_priority[j] = extra_bits >= excess - balance;
         excess -= extra_bits;
      }
      balance = excess;
   }
   *balance_ = balance;
   for (; j < end; j++) {
      ebits[j] = bits[j] >> stereo >> BITRES;
      bits[j] = 0;
      fine_priority[j] = ebits[j] < 1;
   }
   return coded;
}
