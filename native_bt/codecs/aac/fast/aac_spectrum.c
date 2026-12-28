/* ***** BEGIN LICENSE BLOCK *****  
 * Source last modified: $Id: huffman.c,v 1.2 2005/05/24 16:01:55 albertofloyd Exp $ 
 *   
 * Portions Copyright (c) 1995-2005 RealNetworks, Inc. All Rights Reserved.  
 *       
 * The contents of this file, and the files included with this file, 
 * are subject to the current version of the RealNetworks Public 
 * Source License (the "RPSL") available at 
 * http://www.helixcommunity.org/content/rpsl unless you have licensed 
 * the file under the current version of the RealNetworks Community 
 * Source License (the "RCSL") available at 
 * http://www.helixcommunity.org/content/rcsl, in which case the RCSL 
 * will apply. You may also obtain the license terms directly from 
 * RealNetworks.  You may not use this file except in compliance with 
 * the RPSL or, if you have a valid RCSL with RealNetworks applicable 
 * to this file, the RCSL.  Please see the applicable RPSL or RCSL for 
 * the rights, obligations and limitations governing use of the 
 * contents of the file. 
 *   
 * This file is part of the Helix DNA Technology. RealNetworks is the 
 * developer of the Original Code and owns the copyrights in the 
 * portions it created. 
 *   
 * This file, and the files included with this file, is distributed 
 * and made available on an 'AS IS' basis, WITHOUT WARRANTY OF ANY 
 * KIND, EITHER EXPRESS OR IMPLIED, AND REALNETWORKS HEREBY DISCLAIMS 
 * ALL SUCH WARRANTIES, INCLUDING WITHOUT LIMITATION, ANY WARRANTIES 
 * OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, QUIET 
 * ENJOYMENT OR NON-INFRINGEMENT. 
 *  
 * Technology Compatibility Kit Test Suite(s) Location:  
 *    http://www.helixcommunity.org/content/tck  
 *  
 * Contributor(s):  
 *   
 * ***** END LICENSE BLOCK ***** */  

/* AAC-LC decoder: spectrum decoding (from huffman.c, dequant.c and stproc.c of the Helix decoder). Same results; the codewords are turned
 * into signal values directly with a small table per band, instead of integers that are read again by the inverse quantizer.
 * Bands with pulse data, which are rare, still go the long way. */
#include "aac_fast.h"
#include "coder.h"
#include "assembly.h"
#include "helix_internal_guards.h"
#include <string.h>

/* ------------------------------------------------------------------ inverse quantizer */

