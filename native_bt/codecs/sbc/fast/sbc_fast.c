/******************************************************************************
 *
 *  Copyright (C) 2014 The Android Open Source Project
 *  Copyright 2003 - 2004 Open Interface North America, Inc. All rights reserved.
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at:
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 *
 ******************************************************************************/

/* SBC decoder: subband samples and synthesis filter bank (from decoder-private.c, dequant.c, synthesis-sbc.c, synthesis-8-generated.c and
 * synthesis-dct8.c of the Open Interface decoder). Same results. The loops are in sbc_loops_lx6.S on the ESP32. */
#include "common/bt_target.h"
#include "oi_codec_sbc_private.h"
#include "oi_bitstream.h"
#include "sbc_fast.h"

#define OFFSET 1555931970u                             /* SBC_DEQUANT_LONG_SCALED_OFFSET */
extern const OI_UINT32 dequant_long_scaled[17];

static uint32_t swapped(uint32_t v) { return v << 24 | (v & 0xff00u) << 8 | (v >> 8 & 0xff00u) | v >> 24; }

#if !defined(__XTENSA__)
static int32_t high(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b >> 32); }
static int32_t half(int32_t v) { return v / 2; }
static int32_t rounded(int32_t v, int n) { return (int32_t)((uint32_t)v + (1u << (n - 1))) >> n; }
static int32_t times(int32_t c, int32_t v) { return (int32_t)((uint32_t)high(c, v) << 2); }

