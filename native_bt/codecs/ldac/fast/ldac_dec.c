/* LDAC decoder.
 *
 * A frame holds one block per channel (dual channel) or one for both (mono, stereo). A block is
 *   band count, optional extension, gradient       -> how the bits are spread over the 34 quantization units
 *   per channel: scale factors (one per unit)      -> with the gradient: word length of every unit
 *                spectrum, residual                -> value * step, highest precision units in two parts
 * followed by an inverse MDCT with sine window. The inner loops are in ldac_kernels.c / *_lx6.S.
 *
 * Buffers. The two spectra lie in the PCM buffer, one in the even and one in the odd words, like the samples that replace them:
 *   pcm (2 N words)  spectrum -> work (N words) -> pcm, channel after channel
 * The transform of N lines gives 2 N samples with N/2 different values in each half, so N/2 values per channel are the whole overlap.
 *
 * A frame is first read without length checks inside a unit. If anything is wrong with it, it is read again by the same code with a
 * check on every read, which decides what happens (unpack(.., 1)). */
#include "ldac_dec.h"
#include "ldac_kernels.h"
#include "ldac_tables.h"
#include <string.h>

/* 1: copy the transform constants (2.7 KB for 96 kHz) to RAM, away from the instruction cache. */
#ifndef LDAC_TABLES_IN_RAM
#define LDAC_TABLES_IN_RAM 1
#endif
#define INLINE static inline __attribute__((always_inline))
#define NOINLINE static __attribute__((noinline))
#define BODY_MAX 512u                        /* bytes of a frame without its header */
#define BIT_WORDS (BODY_MAX / 4 + 10)

struct ldac_dec {
    int n;                                   /* samples per frame and channel */
    uint8_t channels, blocks, max_bands;
    int32_t *pcm;                            /* 2 N words, also the spectra */
    float *work, *overlap[2];
    const float *tab;
    uint32_t bits[BIT_WORDS];                /* the frame as big-endian words, zeros behind it */
};

/* ------------------------------------------------ bit reader ------------------------------------------------ */

typedef struct { const uint32_t *bits; uint32_t pos, limit; int over; } reader_t;
INLINE uint32_t get(reader_t *r, unsigned n, const int checked)
{
    if (checked && r->pos >= r->limit) { r->over = 1; return 0; }
    const uint32_t v = ldac_peek32(r->bits, r->pos) >> (32 - n); r->pos += n; return v;
}
INLINE int symbol(reader_t *r, const ldac_code_t *c, const int checked)
{
    const int s = c->sym[get(r, c->bits, checked)]; r->pos -= c->bits - c->len[s]; return s;
}

/* ------------------------------------------------ side information ------------------------------------------------ */

typedef struct { int mode, adjust; int8_t grad[50]; } gradient_t;

/* Offsets of the word lengths: two levels with a curved ramp between two units. Returns nonzero for an invalid frame. */
INLINE int read_gradient(reader_t *r, gradient_t *g, int qus, const int checked)
{
    int from, to, low, high;
    g->mode = (int)get(r, 2, checked);
    if (g->mode == 0) {
        if ((from = (int)get(r, 6, checked)) >= 50) return 1;
        if ((to = (int)get(r, 6, checked) + 1) >= 50 || to < from) return 1;
        low = (int)get(r, 5, checked); high = (int)get(r, 5, checked);
    } else {
        if ((from = (int)get(r, 5, checked)) > 26) return 1;
        low = (int)get(r, 5, checked); to = 26; high = 31;
    }
    if ((g->adjust = (int)get(r, 5, checked)) > qus) return 1;
    int i = 0;
    for (; i < from; i++) g->grad[i] = (int8_t)-low;
    if (to > from) {
        const int n = to - from, d = high - low; const uint8_t *shape = ldac_grad_shape + n * (n - 1) / 2;
        for (; i < to; i++) { const int s = *shape++; g->grad[i] = (int8_t)(-low - (d > 0 ? (s * (d - 1) >> 8) + 1 : d < 0 ? -((s * (-d - 1) >> 8) + 1) : 0)); }
    }
    for (; i < qus; i++) g->grad[i] = (int8_t)-high;
    return 0;
}