#define SF_OFFSET 100
static const int pow14[4] = { 
	0x40000000, 0x4c1bf829, 0x5a82799a, 0x6ba27e65
};
static const int pow43_14[4][16] = {
	{
	0x00000000, 0x10000000, 0x285145f3, 0x453a5cdb, /* Q28 */
	0x0cb2ff53, 0x111989d6, 0x15ce31c8, 0x1ac7f203, /* Q25 */
	0x20000000, 0x257106b9, 0x2b16b4a3, 0x30ed74b4, /* Q25 */
	0x36f23fa5, 0x3d227bd3, 0x437be656, 0x49fc823c, /* Q25 */
	},
	{
	0x00000000, 0x1306fe0a, 0x2ff221af, 0x52538f52, 
	0x0f1a1bf4, 0x1455ccc2, 0x19ee62a8, 0x1fd92396, 
	0x260dfc14, 0x2c8694d8, 0x333dcb29, 0x3a2f5c7a, 
	0x4157aed5, 0x48b3aaa3, 0x50409f76, 0x57fc3010, 
	},
	{
	0x00000000, 0x16a09e66, 0x39047c0f, 0x61e734aa, 
	0x11f59ac4, 0x182ec633, 0x1ed66a45, 0x25dfc55a, 
	0x2d413ccd, 0x34f3462d, 0x3cefc603, 0x4531ab69, 
	0x4db4adf8, 0x56752054, 0x5f6fcfcd, 0x68a1eca1, 
	},
	{
	0x00000000, 0x1ae89f99, 0x43ce3e4b, 0x746d57b2, 
	0x155b8109, 0x1cc21cdc, 0x24ac1839, 0x2d0a479e, 
	0x35d13f33, 0x3ef80748, 0x48775c93, 0x524938cd, 
	0x5c68841d, 0x66d0df0a, 0x717e7bfe, 0x7c6e0305, 
	},
};
static const int pow43[48] = {
	0x1428a2fa, 0x15db1bd6, 0x1796302c, 0x19598d85, 
	0x1b24e8bb, 0x1cf7fcfa, 0x1ed28af2, 0x20b4582a, 
	0x229d2e6e, 0x248cdb55, 0x26832fda, 0x28800000, 
	0x2a832287, 0x2c8c70a8, 0x2e9bc5d8, 0x30b0ff99, 
	0x32cbfd4a, 0x34eca001, 0x3712ca62, 0x393e6088, 
	0x3b6f47e0, 0x3da56717, 0x3fe0a5fc, 0x4220ed72, 
	0x44662758, 0x46b03e7c, 0x48ff1e87, 0x4b52b3f3, 
	0x4daaebfd, 0x5007b497, 0x5268fc62, 0x54ceb29c, 
	0x5738c721, 0x59a72a59, 0x5c19cd35, 0x5e90a129, 
	0x610b9821, 0x638aa47f, 0x660db90f, 0x6894c90b, 
	0x6b1fc80c, 0x6daeaa0d, 0x70416360, 0x72d7e8b0, 
	0x75722ef9, 0x78102b85, 0x7ab1d3ec, 0x7d571e09, 
};
/* polynomial for x^(4/3), Q31 mantissa from 0.5 and from sqrt(0.5) */
static const int poly43[2][5] = {{0x29a0bda9, (int)0xb02e4828, 0x5957aa1b, 0x236c498d, (int)0xff581859}, {0x10852163, (int)0xd333f6a4, 0x46e9408b, 0x27c2cef0, (int)0xfef577b4}};
static const int pow2exp[8] = {14, 13, 11, 10, 9, 7, 6, 5};
static const int pow2frac[8] = {0x6597fa94, 0x50a28be6, 0x7fffffff, 0x6597fa94, 0x50a28be6, 0x7fffffff, 0x6597fa94, 0x50a28be6};

static int shifted(int y, int shift)                   /* y >> shift, or y << -shift limited to 2^31 - 1; y >= 0 */
{
    if (shift > 0) return y >> (shift > 31 ? 31 : shift);
    shift = -shift > 31 ? 31 : -shift;
    return y > (0x7fffffff >> shift) ? 0x7fffffff : (int)((unsigned)y << shift);
}
static int small_value(int x, int scale)               /* x 0 .. 15 */
{
    const int shift = (x < 4 ? 28 : 25) - ((scale >> 2) + FBITS_OUT_DQ_OFF);
    if (x < 4 && shift > 31) return 0;
    return shifted(pow43_14[scale & 3][x], shift);
}
static int large_value(int x, int scale)               /* x >= 16 */
{
    const int scalef = pow14[scale & 3], scalei = (scale >> 2) + FBITS_OUT_DQ_OFF;
    const int *c;
    int y, shift = 0;
    if (x < 64) return shifted(MULSHIFT32(pow43[x - 16], scalef), 21 - scalei);
    x = (int)((unsigned)x << 17);
    if (x < 0x08000000) x = (int)((unsigned)x << 4), shift += 4;
    if (x < 0x20000000) x = (int)((unsigned)x << 2), shift += 2;
    if (x < 0x40000000) x = (int)((unsigned)x << 1), shift += 1;
    c = poly43[x >= 0x5a82799a];
    y = MULSHIFT32(c[0], x) + c[1];
    y = MULSHIFT32(y, x) + c[2];
    y = MULSHIFT32(y, x) + c[3];
    y = MULSHIFT32(y, x) + c[4];
    y = (int)((unsigned)MULSHIFT32(y, pow2frac[shift]) << 3);
    y = MULSHIFT32(y, scalef);
    return shifted(y, 24 - scalei - pow2exp[shift]);
}
static int any_value(int x, int scale) { return x < 16 ? small_value(x, scale) : large_value(x, scale); }

/* Table for one band, negative values as aac_quads_signed() and aac_pairs_signed() expect them */
static const unsigned char top_of_book[12] = {0, 1, 1, 2, 2, 4, 4, 7, 7, 12, 12, 15};
static void band_table(int *value, int book, int scale)
{
    int k;
    value[0] = 0;
    for (k = 1; k <= top_of_book[book]; k++) value[k] = small_value(k, scale);
    if (book <= 2) value[7] = -value[1];
    else if (book == 5 || book == 6) for (k = 1; k <= 4; k++) value[32 - k] = -value[k];
}