void sbc_samples(sbc_bits_t *b, const sbc_band_t *band, int bands, int32_t *to, int blocks)
{
    while (blocks--) {
        int i;
        for (i = 0; i < bands; i++) {
            const uint32_t v = b->pos ? b->w0 << b->pos | b->w1 >> (32 - b->pos) : b->w0;
            *to++ = (int32_t)((band[i].bits ? v >> (32 - band[i].bits) : 0) * band[i].factor + band[i].offset) >> band[i].shift;
            b->pos += band[i].bits;
            if (b->pos >= 32) {
                b->pos -= 32;
                b->w0 = b->w1;
                b->w1 = swapped(*b->next++);
            }
        }
    }
}
void sbc_block8(const int32_t *s, int16_t *memory, int16_t *pcm, int step, const int32_t *window)
{
    enum { C4 = 759250125, C6 = 410903207, Q0 = 581104888, Q1 = 1402911301 };
    const int32_t a0 = s[0] + s[7], a1 = s[1] + s[6], a2 = s[2] + s[5], a3 = s[3] + s[4], b0 = a0 + a3, b3 = a0 - a3, b1 = a1 + a2, b2 = times(C4, a1 - a2 + b3);
    const int32_t c4 = s[3] - s[4], c5 = s[2] - s[5], c6 = s[1] - s[6], c7 = s[0] - s[7];
    const int32_t d4 = half(c4 + c5), d5 = times(C4, half(c5 + c6)), d6 = half(c6 + c7), d7 = half(c7), t = times(C6, d6 - d4), e4 = times(Q0, d4) - t, e6 = times(Q1, d6) - t;
    int32_t sum[8] = {0};
    int i;
    memory[0] = (int16_t)rounded(b0 + b1, 16);
    memory[4] = (int16_t)rounded(b0 - b1, 16);
    memory[6] = (int16_t)rounded(b3 - b2, 15);
    memory[2] = (int16_t)rounded(b3 + b2, 16);
    memory[3] = (int16_t)rounded(d7 - d5 - e4, 15);
    memory[5] = (int16_t)rounded(d7 - d5 + e4, 15);
    memory[7] = (int16_t)rounded(d7 + d5 - e6, 13);
    memory[1] = (int16_t)rounded(d7 + d5 + e6, 15);
    for (i = 0; i < SBC_WINDOW_WORDS; i++) {
        const signed char *const use = sbc_window_use[i];
        const int32_t x = memory[use[0]];
        sum[use[2]] += use[1] ? high(x << 16, window[i]) : (int32_t)((uint32_t)x * (uint32_t)window[i]);
    }
    for (i = 0; i < 8; i++) {
        const int32_t v = sum[i] / 32768;
        pcm[i * step] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}
#endif

/* Both forms of the original, with and without joint stereo. */
void dbt_sbc_read_samples(OI_CODEC_SBC_DECODER_CONTEXT *context, const OI_BITSTREAM *start)
{
    OI_CODEC_SBC_COMMON_CONTEXT *const c = &context->common;
    const int subbands = c->frameInfo.nrof_subbands, bands = c->frameInfo.nrof_channels * subbands, blocks = c->frameInfo.nrof_blocks;
    const uintptr_t at = (uintptr_t)start->ptr.r - 3;  /* three bytes are in start->value, 8 to 15 bits of the first word are used up */
    const uint32_t *const word = (const uint32_t *)(at & ~(uintptr_t)3);
    sbc_bits_t b = {word + 2, swapped(word[0]), swapped(word[1]), (int)(at & 3) * 8 + (int)start->bitPtr - 8};
    sbc_band_t band[16];
    int i;
    if (b.pos >= 32) {
        b.pos -= 32;
        b.w0 = b.w1;
        b.w1 = swapped(*b.next++);
    }
    for (i = 0; i < bands; i++) {
        const int bits = c->bits.uint8[i];
        const uint32_t factor = bits > 1 ? dequant_long_scaled[bits] : 0;
        band[i] = (sbc_band_t){bits, 2 * factor, bits > 1 ? factor - OFFSET : 0, 15 - c->scale_factor[i]};
    }
    sbc_samples(&b, band, bands, c->subdata, blocks);
    if (c->frameInfo.mode == SBC_JOINT_STEREO) {
        const unsigned joined = (unsigned)c->frameInfo.join << (8 - subbands);
        for (i = 0; i < subbands; i++) if (joined & 0x80u >> i) {
            OI_INT32 *s = c->subdata + i;
            int n;
            for (n = blocks; n--; s += bands) {
                const OI_INT32 mid = s[0], side = s[subbands];
                s[0] = mid + side;
                s[subbands] = mid - side;
            }
        }
    }
}

/* Four subbands: cos(pi/4), .. in Q14, upper half of the word, then the window */
static const int32_t sbc_constants4[4 + 21] = {
    11585 * 65536, 21407 * 65536, -15137 * 65536, -8867 * 65536,
    0, 97, 270, 495, 694, 704, 338, -554, 1974, 3697, 5224,
    5824, 4681, 1109, -5214, -14047, 24529, 35274, 44618, 50984, 53243
};
#if !defined(__XTENSA__)
void sbc_block4(const int32_t *s, int16_t *memory, int16_t *pcm, int step, const int32_t *c)
{
    const int32_t f0 = s[0] - s[3], f1 = s[0] + s[3], f2 = s[1] - s[2], f3 = s[1] + s[2], f9 = times(c[2], f0 + f2), *const w = c + 4;
    const int32_t y0 = -rounded(f1 + f3, 15), y2 = -rounded(times(c[0], f1 - f3), 15), y3 = -rounded(times(c[1], f0) + f9, 15), y1 = -rounded(times(c[3], f2) - f9, 15);
    const int16_t *const m = memory;
    int32_t sum[4];
    int i;
    memory[0] = (int16_t)-y2;
    memory[1] = (int16_t)-y3;
    memory[2] = 0;
    memory[3] = (int16_t)y3;
    memory[4] = (int16_t)y2;
    memory[5] = memory[7] = (int16_t)y1;
    memory[6] = (int16_t)y0;
    sum[0] = w[4] * (m[12] + m[76]) + w[8] * (m[16] - m[64]) + w[12] * (m[28] + m[60]) + w[16] * (m[32] - m[48]) + w[20] * m[44];
    sum[1] = w[1] * m[1] + w[3] * m[77] + w[5] * m[13] + w[7] * m[65] + w[9] * m[17] + w[11] * m[61] + w[13] * m[29] + w[15] * m[49] + w[17] * m[33] + w[19] * m[45];
    sum[2] = w[2] * m[78] + w[6] * m[14] + w[10] * m[62] + w[14] * m[30] + w[18] * m[46];
    sum[3] = w[1] * m[79] + w[3] * m[3] + w[5] * m[67] + w[7] * m[15] + w[9] * m[63] + w[11] * m[19] + w[13] * m[51] + w[15] * m[31] + w[17] * m[47] + w[19] * m[35];
    for (i = 0; i < 4; i++) {
        const int32_t v = rounded(-sum[i], 15);
        pcm[i * step] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}
#endif

PRIVATE void OI_SBC_SynthFrame(OI_CODEC_SBC_DECODER_CONTEXT *context, OI_INT16 *pcm, OI_UINT start_block, OI_UINT nrof_blocks)
{
    OI_CODEC_SBC_COMMON_CONTEXT *const c = &context->common;
    const OI_UINT channels = c->frameInfo.nrof_channels, subbands = c->frameInfo.nrof_subbands, stride = c->pcmStride == 1 ? 1 : 2;
    const OI_INT32 *s = c->subdata + 8 * channels * start_block;
    OI_UINT offset = c->filterBufferOffset, ch;
    for (; nrof_blocks--; pcm += subbands * stride) {
        if (offset == 0) {                             /* newest first; at the start of the buffer: 72 values back to its end */
            for (ch = 0; ch < channels; ch++) shift_buffer(c->filterBuffer[ch] + c->filterBufferLen - 72, c->filterBuffer[ch], 72);
            offset = c->filterBufferLen - 80;
        } else offset -= 8;
        for (ch = 0; ch < channels; ch++, s += subbands) {
            SBC_BUFFER_T *const memory = c->filterBuffer[ch] + offset;
            if (subbands == 8) sbc_block8(s, memory, pcm + ch, (int)stride, sbc_window);
            else sbc_block4(s, memory, pcm + ch, (int)stride, sbc_constants4);
        }
    }
    c->filterBufferOffset = offset;
}
