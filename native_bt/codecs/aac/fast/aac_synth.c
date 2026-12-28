/* ***** BEGIN LICENSE BLOCK *****  
 * Source last modified: $Id: imdct.c,v 1.1 2005/02/26 01:47:35 jrecker Exp $ 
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

/* AAC-LC decoder: inverse MDCT, window and 16-bit output (from dct4.c, fft.c and imdct.c of the Helix decoder). Same results. Both channels
 * go through a stage before the next one starts: the tables, 14 KB per frame, are read from flash once, not once per channel. */
#include "aac_fast.h"
#include "coder.h"
#include "assembly.h"
#include <string.h>

#define ROUND (1 << (FBITS_OUT_IMDCT - 1))
_Static_assert(FBITS_OUT_IMDCT == 3 && GBITS_IN_DCT4 == 4, "aac_loops_lx6.S expects these scales");

#if !defined(__XTENSA__)
void aac_turn_in(int *x, int n, const int *rot, int shift)
{
    int *z = x + n - 1;
    for (n >>= 2; n--; rot += 4) {
        const int a = x[0] >> shift, b = z[0] >> shift, c = z[-1] >> shift, d = x[1] >> shift;
        int t = MULSHIFT32(rot[1], a + b);
        *x++ = MULSHIFT32(rot[0] - 2 * rot[1], a) + t;
        *x++ = MULSHIFT32(rot[0], b) - t;
        t = MULSHIFT32(rot[3], c + d);
        *z-- = MULSHIFT32(rot[2], d) - t;
        *z-- = MULSHIFT32(rot[2] - 2 * rot[3], c) + t;
    }
}
static void swap(int *a, int *b)
{
    int k;
    for (k = 0; k < 2; k++) { const int t = a[k]; a[k] = b[k]; b[k] = t; }
}
void aac_reverse(int *x, int half, const unsigned char *order)
{
    int *const y = x + half, a, b;
    while ((a = *order++) != 0) {
        b = *order++;
        swap(x + 4 * a, x + 4 * b);
        swap(x + 4 * a + 2, y + 4 * b);
        swap(y + 4 * a, x + 4 * b + 2);
        swap(y + 4 * a + 2, y + 4 * b + 2);
    }
    do swap(x + 4 * a + 2, y + 4 * a); while ((a = *order++) != 0);
}
void aac_first4(int *x, int count)
{
    for (; count--; x += 8) {
        const int ar = x[0] + x[2], br = x[0] - x[2], ai = x[1] + x[3], bi = x[1] - x[3], cr = x[4] + x[6], dr = x[4] - x[6], ci = x[5] + x[7], di = x[5] - x[7];
        x[0] = ar + cr; x[4] = ar - cr; x[1] = ai + ci; x[5] = ai - ci;
        x[2] = br + di; x[6] = br - di; x[3] = bi - dr; x[7] = bi + dr;
    }
}
void aac_first8(int *x, int count)
{
    enum { HALF = 0x5a82799a };                         /* sqrt(1/2) */
    for (; count--; x += 16) {
        int ar = x[0] + x[2], br = x[0] - x[2], ai = x[1] + x[3], bi = x[1] - x[3], cr = x[4] + x[6], dr = x[4] - x[6], ci = x[5] + x[7], di = x[5] - x[7];
        const int sr = (ar + cr) >> 1, ur = (ar - cr) >> 1, si = (ai + ci) >> 1, ui = (ai - ci) >> 1, tr = (br - di) >> 1, vr = (br + di) >> 1, ti = (bi + dr) >> 1, vi = (bi - dr) >> 1;
        int wr, wi, yr, yi, xr, xi, zr, zi;
        ar = x[8] + x[10]; br = x[8] - x[10]; ai = x[9] + x[11]; bi = x[9] - x[11]; cr = x[12] + x[14]; dr = x[12] - x[14]; ci = x[13] + x[15]; di = x[13] - x[15];
        wr = (ar + cr) >> 1; yr = (ar - cr) >> 1; wi = (ai + ci) >> 1; yi = (ai - ci) >> 1;
        ar = br - di; cr = br + di; ai = bi + dr; ci = bi - dr;
        xr = MULSHIFT32(HALF, ar - ai); xi = MULSHIFT32(HALF, ar + ai); zr = MULSHIFT32(HALF, cr - ci); zi = MULSHIFT32(HALF, cr + ci);
        x[0] = sr + wr; x[8] = sr - wr; x[1] = si + wi; x[9] = si - wi;
        x[4] = ur + yi; x[12] = ur - yi; x[5] = ui - yr; x[13] = ui + yr;
        x[6] = tr - xr; x[14] = tr + xr; x[7] = ti - xi; x[15] = ti + xi;
        x[2] = vr + zi; x[10] = vr - zi; x[3] = vi - zr; x[11] = vi + zr;
    }
}
static void turn(int *y, const int *x, const int *w)
{
    const int t = MULSHIFT32(w[1], x[0] + x[1]);
    y[0] = MULSHIFT32(w[0] + 2 * w[1], x[0]) - t;
    y[1] = MULSHIFT32(w[0], x[1]) + t;
}
void aac_core4(int *x, int groups, int size, const int *rot)
{
    const int s = 2 * size;
    for (; groups--; x += 3 * s) {
        const int *w = rot;
        int j;
        for (j = size; j--; x += 2, w += 6) {
            const int ar = x[0] >> 2, ai = x[1] >> 2;
            int b[2], c[2], d[2];
            turn(b, x + s, w);
            turn(c, x + 2 * s, w + 2);
            turn(d, x + 3 * s, w + 4);
            {
                const int er = ar - b[0], ei = ai - b[1], fr = ar + b[0], fi = ai + b[1], gr = c[0] + d[0], gi = d[1] - c[1], hr = c[0] - d[0], hi = d[1] + c[1];
                x[3 * s] = er + gi; x[3 * s + 1] = ei + hr;
                x[2 * s] = fr - gr; x[2 * s + 1] = fi - hi;
                x[s] = er - gi; x[s + 1] = ei - hr;
                x[0] = fr + gr; x[1] = fi + hi;
            }
        }
    }
}
static int limited(int y, int n) { CLIP_2N_SHIFT(y, n); return y; }
void aac_turn_out(int *x, int n, const int *rot, int skip)
{
    int *z = x + n - 1;
    for (n >>= 2; n--; rot += skip) {
        const int a = x[0], b = x[1], c = z[-1], d = -z[0], *const w = rot + skip;
        int t = MULSHIFT32(rot[1], a + b);
        *z-- = t - MULSHIFT32(rot[0], b);
        *x++ = t + MULSHIFT32(rot[0] - 2 * rot[1], a);
        t = MULSHIFT32(w[1], c + d);
        *z-- = t - MULSHIFT32(w[0], d);
        *x++ = t + MULSHIFT32(w[0] - 2 * w[1], c);
    }
}
void aac_turn_out_shift(int *x, int n, const int *rot, int skip, int shift)
{
    int *z = x + n - 1;
    for (n >>= 2; n--; rot += skip) {
        const int a = x[0], b = x[1], c = z[-1], d = -z[0], *const w = rot + skip;
        int t = MULSHIFT32(rot[1], a + b);
        *z-- = limited(t - MULSHIFT32(rot[0], b), shift);
        *x++ = limited(t + MULSHIFT32(rot[0] - 2 * rot[1], a), shift);
        t = MULSHIFT32(w[1], c + d);
        *z-- = limited(t - MULSHIFT32(w[0], d), shift);
        *x++ = limited(t + MULSHIFT32(w[0] - 2 * w[1], c), shift);
    }
}
void aac_window(const aac_window_t *w)
{
    const int *up = w->up, *down = w->down, *previous = w->previous, *current = w->current;
    int *over_up = w->over_up, *over_down = w->over_down, n = w->count;
    short *pcm_up = w->pcm_up, *pcm_down = w->pcm_down;
    for (; n--; pcm_up += w->channels, pcm_down -= w->channels, previous += 2, current += 2) {
        const int a = *up++, b = *down--;
        *pcm_up = CLIPTOSHORT((*over_up - MULSHIFT32(previous[0], a) + ROUND) >> FBITS_OUT_IMDCT);
        *pcm_down = CLIPTOSHORT((*over_down + MULSHIFT32(previous[1], a) + ROUND) >> FBITS_OUT_IMDCT);
        *over_down-- = MULSHIFT32(current[0], b);
        *over_up++ = MULSHIFT32(current[1], b);
    }
}
#endif