/* ------------------------------------------------------------------ bit reader */

static uint32_t swapped(uint32_t v) { return v << 24 | (v & 0xff00u) << 8 | (v >> 8 & 0xff00u) | v >> 24; }
static uint32_t following(aac_bits_t *b)
{
    const uint32_t *const from = b->next++;            /* zeros after the packet */
    return swapped(*(from < b->end ? from : b->end));
}
static void begin(aac_bits_t *b, const BitStreamInfo *bsi)
{
    const unsigned char *at = bsi->bytePtr - ((bsi->cachedBits + 7) >> 3);
    b->pos = (int)((uintptr_t)at & 3) * 8 + (-bsi->cachedBits & 7);
    b->next = (const uint32_t *)((uintptr_t)at & ~(uintptr_t)3);
    b->end = (const uint32_t *)(((uintptr_t)(bsi->bytePtr + bsi->nBytes) + 3) & ~(uintptr_t)3);
    b->w0 = following(b);
    b->w1 = following(b);
}
static uint32_t peek(const aac_bits_t *b) { return b->pos ? b->w0 << b->pos | b->w1 >> (32 - b->pos) : b->w0; }
static void skip(aac_bits_t *b, int n)
{
    b->pos += n;
    if (b->pos >= 32) {
        b->pos -= 32;
        b->w0 = b->w1;
        b->w1 = following(b);
    }
}

#if !defined(__XTENSA__)
static int symbol(const aac_code_t **code, uint32_t bits)
{
    const aac_code_t *c = *code;
    while (bits > c++->last);
    *code = c;
    return huffTabSpec[(int)(bits >> (32 - (c->previous & 31))) + (c->previous >> 5)];
}
static int with_sign(int v, uint32_t *signs, int present)
{
    const int s = (int)*signs >> 31;
    if (present) *signs <<= 1;
    return (v ^ s) - s;
}
int aac_quads_signed(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value)
{
    int k, mask = 0;
    for (; n > 0; n -= 4) {
        const aac_code_t *c = code;
        const int v = symbol(&c, peek(b));
        for (k = 9; k >= 0; k -= 3) {
            const int x = v >> k & 7;
            mask |= FASTABS(value[x]);
            *to++ = value[x];
        }
        skip(b, c->previous & 31);
    }
    return mask;
}
int aac_quads(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value)
{
    int k, mask = 0;
    for (; n > 0; n -= 4) {
        const aac_code_t *c = code;
        const uint32_t bits = peek(b);
        const int v = symbol(&c, bits), length = c->previous & 31;
        uint32_t signs = bits << length;
        for (k = 9; k >= 0; k -= 3) {
            const int x = v >> k & 7;
            mask |= value[x];
            *to++ = with_sign(value[x], &signs, x);
        }
        skip(b, length + (v >> 12 & 7));
    }
    return mask;
}
int aac_pairs_signed(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value)
{
    int mask = 0;
    for (; n > 0; n -= 2) {
        const aac_code_t *c = code;
        const int v = symbol(&c, peek(b)), y = v >> 5 & 31, z = v & 31;
        mask |= FASTABS(value[y]) | FASTABS(value[z]);
        *to++ = value[y];
        *to++ = value[z];
        skip(b, c->previous & 31);
    }
    return mask;
}
int aac_pairs(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value)
{
    int mask = 0;
    for (; n > 0; n -= 2) {
        const aac_code_t *c = code;
        const uint32_t bits = peek(b);
        const int v = symbol(&c, bits), length = c->previous & 31, y = v >> 5 & 31, z = v & 31;
        uint32_t signs = bits << length;
        mask |= value[y] | value[z];
        *to++ = with_sign(value[y], &signs, y);
        *to++ = with_sign(value[z], &signs, 1);
        skip(b, length + (v >> 10 & 3));
    }
    return mask;
}
void aac_mid_side(int *left, int *right, int n, int *bits)
{
    int l = 0, r = 0;
    while (n--) {
        const int m = *left, s = *right, a = m + s, d = m - s;
        *left++ = a;
        l |= FASTABS(a);
        *right++ = d;
        r |= FASTABS(d);
    }
    bits[0] |= l;
    bits[1] |= r;
}
#endif

