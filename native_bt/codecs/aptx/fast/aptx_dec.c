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
/* A codeword holds one quantized value for each of four subbands. Per subband: inverse quantizer with adaptive step and dither, two-pole
 * predictor, 6..24 tap adaptive predictor over the past differences. Two stages of 16-tap filters turn four subband values into four
 * samples. All arithmetic is exact, rounding to even; the 64-bit sums are built from 32-bit parts (see aptx_kernels.h). */
#include "aptx_dec.h"
#include "aptx_kernels.h"
#include "aptx_tables.h"
#include <string.h>

#define LATENCY 90                           /* samples */
#define LEAD ((LATENCY + 3) / 4)             /* codewords before the first output */
#define TAPS 16
#define ORDERS 54                            /* 24 + 12 + 6 + 12 */

typedef struct {
    int32_t code_history, q[4];
    aptx_band_t band[4];
    int32_t weight[ORDERS];
    int32_t history[2 * (ORDERS + 4)];       /* every value twice, order + 1 places apart: always one block of order + 1 values */
    int16_t signal[6][2][2 * TAPS];          /* filter inputs, also twice: two inner pairs, outer pair; low and high parts, see aptx_filter */
} channel_t;
struct aptx_dec {
    size_t sync_words, dropped;
    channel_t channel[2];
    uint8_t hd, sync, lead, pending, filter_pos; /* filter_pos: place of the newest inner value (inner filters: one per codeword) */
    uint8_t cache[6];
};
static const uint8_t WEIGHT[4] = {0, 24, 36, 42}, HISTORY[4] = {0, 50, 76, 90};

static inline __attribute__((always_inline)) void put(int16_t (*s)[2 * TAPS], unsigned at, int32_t v)
{
    s[0][at] = s[0][at + TAPS] = (int16_t)(v & 511); s[1][at] = s[1][at + TAPS] = (int16_t)(v >> 9);
}
/* The first filter of a pair reads its signal from the oldest value on, the second one from the newest on (its coefficients are mirrored). */
static inline __attribute__((always_inline)) void push(int16_t (*s)[2][2 * TAPS], unsigned pos, int32_t low, int32_t high)
{
    put(s[0], pos, low - high); put(s[1], TAPS - 1 - pos, low + high);
}
static void synthesis(channel_t *c, unsigned pos, int32_t out[4])
{
    int32_t mid[4]; const int16_t *in[4]; const unsigned next = (pos + 1) & (TAPS - 1);
    for (int i = 0; i < 2; i++) {
        push(&c->signal[2 * i], pos, c->band[2 * i].last >> 8, c->band[2 * i + 1].last >> 8);
        in[2 * i] = c->signal[2 * i][0] + next; in[2 * i + 1] = c->signal[2 * i + 1][0] + TAPS - 1 - pos;
    }
    aptx_filter(aptx_inner, in, mid, 4, 22);
    for (int i = 0; i < 2; i++) {            /* two values per codeword */
        const unsigned at = (2 * pos + (unsigned)i) & (TAPS - 1);
        push(&c->signal[4], at, mid[i], mid[2 + i]);
        in[0] = c->signal[4][0] + ((at + 1) & (TAPS - 1)); in[1] = c->signal[5][0] + TAPS - 1 - at;
        aptx_filter(aptx_outer, in, out + 2 * i, 2, 21);
    }
}

static inline int32_t field(uint32_t word, unsigned from, unsigned bits) { return (int32_t)(word << (32 - from - bits)) >> (32 - bits); }
/* One codeword; out: four samples of each channel. Returns true if the parity is wrong. */
static bool codeword(aptx_dec_t *d, const uint8_t *in, int32_t out[2][4])
{
    const int hd = d->hd; int parity = 0;
    for (int n = 0; n < 2; n++) {
        channel_t *const c = &d->channel[n]; int32_t *const q = c->q;
        /* dither from the low bits of the last codewords */
        c->code_history = (int32_t)((uint32_t)(((q[0] & 3) + ((q[1] & 2) << 1) + ((q[2] & 1) << 3)) << 8) + ((uint32_t)c->code_history << 4));
        const int64_t m = (int64_t)5184443 * (c->code_history >> 7); const uint32_t dither = (uint32_t)m * 4 + (uint32_t)(m >> 22);
        uint32_t w;
        if (hd) { w = (uint32_t)in[0] << 16 | in[1] << 8 | in[2]; in += 3; q[0] = field(w, 0, 9); q[1] = field(w, 9, 6); q[2] = field(w, 15, 4); q[3] = field(w, 19, 5); }
        else { w = (uint32_t)in[0] << 8 | in[1]; in += 2; q[0] = field(w, 0, 7); q[1] = field(w, 7, 4); q[2] = field(w, 11, 2); q[3] = field(w, 13, 3); }
        parity ^= q[3];                      /* its low bit is the parity of the codeword ... */
        q[3] = (q[3] & ~1) | (((dither >> 25) ^ (uint32_t)(q[0] ^ q[1] ^ q[2] ^ q[3])) & 1);     /* ... and restored from the others */
        for (int i = 0; i < 4; i++) aptx_band(&c->band[i], q[i], (int32_t)(dither << (23 - 5 * i)), &aptx_bands[hd][i], c->weight + WEIGHT[i], c->history + HISTORY[i]);
    }
    const int last = d->sync == 7; d->sync = (d->sync + 1) & 7;          /* odd in every eighth codeword */
    for (int n = 0; n < 2; n++) synthesis(&d->channel[n], d->filter_pos, out[n]);
    d->filter_pos = (d->filter_pos + 1) & (TAPS - 1);
    return (parity & 1) ^ last;
}

