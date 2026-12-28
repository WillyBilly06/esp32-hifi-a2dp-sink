/* Part of the SSC decoder: portable versions of the synthesis loops (see ssc_synth_kernels.h). Not compiled into Xtensa builds.
 * Derived from libopus 1.1 (BSD license, see COPYING.opus). */
#include "ssc_synth_kernels.h"
#include "ssc_internal.h"
#if !defined(__XTENSA__)

static ssc_cpx mul(ssc_cpx a, const float *w) { const ssc_cpx r = {a.r * w[0] - a.i * w[1], a.r * w[1] + a.i * w[0]}; return r; }
static void radix3(ssc_cpx *f, int m, ssc_cpx s1, ssc_cpx s2)
{
    const float half = 0.5f, e = ssc_w3[0]; const ssc_cpx s = {s1.r + s2.r, s1.i + s2.i}, d = {(s1.r - s2.r) * e, (s1.i - s2.i) * e};
    const ssc_cpx t = {f[0].r - half * s.r, f[0].i - half * s.i};
    f[0].r += s.r; f[0].i += s.i; f[m].r = t.r - d.i; f[m].i = t.i + d.r; f[2 * m].r = t.r + d.i; f[2 * m].i = t.i - d.r;
}
static void radix4(const ssc_cpx *f0, ssc_cpx s0, ssc_cpx s1, ssc_cpx s2, ssc_cpx y[4])
{
    const ssc_cpx p = {f0->r + s1.r, f0->i + s1.i}, m = {f0->r - s1.r, f0->i - s1.i}, a = {s0.r + s2.r, s0.i + s2.i}, b = {s0.r - s2.r, s0.i - s2.i};
    y[0].r = p.r + a.r; y[0].i = p.i + a.i; y[2].r = p.r - a.r; y[2].i = p.i - a.i;
    y[1].r = m.r + b.i; y[1].i = m.i - b.r; y[3].r = m.r - b.i; y[3].i = m.i + b.r;
}
void ssc_fft_first(const float *up, const float *down, float *work, const float *rot, const uint8_t *order, int blocks)
{
    ssc_cpx *f = (ssc_cpx *)work;
    for (; blocks--; f += 9) {
        const float *u = up + 2 * *order, *d = down - 2 * *order; order++;
        for (int a = 0; a < 3; a++) {
            ssc_cpx z[3];
            for (int b = 0; b < 3; b++, rot += 2) { const ssc_cpx x = {u[96 * (a + 3 * b)], d[-96 * (a + 3 * b)]}; z[b] = mul(x, rot); }
            f[3 * a] = z[0]; radix3(f + 3 * a, 1, z[1], z[2]);
        }
        radix3(f, 3, f[3], f[6]);
        for (int a = 1; a < 3; a++) radix3(f + a, 3, mul(f[a + 3], ssc_w3 + 2 * a), mul(f[a + 6], ssc_w3 + 4 * a));
    }
}
void ssc_fft_long(float *work, const float *tab)
{
    for (int n = 0; n < 4; n++) {
        const float *w = tab; ssc_cpx *f = (ssc_cpx *)work + 108 * n, y[4];
        for (int k = 0; k < 9; k++, f++, w += 22) {
            for (int q = 0; q < 4; q++) radix3(f + 27 * q, 9, mul(f[27 * q + 9], w), mul(f[27 * q + 18], w + 2));
            for (int j = 0; j < 3; j++) {
                const float *v = w + 4 + 6 * j; ssc_cpx *g = f + 9 * j;
                radix4(g, mul(g[27], v), mul(g[54], v + 2), mul(g[81], v + 4), y);
                for (int q = 0; q < 4; q++) g[27 * q] = y[q];
            }
        }
    }
}
/* value times w, turned by a quarter if needed; two quarters: only the sign is wrong, the caller corrects it */
static ssc_cpx turned(ssc_cpx a, const float *w, int quarter)
{
    if (quarter == 1) { const ssc_cpx r = {a.r * w[1] + a.i * w[0], a.i * w[1] - a.r * w[0]}; return r; }
    return mul(a, w);
}
static void fft_out(const ssc_out_t *p, int b, int c)
{
    for (int k = 0; k < p->count; k++) {
        const ssc_cpx *f = (const ssc_cpx *)p->work + k, *g = (const ssc_cpx *)p->work2 + k; ssc_cpx y[4], s2 = turned(g[108], p->w3 + 24 * k, c);
        if (c == 2) { s2.r = -s2.r; s2.i = -s2.i; }
        radix4(f, mul(f[108], p->w1 + 8 * k), turned(g[0], p->w2 + 16 * k, b), s2, y);
        for (int q = 0; q < 4; q++) y[q] = mul(y[q], (q < 2 ? p->post0 : p->post2) + 2 * k + 216 * (q & 1));
        p->up0[2 * k] = y[0].i; p->up1[2 * k] = y[1].i; p->up1[2 * k + 216] = y[2].i; p->up3[2 * k] = y[3].i;
        p->down0[-2 * k] = -y[0].r; p->down1[216 - 2 * k] = -y[1].r; p->down1[-2 * k] = -y[2].r; p->down3[-2 * k] = -y[3].r;
    }
}
void ssc_fft_out_00(const ssc_out_t *p) { fft_out(p, 0, 0); }
void ssc_fft_out_01(const ssc_out_t *p) { fft_out(p, 0, 1); }
void ssc_fft_out_11(const ssc_out_t *p) { fft_out(p, 1, 1); }
void ssc_fft_out_12(const ssc_out_t *p) { fft_out(p, 1, 2); }
void ssc_fft_short(float *work, const float *tab)
{
    ssc_cpx *f = (ssc_cpx *)work;
    for (int k = 0; k < 9; k++, f++, tab += 22) {
        for (int q = 0; q < 2; q++) radix3(f + 27 * q, 9, mul(f[27 * q + 9], tab), mul(f[27 * q + 18], tab + 2));
        for (int j = 0; j < 3; j++) {
            const float *w = tab + 4 + 6 * j; const ssc_cpx a = f[9 * j], b = mul(f[27 + 9 * j], w), p = {a.r + b.r, a.i + b.i}, m = {a.r - b.r, a.i - b.i};
            f[9 * j] = mul(p, w + 2); f[27 + 9 * j] = mul(m, w + 4);
        }
    }
}
void ssc_short_out(const float *work, float *frame, float *tail)
{
    for (int k = 0; k < 27; k++) {
        tail[53 - 2 * k] = -work[2 * k]; frame[54 + 2 * k] = work[2 * k + 1];
        frame[107 - 2 * k] = -work[54 + 2 * k]; tail[2 * k] = work[55 + 2 * k];
    }
}
void ssc_overlap(float *frame, const float *tail, float *overlap)
{
    for (int m = 0; m < 54; m++) {
        const float v = frame[107 - m], a = ssc_window[m], b = ssc_window[107 - m]; volatile float x = v * a, y = v * b;    /* rounded, not fused */
        frame[m] = overlap[m] - x; frame[107 - m] = y + overlap[107 - m];
        overlap[m] = tail[m] * b; overlap[107 - m] = tail[m] * a;
    }
}