/* Codebook 11: values from 16 follow as escape sequences. Returns -1 after an impossible one. raw: numbers instead of signal values. */
static int pairs_escape(aac_bits_t *b, int *to, int n, const int *value, int scale, int raw)
{
    int mask = 0, k;
    for (; n > 0; n -= 2) {
        const aac_code_t *c = aac_codes + aac_codebook[11];
        const uint32_t bits = peek(b);
        uint32_t signs;
        int v, length, x[2];
        while (bits > c++->last);
        length = c->previous & 31;
        v = huffTabSpec[(int)(bits >> (32 - length)) + (c->previous >> 5)];
        signs = bits << length;
        x[0] = v >> 6 & 63;
        x[1] = v & 63;
        skip(b, length + (v >> 12 & 3));
        for (k = 0; k < 2; k++) {
            int y = x[k];
            if (y == 16) {
                int digits = 4;
                while (peek(b) >> 31) {
                    skip(b, 1);
                    if (++digits > 30) return -1;
                }
                skip(b, 1);
                x[k] = y = (1 << digits) + (int)(peek(b) >> (32 - digits));
                skip(b, digits);
                y = raw ? y : any_value(FASTABS(y), scale);
                mask |= y;
            } else mask |= y = value[y];
            if (x[k]) {
                const int s = (int)signs >> 31;
                y = (y ^ s) - s;
                signs <<= 1;
            }
            *to++ = y;
        }
    }
    return mask;
}

/* ------------------------------------------------------------------ spectrum of one channel */

typedef struct {
    aac_bits_t b;
    int mask, bad, raw;
} spectrum_t;

static void band(spectrum_t *s, int book, int *to, int n, int windows, int stride, int scale)
{
    static int (*const read[5])(aac_bits_t *, const aac_code_t *, int *, int, const int *) = {aac_quads_signed, aac_quads, aac_pairs_signed, aac_pairs, aac_pairs};
    int value[32], i;
    if (book == 0 || book > 11 || s->bad) {
        for (i = 0; i < windows; i++) memset(to + i * stride, 0, (size_t)n * sizeof(int));
        return;
    }
    if (s->raw) {
        for (i = 0; i < 16; i++) value[i] = i;
        for (i = 1; i <= 4; i++) value[32 - i] = -i;
        if (book <= 2) value[7] = -1;
    } else band_table(value, book, scale - SF_OFFSET);
    for (i = 0; i < windows; i++, to += stride) {
        const int m = book == 11 ? pairs_escape(&s->b, to, n, value, scale - SF_OFFSET, s->raw) : read[(book - 1) >> 1](&s->b, aac_codes + aac_codebook[book], to, n, value);
        if (book == 11 && m == -1) {
            s->bad = 1;
            return;
        }
        s->mask |= m;
    }
}
/* Back to the bit reader of the other parts; more bits read than there are: marked as in helix_internal_guards.h */
static void finish(const spectrum_t *s, BitStreamInfo *bsi, const aac_bits_t *start)
{
    const int used = (int)(s->b.next - start->next) * 32 + s->b.pos - start->pos;
    if (s->bad || used > dbt_helix_bits_left(bsi)) bsi->cachedBits = -(bsi->nBytes * 8 + 1);
    else {
        unsigned char *const end = bsi->bytePtr + bsi->nBytes, *const at = bsi->bytePtr - ((bsi->cachedBits + 7) >> 3);
        const int bit = (-bsi->cachedBits & 7) + used;
        SetBitstreamPointer(bsi, (int)(end - at) - (bit >> 3), at + (bit >> 3));
        if (bit & 7) (void)GetBits(bsi, bit & 7);
    }
}

static ICSInfo *info_of(PSInfoBase *psi, int ch) { return ch == 1 && psi->commonWin == 1 ? &psi->icsInfo[0] : &psi->icsInfo[ch]; }