/* Scale factors of one channel; first: those of the block's first channel, if this is the second one. */
INLINE int read_scale_factors(reader_t *r, int8_t *sf, const int8_t *first, int qus, const int checked)
{
    if (!get(r, 1, checked)) {                                       /* coded differences along the units */
        const unsigned k = get(r, 2, checked); const int offset = (int)get(r, 5, checked); const uint8_t *w = ldac_sf_weight[get(r, 3, checked)];
        const ldac_code_t *const c = &ldac_sf0[k]; const int mask = (8 << k) - 1; int v = (int)get(r, k + 3, checked);
        sf[0] = (int8_t)(v + offset - w[0]);
        for (int i = 1; i < qus; i++) { v = (v + symbol(r, c, checked)) & mask; sf[i] = (int8_t)(v + offset - w[i]); }
    } else if (first) {                                              /* coded differences to the first channel */
        const unsigned k = get(r, 2, checked); const ldac_code_t *const c = &ldac_sf1[k]; const int sign = 2 << k;
        for (int i = 0; i < qus; i++) { const int v = symbol(r, c, checked); sf[i] = (int8_t)((first[i] + ((v ^ sign) - sign)) & 31); }
    } else {                                                         /* plain numbers */
        const unsigned k = get(r, 2, checked) + 2;
        if (k > 4) for (int i = 0; i < qus; i++) sf[i] = (int8_t)get(r, k, checked);
        else {
            const int offset = (int)get(r, 5, checked); const uint8_t *w = ldac_sf_weight[get(r, 3, checked)];
            for (int i = 0; i < qus; i++) sf[i] = (int8_t)((int)get(r, k, checked) + offset - w[i]);
        }
    }
    for (int i = 0; i < qus; i++) if (sf[i] > 31) return 1;
    return 0;
}

/* Word length of every unit from its scale factor, the gradient and (mode 1..3) the steps between neighbouring scale factors.
 * Returns nonzero if a unit has a residual. */
INLINE int word_lengths(const gradient_t *g, ldac_qu_t *q, int qus)
{
    int residual = 0, last = q->sf[0], step = 0;                     /* step: scale factor of this unit minus the one before */
    for (int i = 0; i < qus; i++) {
        int w = last + g->grad[i];
        if (g->mode) {
            const int next = i + 1 < qus ? q->sf[i + 1] : last, fall = last - next;
            if (step > 1) w += step > 5 ? 5 : step - 1;
            if (fall > 1) w += fall > 5 ? 5 : fall - 1;
            step = -fall; last = next;
            if (w > 0) w = g->mode == 1 ? w >> 1 : g->mode == 2 ? w * 3 >> 3 : w >> 2;
        } else if (i + 1 < qus) last = q->sf[i + 1];
        if (w < 1) w = 1;
        if (i < g->adjust) w++;
        int rest = 0;
        if (w > 15) { rest = w - 15 > 15 ? 15 : w - 15; w = 15; residual = 1; }
        q->wl[i] = (int8_t)w; q->rl[i] = (int8_t)rest;
    }
    return residual;
}

/* ------------------------------------------------ frame data ------------------------------------------------ */

/* ldac_spec_run / ldac_residual_run with a check on every read */
NOINLINE int spectrum_checked(reader_t *r, const ldac_qu_t *q, int qus, float **line, int residual, uint32_t rstep)
{
    float *out = *line; union { uint32_t u; float f; } step;
    for (int u = 0; u < qus; u++) {
        const int index = residual ? q->rl[u] : q->wl[u], lines = ldac_qu_lines[u]; const unsigned wl = (unsigned)index + 1;
        if (residual && index <= 0) { out += 2 * lines; continue; }
        step.u = residual ? rstep + (wl << 23) : ldac_step[index] + ((uint32_t)(int32_t)q->sf[u] << 23);
        if (!residual && index == 1) {
            for (int i = 0; i < lines; i += 4) {
                const uint32_t code = get(r, lines == 2 ? 3 : 7, 1); if (lines > 2 && code > 80) return 1;
                const uint32_t v = lines == 2 ? ldac_duo[code] : ldac_quad[code];
                for (int j = 0; j < 4 && j < lines; j++, out += 2) *out = (float)(int32_t)(v << (24 - 8 * j) & 0xff000000u) * step.f;
            }
        } else for (int i = 0; i < lines; i++, out += 2) {
            const float v = (float)(int32_t)(get(r, wl, 1) << (32 - wl)) * step.f;
            if (residual) *out += v; else *out = v;
        }
    }
    *line = out; return 0;
}

/* The whole frame into the two spectra. Returns 0 if it is valid. */
INLINE int unpack(ldac_dec_t *d, reader_t *r, const int checked)
{
    const int per_block = d->channels / d->blocks; ldac_qu_t q[2]; gradient_t g;
    for (int b = 0; b < d->blocks; b++) {
        const unsigned bands = get(r, 4, checked) + 2; if (bands > d->max_bands) return 1;
        const int qus = ldac_band_qus[bands];
        if (get(r, 1, checked) && get(r, 2, checked) == 3)           /* extension data: skipped */
            for (int c = 0; c < per_block; c++) for (int n = (int8_t)get(r, 7, checked); n > 0; n -= 16) (void)get(r, 16, checked);
        if (read_gradient(r, &g, qus, checked)) return 1;
        for (int c = 0; c < per_block; c++) {
            float *const spectrum = (float *)d->pcm + b + c, *line = spectrum;
            if (read_scale_factors(r, q[c].sf, c ? q[0].sf : 0, qus, checked)) return 1;
            const int residual = word_lengths(&g, &q[c], qus);
            const uint32_t rstep = ldac_rstep[q[c].rl[0]] + ((uint32_t)(int32_t)q[c].sf[0] << 23);
            if (checked) {
                if (spectrum_checked(r, &q[c], qus, &line, 0, 0)) return 1;
            } else {
                ldac_spec_t s = {r->bits, r->pos, r->limit, &q[c], qus, spectrum};
                if (ldac_spec_run(&s)) return 1;
                r->pos = s.pos; line = s.out;
            }
            for (float *const end = spectrum + 2 * d->n; line < end; line += 2) *line = 0.0f;
            if (residual) {
                line = spectrum;
                if (checked) (void)spectrum_checked(r, &q[c], qus, &line, 1, rstep);
                else {
                    ldac_spec_t s = {r->bits, r->pos, r->limit, &q[c], qus, spectrum};
                    if (ldac_residual_run(&s, rstep)) return 1;
                    r->pos = s.pos;
                }
            }
        }
        if (r->pos > r->limit) return 1;
        if ((r->pos & 7) && get(r, 8 - (r->pos & 7), checked)) return 1;     /* zeros up to the next byte */
    }
    for (int n = (int)(r->limit - r->pos) >> 3; n > 0; n--) if (get(r, 8, checked) != 1) return 1;   /* fill bytes */
    return 0;
}
NOINLINE int unpack_checked(ldac_dec_t *d, reader_t *r) { return unpack(d, r, 1); }