/* ---------------- comb filter, gains, output ---------------- */
void ssc_comb(float *y, int period, int n, const float *gain)
{
    const float *x = y - period - 2;
    for (int i = 0; i < n; i++, x++) { float v = y[i] + gain[0] * x[2]; v = v + gain[1] * (x[3] + x[1]); y[i] = v + gain[2] * (x[4] + x[0]); }
}
void ssc_comb_fade(float *y, int old_period, int new_period, const float *g)
{
    const float *s = y - old_period - 2, *x = y - new_period - 2;
    for (int i = 0; i < 108; i++, s++, x++) {
        const float f = ssc_window[i] * ssc_window[i], r = 1.0f - f;
        float v = y[i] + g[0] * r * s[2]; v = v + g[1] * r * (s[3] + s[1]); v = v + g[2] * r * (s[4] + s[0]);
        v = v + g[3] * f * x[2]; v = v + g[4] * f * (x[3] + x[1]); y[i] = v + g[5] * f * (x[4] + x[0]);
    }
}
void ssc_copy(float *to, const float *from, int n) { while (n--) *to++ = *from++; }
void ssc_scale(float *x, int n, float gain) { while (n--) *x++ *= gain; }

/* Nearest integer, ties to even: adding 1.5 * 2^23 rounds |v| < 2^22 in the low mantissa bits; above, floats are multiples of 0.5. */
static int32_t nearest(float v)
{
    if (v < 4194304.f && v > -4194304.f) { union { float f; uint32_t u; } t; t.f = v + 12582912.f; return (int32_t)(t.u - 0x4B400000u); }
    int32_t i = (int32_t)v; const float f = v - (float)i;
    if (f == 0.5f) i += i & 1; else if (f == -0.5f) i -= i & 1;
    return i;
}
static int32_t s32(float x) { const float v = x * 65536.f; return v >= 2147483520.f ? INT32_MAX : v <= -2147483648.f ? INT32_MIN : nearest(v); }
static int16_t s16(float v) { return v > 32767.f ? 32767 : v < -32768.f ? -32768 : (int16_t)nearest(v); }
void ssc_out_s32(const float *l, const float *r, int32_t *pcm, int n) { while (n--) { *pcm++ = s32(*l++); *pcm++ = s32(*r++); } }
void ssc_out_s16(const float *l, const float *r, int16_t *pcm, int n) { while (n--) { *pcm++ = s16(*l++); *pcm++ = s16(*r++); } }
#endif