void DecodeSpectrumLong(PSInfoBase *psi, BitStreamInfo *bsi, int ch)
{
    const ICSInfo *const info = info_of(psi, ch);
    const int *const edge = sfBandTabLong + sfBandTabLongOffset[psi->sampRateIdx];
    const PulseInfo *const pulse = &psi->pulseInfo[ch];
    int *const coef = psi->coef[ch], sfb, i;
    spectrum_t s = {.raw = pulse->pulseDataPresent};
    aac_bits_t start;
    begin(&s.b, bsi);
    start = s.b;
    for (sfb = 0; sfb < info->maxSFB; sfb++) band(&s, psi->sfbCodeBook[ch][sfb], coef + edge[sfb], edge[sfb + 1] - edge[sfb], 1, 0, psi->scaleFactors[ch][sfb]);
    memset(coef + edge[sfb], 0, (size_t)(NSAMPS_LONG - edge[sfb]) * sizeof(int));
    finish(&s, bsi, &start);
    psi->gbCurrent[ch] = CLZ(s.mask) - 1;
    if (pulse->pulseDataPresent) {
        int offset = edge[pulse->startSFB];
        for (i = 0; i < pulse->numPulse; i++) {
            offset += pulse->offset[i];
            coef[offset] += coef[offset] > 0 ? pulse->amp[i] : -pulse->amp[i];
        }
    }
}

void DecodeSpectrumShort(PSInfoBase *psi, BitStreamInfo *bsi, int ch)
{
    const ICSInfo *const info = info_of(psi, ch);
    const int *const edge = sfBandTabShort + sfBandTabShortOffset[psi->sampRateIdx];
    const unsigned char *book = psi->sfbCodeBook[ch];
    const short *scale = psi->scaleFactors[ch];
    int *coef = psi->coef[ch], group, sfb, i;
    spectrum_t s = {.raw = 0};
    aac_bits_t start;
    begin(&s.b, bsi);
    start = s.b;
    for (group = 0; group < info->numWinGroup; group++) {
        const int windows = info->winGroupLen[group];
        for (sfb = 0; sfb < info->maxSFB; sfb++) band(&s, *book++, coef + edge[sfb], edge[sfb + 1] - edge[sfb], windows, NSAMPS_SHORT, *scale++);
        for (i = 0; i < windows; i++, coef += NSAMPS_SHORT) memset(coef + edge[sfb], 0, (size_t)(NSAMPS_SHORT - edge[sfb]) * sizeof(int));
    }
    finish(&s, bsi, &start);
    psi->gbCurrent[ch] = CLZ(s.mask) - 1;
}

/* One codeword at the top of bitBuf (scale factors); returns its length. */
int DecodeHuffmanScalar(const signed short *huffTab, const HuffInfo *huffTabInfo, unsigned int bitBuf, signed int *val)
{
    const unsigned int *count = huffTabInfo->count;
    const signed short *map = huffTab + huffTabInfo->offset;
    unsigned start = 0, n = *count++, t = bitBuf >> 31;
    int shift = 31;
    while (t >= n) {
        map += n;
        start = (start + n) << 1;
        n = *count++;
        t = (bitBuf >> --shift) - start;
    }
    *val = map[t];
    return 32 - shift;
}

/* The values are done already, except with pulse data. */
int Dequantize(AACDecInfo *aacDecInfo, int ch)
{
    PSInfoBase *const psi = aacDecInfo ? (PSInfoBase *)aacDecInfo->psInfoBase : 0;
    const ICSInfo *info;
    const unsigned char *book;
    int i;
    if (!psi) return ERR_AAC_NULL_POINTER;
    info = info_of(psi, ch);
    book = psi->sfbCodeBook[ch];
    psi->intensityUsed[ch] = psi->pnsUsed[ch] = 0;
    for (i = info->numWinGroup * info->maxSFB; i--; book++) {
        if (*book == 13) psi->pnsUsed[ch] = 1;
        else if (*book >= 14) psi->intensityUsed[ch] = 1;
    }
    aacDecInfo->pnsUsed |= psi->pnsUsed[ch];
    if (psi->pulseInfo[ch].pulseDataPresent && info->winSequence != 2) {
        const int *const edge = sfBandTabLong + sfBandTabLongOffset[psi->sampRateIdx];
        int sfb, mask = 0;
        for (sfb = 0; sfb < info->maxSFB; sfb++) if (psi->sfbCodeBook[ch][sfb] <= 11) for (i = edge[sfb]; i < edge[sfb + 1]; i++) {
            const int x = psi->coef[ch][i], y = any_value(FASTABS(x), psi->scaleFactors[ch][sfb] - SF_OFFSET);
            mask |= y;
            psi->coef[ch][i] = x < 0 ? -y : y;
        }
        psi->gbCurrent[ch] = CLZ(mask) - 1;
    }
    return ERR_AAC_NONE;
}
int DeinterleaveShortBlocks(AACDecInfo *aacDecInfo, int ch)
{
    (void)aacDecInfo;
    (void)ch;
    return ERR_AAC_NONE;                                /* done while reading */
}