/* ------------------------------------------------------------------ transform */

static const int *rot_in(int is_long) { return cos4sin4tab + cos4sin4tabOffset[is_long]; }
static void transform_short(int *x, int gb)
{
    const int shift = gb < GBITS_IN_DCT4 ? GBITS_IN_DCT4 - gb : 0;
    aac_turn_in(x, 128, rot_in(0), shift);
    aac_reverse(x, 64, bitrevtab + bitrevtabOffset[0]);
    aac_first4(x, 16);
    aac_core4(x, 4, 4, twidTabEven);
    aac_core4(x, 1, 16, twidTabEven + 4 * 6);
    if (shift) aac_turn_out_shift(x, 128, cos1sin1tab, 16, shift);
    else aac_turn_out(x, 128, cos1sin1tab, 16);
}
static void transform_long(int *const x[], const int *gb, int n)
{
    int c, shift[2];
    for (c = 0; c < n; c++) shift[c] = gb[c] < GBITS_IN_DCT4 ? GBITS_IN_DCT4 - gb[c] : 0;
    for (c = 0; c < n; c++) aac_turn_in(x[c], 1024, rot_in(1), shift[c]);
    for (c = 0; c < n; c++) {
        aac_reverse(x[c], 512, bitrevtab + bitrevtabOffset[1]);
        aac_first8(x[c], 64);
        aac_core4(x[c], 16, 8, twidTabOdd);
        aac_core4(x[c], 4, 32, twidTabOdd + 8 * 6);
        aac_core4(x[c], 1, 128, twidTabOdd + (8 + 32) * 6);
    }
    for (c = 0; c < n; c++) {
        if (shift[c]) aac_turn_out_shift(x[c], 1024, cos1sin1tab, 2, shift[c]);
        else aac_turn_out(x[c], 1024, cos1sin1tab, 2);
    }
}