/* The frame data as big-endian words, followed by zeros. */
static void load_bits(uint32_t *bits, const uint8_t *in, unsigned bytes)
{
    const unsigned words = (bytes + 3) >> 2, skip = 8u * ((unsigned)(uintptr_t)in & 3u);
    const uint32_t *w = (const uint32_t *)((uintptr_t)in & ~(uintptr_t)3), *const last = (const uint32_t *)((uintptr_t)(in + bytes - 1) & ~(uintptr_t)3);
    uint32_t cur = __builtin_bswap32(*w);
    for (unsigned i = 0; i < words; i++) {
        const uint32_t next = w < last ? __builtin_bswap32(w[1]) : 0; w++;
        bits[i] = skip ? cur << skip | next >> (32 - skip) : cur; cur = next;
    }
    if (bytes & 3) bits[words - 1] &= ~0u << (32 - 8 * (bytes & 3));
    memset(bits + words, 0, 40);
}

bool ldac_dec_frame(ldac_dec_t *d, const uint8_t *frame, unsigned size)
{
    if (size <= 3 || size > BODY_MAX + 3) return false;
    load_bits(d->bits, frame + 3, size - 3);
    reader_t r = {d->bits, 0, 8 * (size - 3), 0};
    if (unpack(d, &r, 0)) {
        r = (reader_t){d->bits, 0, 8 * (size - 3), 0};
        if (unpack_checked(d, &r)) return false;
    }
    for (int c = 0; c < d->channels; c++) {
        (d->n == 256 ? ldac_fft_256 : ldac_fft_128)((float *)d->pcm + c, d->work, d->tab, ldac_order);
        ldac_synth(d->work, d->tab + LDAC_FFT_FLOATS(d->n), d->overlap[c], d->pcm + c, d->n);
    }
    if (d->channels == 1) for (int i = 1; i < d->n; i++) d->pcm[i] = d->pcm[2 * i];
    return !r.over;
}

/* ------------------------------------------------ setup ------------------------------------------------ */

/* struct, pcm, work, overlap, constants */
static uint32_t table_bytes(unsigned n) { return LDAC_TABLES_IN_RAM ? (n == 256 ? sizeof ldac_tab_256 : sizeof ldac_tab_128) : 0; }
uint32_t ldac_dec_bytes(unsigned samples, ldac_dec_mode_t mode)
{
    if ((samples != 128 && samples != 256) || (unsigned)mode > LDAC_DEC_STEREO) return 0;
    return (uint32_t)((sizeof(ldac_dec_t) + 7) & ~7u) + (12 + (mode == LDAC_DEC_MONO ? 2 : 4)) * samples + table_bytes(samples);
}
void ldac_dec_init(ldac_dec_t *d, unsigned samples, ldac_dec_mode_t mode)
{
    d->n = (int)samples; d->channels = mode == LDAC_DEC_MONO ? 1 : 2; d->blocks = mode == LDAC_DEC_DUAL ? 2 : 1; d->max_bands = samples == 256 ? 16 : 12;
    d->pcm = (int32_t *)((uint8_t *)d + ((sizeof(ldac_dec_t) + 7) & ~7u)); d->work = (float *)(d->pcm + 2 * samples);
    d->overlap[0] = d->work + samples; d->overlap[1] = d->overlap[0] + (d->channels - 1) * (int)samples / 2;
    d->tab = samples == 256 ? ldac_tab_256 : ldac_tab_128;
    if (table_bytes(samples)) d->tab = memcpy(d->overlap[1] + samples / 2, d->tab, table_bytes(samples));
    ldac_dec_reset(d);
}
void ldac_dec_reset(ldac_dec_t *d) { memset(d->overlap[0], 0, (size_t)d->channels * (size_t)d->n / 2 * sizeof(float)); }
int32_t *ldac_dec_pcm(ldac_dec_t *d) { return d->pcm; }
