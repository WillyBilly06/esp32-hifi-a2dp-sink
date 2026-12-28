/* Portable versions of the LDAC inner loops (see ldac_kernels.h). Not compiled into Xtensa builds. The order of the float operations
 * and the lack of fused ones is part of the format of the output: keep both. */
#include "ldac_kernels.h"
#include "ldac_tables.h"
#include <string.h>
#if !LDAC_LX6

static float from_bits(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* ---------------- spectrum ---------------- */
int ldac_spec_run(ldac_spec_t *s)
{
    uint32_t pos = s->pos; float *out = s->out;
    for (int u = 0; u < s->qus; u++) {
        const int index = s->qu->wl[u], lines = ldac_qu_lines[u];
        const float step = from_bits(ldac_step[index] + ((uint32_t)(int32_t)s->qu->sf[u] << 23));
        if (pos > s->limit) return 1;
        if (index == 1) {                    /* values -1, 0, 1: 2 or 4 per code */
            for (int i = 0; i < lines; i += 4) {
                const uint32_t x = ldac_peek32(s->bits, pos), code = lines == 2 ? x >> 29 : x >> 25; uint32_t v;
                if (lines == 2) { v = ldac_duo[code]; pos += 3; } else { if (code > 80) return 1; v = ldac_quad[code]; pos += 7; }
                for (int j = 0; j < 4 && j < lines; j++, out += 2) *out = (float)(int32_t)(v << (24 - 8 * j) & 0xff000000u) * step;
            }
            continue;
        }
        const unsigned wl = (unsigned)index + 1; const uint32_t mask = ~(~0u >> wl);
        for (int i = 0; i < lines; i += 2, out += 4, pos += 2 * wl) {
            const uint32_t x = ldac_peek32(s->bits, pos);
            out[0] = (float)(int32_t)(x & mask) * step; out[2] = (float)(int32_t)(x << wl & mask) * step;
        }
    }
    s->pos = pos; s->out = out; return 0;
}
int ldac_residual_run(ldac_spec_t *s, uint32_t step)
{
    uint32_t pos = s->pos; float *out = s->out;
    for (int u = 0; u < s->qus; out += 2 * ldac_qu_lines[u], u++) {
        if (s->qu->rl[u] <= 0) continue;
        const unsigned wl = (unsigned)s->qu->rl[u] + 1; const uint32_t mask = ~(~0u >> wl); const float f = from_bits(step + (wl << 23));
        if (pos > s->limit) return 1;
        for (int i = 0; i < ldac_qu_lines[u]; i += 2, pos += 2 * wl) {
            const uint32_t x = ldac_peek32(s->bits, pos);
            const float a = f * (float)(int32_t)(x & mask), b = f * (float)(int32_t)(x << wl & mask);
            out[2 * i] += a; out[2 * i + 2] += b;
        }
    }
    s->pos = pos; s->out = out; return 0;
}

/* ---------------- transform ---------------- */
typedef struct { float r, i; } cpx;
/* y is reflected by the twiddle (c, s) and added to / subtracted from x; turned: the twiddle is (-s, c). */
static void fly(cpx *x, cpx *y, const float *w, int turned)
{
    const cpx a = *x, b = *y; const float p = b.r * w[0] + b.i * w[1], q = b.r * w[1] - b.i * w[0];
    if (turned) { x->r = a.r - q; x->i = a.i + p; y->r = a.r + q; y->i = a.i - p; }
    else        { x->r = a.r + p; x->i = a.i + q; y->r = a.r - p; y->i = a.i - q; }
}
static void first(cpx *z, const float *f0, const float *f1, const float *f2, const float *f3, float c)
{
    const float p = *f0 * c, q = *f1 * c, a = p + q, b = p - q;
    z[0].r = a + *f2; z[0].i = b + *f3; z[1].r = *f2 - a; z[1].i = *f3 - b;
}
static void pair(cpx *z, int m, const float *w)
{
    fly(&z[0], &z[m], w, 0); fly(&z[2 * m], &z[3 * m], w, 0); fly(&z[0], &z[2 * m], w + 2, 0); fly(&z[m], &z[3 * m], w + 2, 1);
}
static void fft(const float *spec, float *work, const float *tab, const uint8_t *order, int n)
{
    cpx *z = (cpx *)work; const int h = n / 2, q = n / 4;
#define UP(a) (spec + 2 * ((a) + r))
#define DOWN(a) (spec + 2 * ((a) - r))
    for (int g = 0; g < 16; g++, z += n / 32) {
        const int r = order[g];
        first(z, DOWN(h - 1), UP(h), UP(0), DOWN(n - 1), tab[0]); first(z + 2, UP(q), DOWN(n - 1 - q), DOWN(q - 1), UP(n - q), tab[0]);
        fly(&z[0], &z[2], tab + 1, 0); fly(&z[1], &z[3], tab + 1, 1);
        if (n == 256) {
            first(z + 4, UP(96), DOWN(159), DOWN(31), UP(224), tab[0]); first(z + 6, DOWN(95), UP(160), UP(32), DOWN(223), tab[0]);
            fly(&z[4], &z[6], tab + 1, 0); fly(&z[5], &z[7], tab + 1, 1);
            for (int j = 0; j < 4; j++) fly(&z[j], &z[j + 4], tab + 3 + 2 * (j & 1), j >= 2);
        }
    }
    z = (cpx *)work; const float *w = tab + (n == 256 ? 8 : 4); const int m = n / 32;
    for (int j = 0; j < h; j += 4 * m) for (int k = 0; k < m; k++) pair(z + j + k, m, w + 4 * k);
    w += 4 * m; for (int k = 0; k < 4 * m; k++) pair(z + k, 4 * m, w + 4 * k);
}
void ldac_fft_128(const float *spec, float *work, const float *tab, const uint8_t *order) { fft(spec, work, tab, order, 128); }
void ldac_fft_256(const float *spec, float *work, const float *tab, const uint8_t *order) { fft(spec, work, tab, order, 256); }

static int32_t trunc32(float x) { return x >= 2147483648.0f ? INT32_MAX : x < -2147483648.0f ? INT32_MIN : (int32_t)x; }
void ldac_synth(const float *work, const float *tab, float *overlap, int32_t *pcm, int n)
{
    const float *down = work + n - 2; int32_t *up = pcm + n, *low = up - 4;
    for (int i = 0; i < n / 4; i++, work += 2, down -= 2, tab += 8, overlap += 2, up += 4, low -= 4) {
        const float y0 = tab[1] * work[1] + tab[0] * work[0], u1 = tab[1] * work[0] - work[1] * tab[0];
        const float u0 = tab[3] * down[1] + tab[2] * down[0], y1 = tab[3] * down[0] - down[1] * tab[2];
        const float o0 = overlap[1], o1 = overlap[0]; overlap[0] = y0; overlap[1] = y1;
        low[0] = trunc32(u0 * tab[4] - tab[5] * o0 + 0.5f); up[2] = trunc32(0.5f - (tab[4] * o0 + u0 * tab[5]));
        low[2] = trunc32(u1 * tab[6] - tab[7] * o1 + 0.5f); up[0] = trunc32(0.5f - (tab[6] * o1 + u1 * tab[7]));
    }
}
#endif