/* ------------------------------------------------------------------ window and overlap */

static const int *window_of(int shape, int is_long) { return shape == 1 ? kbdWindow + kbdWindowOffset[is_long] : sinWindow + sinWindowOffset[is_long]; }
static short sample(int v) { return CLIPTOSHORT((v + ROUND) >> FBITS_OUT_IMDCT); }

/* count values from both ends of over / pcm, `span` values long, with the middle of the transform output at x */
static aac_window_t part(const int *x, int *over, short *pcm, int channels, int span, const int *previous, const int *current, int count)
{
    const aac_window_t w = {x, x - 1, over, over + span - 1, pcm, pcm + (span - 1) * channels, previous, current, channels, count};
    return w;
}
static void window_long(const int *x, int *over, short *pcm, int channels, int now, int before)
{
    const aac_window_t w = part(x + 512, over, pcm, channels, 1024, window_of(before, 1), window_of(now, 1), 512);
    aac_window(&w);
}
static void window_start(const int *x, int *over, short *pcm, int channels, int now, int before)
{
    const int *w = window_of(before, 1), *up = x + 512, *down = up - 1;
    int *low = over, *high = over + 1023, i;
    short *a = pcm, *b = pcm + 1023 * channels;
    aac_window_t rest;
    for (i = 448; i--; w += 2, a += channels, b -= channels) {
        const int in = *up++;
        *a = sample(*low - MULSHIFT32(w[0], in));
        *b = sample(*high + MULSHIFT32(w[1], in));
        *high-- = 0;                                    /* window 0 */
        *low++ = *down-- >> 1;                          /* window 1 */
    }
    rest = (aac_window_t){up, down, low, high, a, b, w, window_of(now, 0), channels, 64};
    aac_window(&rest);
}
static void window_stop(const int *x, int *over, short *pcm, int channels, int now, int before)
{
    const int *w = window_of(now, 1), *up = x + 512, *down = up - 1;
    int *low = over, *high = over + 1023, i;
    short *a = pcm, *b = pcm + 1023 * channels;
    aac_window_t rest;
    for (i = 448; i--; w += 2, a += channels, b -= channels) {
        const int in = *down--;
        *a = sample(*low);
        *b = sample(*high + (*up++ >> 1));
        *high-- = MULSHIFT32(w[0], in);
        *low++ = MULSHIFT32(w[1], in);
    }
    rest = (aac_window_t){up, down, low, high, a, b, window_of(before, 0), w, channels, 64};
    aac_window(&rest);
}
static void window_short(const int *x, int *over, short *pcm, int channels, int now, int before)
{
    const int *const w = window_of(now, 0);
    aac_window_t first;
    int i, k;
    for (i = 0; i < 448; i++, pcm += channels) *pcm = sample(over[i]);
    first = part(x + 64, over + 448, pcm, channels, 128, window_of(before, 0), w, 64);
    aac_window(&first);
    pcm += 128 * channels;
    over += 576;
    for (k = 1; k < 8; k++, over += 128) {              /* block k over the end of block k - 1, which lies 128 values back */
        const int *up, *down;
        x += 128;
        up = x + 64;
        down = up - 1;
        for (i = 0; i < 64; i++) {
            const int a = *up++, b = *down--, f0 = MULSHIFT32(w[2 * i], a), f1 = MULSHIFT32(w[2 * i + 1], a);
            int *const low = over + i, *const high = over + 127 - i;
            if (k < 4) {
                pcm[i * channels] = sample(low[-128] + low[0] - f0);
                pcm[(127 - i) * channels] = sample(high[-128] + high[0] + f1);
                *high = MULSHIFT32(w[2 * i], b);
                *low = MULSHIFT32(w[2 * i + 1], b);
            } else if (k == 4) {                        /* first half is output, second half overlap[0 .. 63] */
                pcm[i * channels] = sample(low[-128] + low[0] - f0);
                high[-1024] = high[-128] + f1;
                high[-896] = MULSHIFT32(w[2 * i], b);
                low[-896] = MULSHIFT32(w[2 * i + 1], b);
            } else {
                low[-1024] -= f0;
                high[-1024] += f1;
                high[-896] = MULSHIFT32(w[2 * i], b);
                low[-896] = MULSHIFT32(w[2 * i + 1], b);
            }
        }
        if (k < 4) pcm += 128 * channels;
    }
    memset(over - 1472 + 576, 0, 448 * sizeof(int));
}