/* ------------------------------------------------------------------ stereo */

static void intensity(const int *left, int *right, int n, int scale, int positive, int *bits)
{
    const int sf = -scale;
    const int factor = positive ? pow14[sf & 3] : -pow14[sf & 3];
    int shift = (sf >> 2) + 2, mask = 0;               /* + 2: the factor is Q30 */
    if (shift > 0) {
        if (shift > 30) shift = 30;
        while (n--) {
            int y = MULSHIFT32(*left++, factor);
            CLIP_2N(y, 31 - shift);
            y = (int)((unsigned)y << shift);
            mask |= FASTABS(y);
            *right++ = y;
        }
    } else {
        shift = -shift > 31 ? 31 : -shift;
        while (n--) {
            const int y = MULSHIFT32(*left++, factor) >> shift;
            mask |= FASTABS(y);
            *right++ = y;
        }
    }
    *bits |= mask;
}
static void mid_side_limited(int *left, int *right, int n, int *bits)      /* values that may overflow */
{
    while (n--) {
        int l = *left, r = *right, sum;
        if ((FASTABS(l) | FASTABS(r)) >> 30) {
            l >>= 1;
            sum = l + (r >> 1);
            CLIP_2N(sum, 30);
            sum = (int)((unsigned)sum << 1);
            l = l - (r >> 1);
            CLIP_2N(l, 30);
            l = (int)((unsigned)l << 1);
        } else {
            sum = l + r;
            l -= r;
        }
        *left++ = sum;
        bits[0] |= FASTABS(sum);
        *right++ = l;
        bits[1] |= FASTABS(l);
    }
}
int StereoProcess(AACDecInfo *aacDecInfo)
{
    PSInfoBase *const psi = aacDecInfo ? (PSInfoBase *)aacDecInfo->psInfoBase : 0;
    const ICSInfo *info;
    const int *edge;
    int *left, *right, group, window, sfb, lines, present, bits[2] = {0, 0}, room, i;
    if (!psi) return -1;
    if (psi->commonWin != 1 || aacDecInfo->currBlockID != AAC_ID_CPE) return 0;
    present = psi->msMaskPresent;
    if (!present && !psi->intensityUsed[1]) return 0;
    info = &psi->icsInfo[0];
    lines = info->winSequence == 2 ? NSAMPS_SHORT : NSAMPS_LONG;
    edge = info->winSequence == 2 ? sfBandTabShort + sfBandTabShortOffset[psi->sampRateIdx] : sfBandTabLong + sfBandTabLongOffset[psi->sampRateIdx];
    left = psi->coef[0];
    right = psi->coef[1];
    room = psi->gbCurrent[0] >= 1 && psi->gbCurrent[1] >= 1;
    for (group = 0; group < info->numWinGroup; group++) {
        const int first = group * info->maxSFB;
        for (window = 0; window < info->winGroupLen[group]; window++, left += lines, right += lines) for (sfb = 0; sfb < info->maxSFB; sfb++) {
            const int book = psi->sfbCodeBook[1][first + sfb], marked = present == 1 && psi->msMaskBits[(first + sfb) >> 3] >> ((first + sfb) & 7) & 1;
            const int at = edge[sfb], n = edge[sfb + 1] - at;
            if (book == 14 || book == 15) intensity(left + at, right + at, n, psi->scaleFactors[1][first + sfb], (book ^ marked) & 1, &bits[1]);
            else if (book != 13 && (marked || present == 2)) {
                if (room) aac_mid_side(left + at, right + at, n, bits);
                else mid_side_limited(left + at, right + at, n, bits);
            }
        }
    }
    for (i = 0; i < 2; i++) {
        const int gb = CLZ(bits[i]) - 1;
        if (psi->gbCurrent[i] > gb) psi->gbCurrent[i] = gb;
    }
    return 0;
}
