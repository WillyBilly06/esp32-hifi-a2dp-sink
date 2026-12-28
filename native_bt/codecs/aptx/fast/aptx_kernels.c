/*
 * aptX / aptX HD decoder, derived from freeaptx.
 * Copyright (C) 2017       Aurelien Jacobs <aurel@gnuage.org>
 * Copyright (C) 2018-2020  Pali Rohar <pali.rohar@gmail.com>
 * Copyright (C) 2021       Hunter Wardlaw <wardlawhunter@gmail.com>
 *
 * This library is free software; you can redistribute it and/or modify it under the terms of the GNU Lesser General Public License as
 * published by the Free Software Foundation; either version 2.1 of the License, or (at your option) any later version. It is
 * distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; see the license (COPYING next to freeaptx.c) for details.
 */
/* Portable versions of the aptX inner loops (see aptx_kernels.h). Not compiled into Xtensa builds. */
#include "aptx_kernels.h"
#if !APTX_LX6

static int32_t limit(int32_t v, int32_t low, int32_t high) { return v < low ? low : v > high ? high : v; }
static int32_t limit24(int32_t v) { return limit(v, -0x800000, 0x7fffff); }
/* v / 2^n, rounded to even */
static int32_t round_shift(int32_t v, unsigned n) { return (v + (1 << (n - 1)) - 1 + (v >> n & 1)) >> n; }

/* Adaptive predictor: every weight moves 1/256 of the way to +-2^23 (or to 0), then the weights are applied.
 * Returns bits 22..53 of the sum of history[i] * weight[i] / 16. */
static int32_t predict(int32_t *weight, const int32_t *history, int order, int32_t step)
{
    uint32_t high = 0, low = 0;                      /* sum = high * 2^28 + low */
    for (int i = 0; i < order; i++) {
        const int32_t w = weight[i], next = w - ((w + (w >> 8 & 1) + 127 + (history[i + 1] < 0 ? step : -step)) >> 8);
        const int64_t p = (int64_t)next * history[i];
        weight[i] = next; high += (uint32_t)(p >> 32); low += (uint32_t)p >> 4;
        if (i % 12 == 11) { high += low >> 28; low &= 0x0fffffffu; }
    }
    return (int32_t)((high << 6) + (low >> 22));
}

void aptx_band(aptx_band_t *b, int32_t q, int32_t dither, const aptx_band_table_t *t, int32_t *weight, int32_t *history)
{
    /* inverse quantizer */
    const aptx_level_t *l = &t->level[q < 0 ? ~q : q];
    const int64_t p = (int64_t)dither * l->dither; const uint32_t rest = (uint32_t)p;
    int32_t v = (q < 0 ? -l->value : l->value) + (int32_t)(p >> 32);
    v += (rest > 0x80000000u) | ((rest >> 31) & (uint32_t)v);        /* rounded to even */
    const int32_t d = (int32_t)(((int64_t)b->factor * limit24(v)) >> 19);
    const int32_t select = limit(round_shift(32620 * b->select + l->select, 15), 0, t->select_max);
    b->select = select; b->factor = aptx_factors[(select & 255) >> 3] >> ((t->select_max - select) >> 8);

    /* two-pole predictor: weights follow the signs of the last three changes */
    const int32_t change = d + b->difference, sign = (change > 0) - (change < 0), same0 = sign * b->sign0, same1 = sign * b->sign1;
    b->sign0 = b->sign1; b->sign1 = sign | 1;
    const int32_t part = (limit(round_shift(-same1 * b->s1, 1), -0x100000, 0x100000) & ~15) * 16;
    const int32_t s0 = limit(round_shift(254 * b->s0 + 0x800000 * same0 + part, 8), -0x300000, 0x300000), range = 0x3c0000 - s0;
    const int32_t s1 = limit(round_shift(255 * b->s1 + 0xc00000 * same1, 8), -range, range);
    b->s0 = s0; b->s1 = s1;
    const int32_t value = (int32_t)((uint32_t)limit24(d + b->predicted) << 8);
    const int32_t slow = limit24((int32_t)(((int64_t)s0 * b->last + (int64_t)s1 * value) >> 30));
    b->last = value;

    const int order = t->order, pos = b->pos = b->pos ? b->pos - 1 : order;
    history[pos] = history[pos + order + 1] = (int32_t)((uint32_t)d << 4);
    b->difference = limit24(predict(weight, history + pos, order, d > 0 ? 1 << 23 : d < 0 ? -(1 << 23) : 0));
    b->predicted = limit24(slow + b->difference);
}

static int32_t half(uint32_t w, int i) { return (int16_t)(i & 1 ? w >> 16 : w); }
void aptx_filter(const uint32_t *coeff, const int16_t *const *signal, int32_t *out, int count, int shift)
{
    while (count--) {
        const int16_t *s = *signal++; int32_t a = 0, b = 0, c = 0;      /* sum = a * 2^18 + b * 2^9 + c */
        for (int i = 0; i < 16; i++) { c += s[i] * half(coeff[i >> 1], i); b += s[32 + i] * half(coeff[i >> 1], i); }
        for (int i = 0; i < 8; i++) { b += s[i + 3] * half(coeff[8 + (i >> 1)], i); a += s[32 + i + 3] * half(coeff[8 + (i >> 1)], i); }
        b += c >> 9; a += b >> 9;
        const int k = shift - 18; const int32_t up = ((b | c) & 511) ? 1 : a >> k & 1;     /* a remainder of exactly one half rounds to even */
        *out++ = limit24((a + (1 << (k - 1)) - 1 + up) >> k);
    }
}
#endif