int aac_synthesis(AACDecInfo *info, int channels, int first, short *pcm)
{
    static void (*const window[4])(const int *, int *, short *, int, int, int) = {window_long, window_start, window_short, window_stop};
    PSInfoBase *const psi = info ? (PSInfoBase *)info->psInfoBase : 0;
    const ICSInfo *ics[2];
    int *x[2], gb[2], n = 0, c, i;
    if (!psi) return -1;
    for (c = 0; c < channels; c++) {
        ics[c] = c == 1 && psi->commonWin == 1 ? &psi->icsInfo[0] : &psi->icsInfo[c];
        if (ics[c]->winSequence == 2) for (i = 0; i < 8; i++) transform_short(psi->coef[c] + 128 * i, psi->gbCurrent[c]);
        else {
            x[n] = psi->coef[c];
            gb[n++] = psi->gbCurrent[c];
        }
    }
    transform_long(x, gb, n);
    for (c = 0; c < channels; c++) {
        const int out = first + c, shape = ics[c]->winShape;
        window[ics[c]->winSequence](psi->coef[c], psi->overlap[out], pcm + out, info->nChans, shape, psi->prevWinShape[out]);
        psi->prevWinShape[out] = shape;
        info->rawSampleBuf[c] = 0;
    }
    info->rawSampleBytes = info->rawSampleFBits = 0;
    return 0;
}