size_t aptx_dec_decode(aptx_dec_t *d, const uint8_t *in, size_t bytes, int32_t *out, size_t out_bytes, size_t *written)
{
    const size_t size = d->hd ? 6 : 4; size_t used, done = 0; int32_t s[2][4];
    for (used = 0; used + size <= bytes && (done + 32 <= out_bytes || d->lead); used += size) {
        if (codeword(d, in + used, s)) break;
        int i = 0;
        if (d->lead) { if (--d->lead) continue; i = LATENCY % 4; }
        for (; i < 4; i++, done += 8) { *out++ = (int32_t)((uint32_t)s[0][i] << 8); *out++ = (int32_t)((uint32_t)s[1][i] << 8); }
    }
    *written = done; return used;
}

/* ------------------------------------------------ synchronisation ------------------------------------------------ */

static void reset_keep_cache(aptx_dec_t *d)
{
    const size_t words = d->sync_words, dropped = d->dropped; const uint8_t pending = d->pending; uint8_t cache[6];
    memcpy(cache, d->cache, 6); aptx_dec_reset(d); memcpy(d->cache, cache, 6);
    d->pending = pending; d->sync_words = words; d->dropped = dropped;
}
static void count_good(aptx_dec_t *d, size_t bytes, size_t size, size_t *dropped)
{
    if (!d->dropped || bytes < size) return;
    d->dropped += bytes; d->sync_words += bytes / size;
    if (d->sync_words >= LEAD) { *dropped += d->dropped; d->dropped = d->sync_words = 0; }
}
size_t aptx_dec_sync(aptx_dec_t *d, const uint8_t *in, size_t bytes, int32_t *out, size_t out_bytes, size_t *written, bool *synced, size_t *dropped)
{
    const size_t size = d->hd ? 6 : 4; size_t used = 0, done = 0, step, n, got;
    *synced = false; *dropped = 0;
#define ROOM (done + 32 <= out_bytes || d->lead || d->dropped)
    /* bytes left over from the last call */
    if (d->pending && size - 1 - d->pending <= bytes) while (d->pending < size - 1) d->cache[d->pending++] = in[used++];
    while (d->pending == size - 1 && used < size && used < bytes && ROOM) {
        d->cache[size - 1] = in[used++];
        got = aptx_dec_decode(d, d->cache, size, out + done / 4, out_bytes - done, &n); done += n;
        count_good(d, got, size, dropped);
        if (got < size) {
            reset_keep_cache(d); *synced = false; d->dropped++; d->sync_words = 0;
            for (size_t i = 0; i < size - 1; i++) d->cache[i] = d->cache[i + 1];
        } else { if (!d->dropped) *synced = true; d->pending = 0; }
    }
    if (d->pending == size - 1 && used == size) { used = 0; d->pending = 0; }      /* everything is in the input buffer now */
    while (used + size <= bytes && ROOM) {
        step = ((out_bytes - done) / 4 * 8 + d->lead) * size;
        if (step > (bytes - used) / size * size) step = (bytes - used) / size * size;
        if (d->dropped && step > (LEAD - d->sync_words) * size) step = (LEAD - d->sync_words) * size;
        got = aptx_dec_decode(d, in + used, step, out + done / 4, out_bytes - done, &n); used += got; done += n;
        count_good(d, got, size, dropped);
        if (got < step) { reset_keep_cache(d); *synced = false; used++; d->dropped++; d->sync_words = 0; }
        else if (!d->dropped) *synced = true;
    }
#undef ROOM
    if (used + size > bytes) while (used < bytes) d->cache[d->pending++] = in[used++];
    *written = done; return used;
}
unsigned aptx_dec_pending(const aptx_dec_t *d) { return d->pending; }
bool aptx_dec_lost(const aptx_dec_t *d) { return d->dropped != 0; }

/* ------------------------------------------------ setup ------------------------------------------------ */

size_t aptx_dec_bytes(void) { return (sizeof(aptx_dec_t) + 7) & ~(size_t)7; }
void aptx_dec_reset(aptx_dec_t *d)
{
    const uint8_t hd = d->hd; memset(d, 0, sizeof *d); d->hd = hd; d->lead = LEAD;
    for (int n = 0; n < 2; n++) for (int i = 0; i < 4; i++) d->channel[n].band[i].sign0 = d->channel[n].band[i].sign1 = 1;
}
void aptx_dec_init(aptx_dec_t *d, bool hd) { d->hd = hd; aptx_dec_reset(d); }
