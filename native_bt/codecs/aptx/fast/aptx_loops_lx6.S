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
/* aptX inner loops for the Xtensa LX6 (ESP32), written by codecs/tools/gen_aptx_lx6.py. Same results as aptx_kernels.c.
 * Everything runs from flash through the instruction cache. */
#if defined(__XTENSA__)
    .text

/* void aptx_band(aptx_band_t *b, int32_t q, int32_t dither, const aptx_band_table_t *t, int32_t *weight, int32_t *history)
 * Inverse quantizer and two-pole predictor, then the adaptive predictor: a2 weights, a3 history, sum = a6 * 2^28 + a7 (the low part takes
 * 12 products before its carries must move up), a4 / a5 = 127 -+ step. Stack: 0 b, 4 slow part of the prediction, 8 weights. */
    .align  4
    .literal_position
    .global aptx_band
    .type   aptx_band, @function
aptx_band:
    entry   a1, 48
    movi    a14, 0x7fffff
    s32i    a2, a1, 0
    s32i    a6, a1, 8
    movi    a15, -1
    xor     a15, a14, a15
    srai    a6, a3, 31
    l32i    a10, a5, 0
    xor     a11, a3, a6
    addx2   a11, a11, a11
    addx4   a10, a11, a10
    l32i    a11, a10, 0
    l32i    a12, a10, 4
    movi    a13, 1
    xor     a11, a11, a6
    mulsh   a3, a4, a12
    mull    a12, a4, a12
    sub     a6, a11, a6
    add     a6, a6, a3
    extui   a11, a6, 0, 1
    slli    a3, a12, 1
    movnez  a11, a13, a3
    extui   a12, a12, 31, 1
    and     a11, a11, a12
    add     a6, a6, a11
    min     a6, a6, a14
    l32i    a11, a2, 0
    max     a6, a6, a15
    l32i    a12, a5, 4
    mulsh   a13, a11, a6
    mull    a6, a11, a6
    l32i    a10, a10, 8
    ssai    19
    src     a6, a13, a6
    movi    a11, 32620
    l32i    a13, a2, 4
    l32i    a3, a2, 28
    movi    a4, -1
    mull    a11, a13, a11
    add     a13, a6, a3
    add     a10, a11, a10
    extui   a11, a10, 15, 1
    add     a10, a10, a11
    srai    a11, a13, 31
    neg     a13, a13
    addmi   a3, a4, 0x4000
    extui   a13, a13, 31, 1
    add     a10, a10, a3
    or      a11, a11, a13
    l32i    a13, a2, 12
    srai    a10, a10, 15
    min     a10, a10, a12
    movi    a3, 0
    mull    a4, a11, a13
    max     a10, a10, a3
    l32i    a3, a2, 8
    movi    a8, aptx_factors
    extui   a9, a10, 3, 5
    mull    a3, a11, a3
    addx4   a8, a9, a8
    l32i    a9, a2, 20
    s32i    a10, a2, 4
    sub     a10, a12, a10
    l32i    a12, a8, 0
    mull    a8, a4, a9
    srai    a10, a10, 8
    neg     a8, a8
    ssr     a10
    srl     a10, a12
    l32i    a12, a2, 16
    s32i    a10, a2, 0
    extui   a10, a8, 1, 1
    add     a10, a8, a10
    srai    a10, a10, 1
    movi    a8, 1
    slli    a8, a8, 20
    min     a10, a10, a8
    neg     a8, a8
    max     a10, a10, a8
    s32i    a13, a2, 8
    srai    a10, a10, 4
    slli    a10, a10, 8
    movi    a13, 1
    or      a11, a11, a13
    s32i    a11, a2, 12
    slli    a11, a12, 8
    slli    a12, a12, 1
    sub     a11, a11, a12
    slli    a12, a3, 23
    add     a11, a11, a12
    add     a10, a11, a10
    extui   a11, a10, 8, 1
    add     a10, a10, a11
    addi    a10, a10, 127
    srai    a10, a10, 8
    movi    a11, 3
    slli    a11, a11, 20
    min     a10, a10, a11
    slli    a12, a9, 8
    neg     a11, a11
    sub     a12, a12, a9
    addx2   a13, a4, a4
    max     a10, a10, a11
    slli    a11, a13, 22
    add     a11, a12, a11
    extui   a12, a11, 8, 1
    add     a11, a11, a12
    addi    a11, a11, 127
    movi    a12, 15
    srai    a11, a11, 8
    s32i    a10, a2, 16
    slli    a12, a12, 18
    sub     a12, a12, a10
    l32i    a13, a2, 32
    min     a11, a11, a12
    neg     a12, a12
    max     a11, a11, a12
    add     a12, a6, a13
    min     a12, a12, a14
    max     a12, a12, a15
    l32i    a13, a2, 24
    slli    a12, a12, 8
    s32i    a11, a2, 20
    mulsh   a3, a10, a13
    mulsh   a4, a11, a12
    mull    a10, a10, a13
    add     a13, a3, a4
    mull    a11, a11, a12
    srli    a10, a10, 1
    s32i    a12, a2, 24
    srli    a11, a11, 1
    add     a10, a10, a11
    slli    a11, a13, 2
    srli    a10, a10, 29
    add     a10, a11, a10
    l32i    a11, a5, 8
    l32i    a12, a2, 36
    min     a10, a10, a14
    max     a10, a10, a15
    addi    a12, a12, -1
    s32i    a10, a1, 4
    mov     a10, a12
    movltz  a10, a11, a12
    addx4   a3, a10, a7
    s32i    a10, a2, 36
    slli    a8, a6, 4
    s32i    a8, a3, 0
    addx4   a10, a11, a3
    srai    a12, a6, 31
    neg     a6, a6
    s32i    a8, a10, 4
    extui   a6, a6, 31, 1
    or      a6, a12, a6
    slli    a6, a6, 23
    movi    a10, 127
    sub     a4, a10, a6
    add     a5, a10, a6
    mov     a9, a11
    l32i    a2, a1, 8
    movi    a6, 0
    movi    a7, 0
    movi    a11, 4
    blti    a9, 16, .Lband_last
    loop    a11, .Lband_a
    l32i    a9, a2, 0
    l32i    a10, a3, 4
    l32i    a11, a3, 8
    extui   a12, a9, 8, 1
    add     a12, a9, a12
    add     a13, a12, a4
    add     a12, a12, a5
    l32i    a14, a2, 4
    movltz  a13, a12, a10
    srai    a12, a13, 8
    extui   a13, a14, 8, 1
    add     a13, a14, a13
    add     a15, a13, a4
    sub     a9, a9, a12
    add     a12, a13, a5
    l32i    a13, a2, 8
    movltz  a15, a12, a11
    mull    a12, a9, a8
    mulsh   a8, a9, a8
    srai    a15, a15, 8
    sub     a14, a14, a15
    extui   a15, a13, 8, 1
    add     a15, a13, a15
    s32i    a9, a2, 0
    add     a9, a15, a4
    add     a15, a15, a5
    srli    a12, a12, 4
    add     a6, a6, a8
    l32i    a8, a3, 12
    add     a7, a7, a12
    mull    a12, a14, a10
    movltz  a9, a15, a8
    mulsh   a10, a14, a10
    srai    a9, a9, 8
    sub     a9, a13, a9
    s32i    a14, a2, 4
    srli    a12, a12, 4
    add     a6, a6, a10
    add     a7, a7, a12
    mull    a10, a9, a11
    mulsh   a11, a9, a11
    s32i    a9, a2, 8
    srli    a9, a10, 4
    add     a6, a6, a11
    add     a7, a7, a9
    addi    a2, a2, 12
    addi    a3, a3, 12
.Lband_a:
    srli    a9, a7, 28
    slli    a7, a7, 4
    add     a6, a6, a9
    srli    a7, a7, 4
    movi    a9, 12
    movi    a11, 4
.Lband_last:                        /* 6 or 12 taps */
    movi    a10, 2
    addi    a9, a9, -12
    movnez  a11, a10, a9
    loop    a11, .Lband_b
    l32i    a9, a2, 0
    l32i    a10, a3, 4
    l32i    a11, a3, 8
    extui   a12, a9, 8, 1
    add     a12, a9, a12
    add     a13, a12, a4
    add     a12, a12, a5
    l32i    a14, a2, 4
    movltz  a13, a12, a10
    srai    a12, a13, 8
    extui   a13, a14, 8, 1
    add     a13, a14, a13
    add     a15, a13, a4
    sub     a9, a9, a12
    add     a12, a13, a5
    l32i    a13, a2, 8
    movltz  a15, a12, a11
    mull    a12, a9, a8
    mulsh   a8, a9, a8
    srai    a15, a15, 8
    sub     a14, a14, a15
    extui   a15, a13, 8, 1
    add     a15, a13, a15
    s32i    a9, a2, 0
    add     a9, a15, a4
    add     a15, a15, a5
    srli    a12, a12, 4
    add     a6, a6, a8
    l32i    a8, a3, 12
    add     a7, a7, a12
    mull    a12, a14, a10
    movltz  a9, a15, a8
    mulsh   a10, a14, a10
    srai    a9, a9, 8
    sub     a9, a13, a9
    s32i    a14, a2, 4
    srli    a12, a12, 4
    add     a6, a6, a10
    add     a7, a7, a12
    mull    a10, a9, a11
    mulsh   a11, a9, a11
    s32i    a9, a2, 8
    srli    a9, a10, 4
    add     a6, a6, a11
    add     a7, a7, a9
    addi    a2, a2, 12
    addi    a3, a3, 12
.Lband_b:
    slli    a6, a6, 6
    srli    a7, a7, 22
    movi    a14, 0x7fffff
    add     a6, a6, a7
    l32i    a8, a1, 4
    min     a6, a6, a14
    movi    a15, -1
    xor     a15, a14, a15
    max     a6, a6, a15
    l32i    a2, a1, 0
    add     a8, a8, a6
    min     a8, a8, a14
    max     a8, a8, a15
    s32i    a6, a2, 28
    s32i    a8, a2, 32
    retw
    .size   aptx_band, .-aptx_band

/* void aptx_filter(const uint32_t *coeff, const int16_t *const *signal, int32_t *out, int count, int shift)
 * Signal and coefficients are split at bit 9, so a tap needs up to four 16 x 16 bit products of three different weights. The multiplier
 * has one sum register:
 *   1. low  * low part of all 16                               weight 1
 *   2. low * high part of 3..10, high * low part of all 16     weight 2^9
 *   3. high * high part of 3..10                               weight 2^18
 * Two samples per word; all signals of a call start at an even or all at an odd sample. a4..a11 low parts, a12..a15 high parts, a2 / a3
 * low / high samples, SAR = shift - 18. Stack: 0 signal list, 4 out, 8 rounding constant, 12 / 16 limits, 20 return address, 24 a4 */
    .align  4
    .literal_position
    .global aptx_filter
    .type   aptx_filter, @function
aptx_filter:
    entry   a1, 64
    addi    a6, a6, -18
    ssr     a6
    movi    a8, 3                   /* half - 1 = 3 (shift 21) or 7 (shift 22) */
    movi    a9, 7
    addi    a6, a6, -3
    movnez  a8, a9, a6
    s32i    a0, a1, 20
    s32i    a3, a1, 0
    s32i    a4, a1, 4
    s32i    a8, a1, 8
    movi    a8, 0x7fffff
    movi    a9, -1
    s32i    a8, a1, 12
    xor     a8, a8, a9
    s32i    a8, a1, 16
    l32i    a3, a3, 0
    extui   a3, a3, 1, 1
    s32i    a3, a1, 28
    mov     a3, a5
    l32i    a4, a2, 0
    l32i    a5, a2, 4
    l32i    a6, a2, 8
    l32i    a7, a2, 12
    l32i    a8, a2, 16
    l32i    a9, a2, 20
    l32i    a10, a2, 24
    l32i    a11, a2, 28
    l32i    a12, a2, 32
    l32i    a13, a2, 36
    l32i    a14, a2, 40
    l32i    a15, a2, 44
    s32i    a4, a1, 24
    l32i    a2, a1, 28
    bnez    a2, .Lodd
    loop    a3, .Lfilter_end0
    l32i    a3, a1, 0
    l32i    a2, a3, 0
    addi    a3, a3, 4
    s32i    a3, a1, 0
    addi    a2, a2, -4
    addi    a3, a2, 64
    ldinc                  m0, a2
    ldinc                  m2, a2
    ldinc                  m1, a2
    mul.da.hh              m0, a4
    mula.da.ll.ldinc       m3, a2, m0, a4
    mula.da.hh.ldinc       m0, a2, m1, a6
    mula.da.ll             m1, a6
    mula.ad.ll             a5, m2
    mula.da.hh             m0, a8
    mula.ad.hh             a5, m2
    mula.da.ll.ldinc       m2, a2, m0, a8
    mula.ad.hh             a7, m3
    mula.ad.ll             a7, m3
    mula.ad.ll             a9, m2
    mula.ad.hh             a9, m2
    ldinc                  m1, a2
    ldinc                  m3, a2
    addi                   a2, a2, -4
    mula.da.ll.lddec       m0, a2, m1, a10
    mula.da.hh.lddec       m2, a2, m1, a10
    mula.ad.hh             a11, m3
    mula.ad.ll             a11, m3
    rsr.acclo              a0
    mul.ad.hl              a14, m2
    mula.da.lh.lddec       m1, a2, m0, a15
    mula.ad.lh             a15, m2
    lddec                  m3, a2
    mula.da.hl.lddec       m0, a2, m1, a14
    mula.da.lh.ldinc       m2, a3, m1, a13
    mula.ad.lh             a13, m3
    mula.da.hl.ldinc       m1, a3, m0, a12
    mula.ad.hl             a12, m3
    mula.ad.hh             a4, m2
    mula.da.hh.ldinc       m3, a3, m1, a5
    mula.da.ll.ldinc       m0, a3, m1, a5
    mula.ad.ll             a4, m2
    mula.ad.hh             a6, m3
    mula.da.ll.ldinc       m2, a3, m0, a7
    mula.da.hh.ldinc       m1, a3, m0, a7
    mula.ad.ll             a6, m3
    mula.ad.ll             a8, m2
    mula.ad.hh             a8, m2
    mula.da.hh.ldinc       m3, a3, m1, a9
    mula.da.ll.ldinc       m0, a3, m1, a9
    addi                   a3, a3, -4
    mula.ad.ll             a10, m3
    mula.da.ll.lddec       m2, a3, m0, a11
    mula.da.hh.lddec       m1, a3, m0, a11
    mula.ad.hh             a10, m3
    rsr.acclo              a2
    mul.ad.hl              a15, m2
    mula.da.hl.lddec       m3, a3, m1, a15
    mula.da.lh.lddec       m0, a3, m1, a14
    lddec                  m2, a3
    mula.ad.hl             a13, m3
    mula.ad.lh             a14, m3
    mula.da.lh             m0, a12
    mula.ad.lh             a12, m2
    mula.da.hl             m0, a13
    rsr.acclo              a3
    extui   a4, a0, 0, 9
    srai    a0, a0, 9
    add     a2, a2, a0              /* bits 9 and up */
    movi    a0, 1
    or      a4, a4, a2
    extui   a4, a4, 0, 9            /* bits below 18: only zero or not matters */
    srai    a2, a2, 9
    add     a2, a2, a3              /* bits 18 and up */
    sra     a3, a2
    extui   a3, a3, 0, 1
    movnez  a3, a0, a4              /* exactly one half: to even */
    l32i    a0, a1, 8
    add     a2, a2, a3
    l32i    a4, a1, 12
    l32i    a3, a1, 16
    add     a2, a2, a0
    sra     a2, a2
    l32i    a0, a1, 4
    min     a2, a2, a4
    max     a2, a2, a3
    l32i    a4, a1, 24
    s32i    a2, a0, 0
    addi    a0, a0, 4
    s32i    a0, a1, 4
.Lfilter_end0:
    l32i    a0, a1, 20
    retw
.Lodd:
    loop    a3, .Lfilter_end1
    l32i    a3, a1, 0
    l32i    a2, a3, 0
    addi    a3, a3, 4
    s32i    a3, a1, 0
    addi    a2, a2, -6
    addi    a3, a2, 64
    ldinc                  m0, a2
    ldinc                  m2, a2
    ldinc                  m1, a2
    mul.da.hl              m0, a4
    mula.ad.hl             a4, m2
    mula.da.hl.ldinc       m3, a2, m1, a6
    mula.da.lh.ldinc       m0, a2, m1, a5
    mula.ad.lh             a5, m2
    mula.ad.hl             a6, m3
    mula.da.lh.ldinc       m2, a2, m0, a7
    mula.ad.lh             a7, m3
    mula.da.hl.ldinc       m1, a2, m0, a8
    mula.ad.hl             a8, m2
    mula.ad.lh             a9, m2
    mula.da.lh.ldinc       m3, a2, m1, a9
    mula.da.hl.ldinc       m0, a2, m1, a10
    addi                   a2, a2, -8
    mula.ad.lh             a11, m3
    mula.da.lh.lddec       m2, a2, m0, a11
    mula.ad.hl             a10, m3
    rsr.acclo              a0
    mul.ad.hh              a15, m2
    mula.ad.ll             a15, m2
    lddec                  m1, a2
    lddec                  m3, a2
    lddec                  m0, a2
    mula.da.hh.ldinc       m2, a3, m1, a14
    mula.da.ll.ldinc       m1, a3, m1, a14
    mula.ad.ll             a13, m3
    mula.ad.hh             a13, m3
    mula.da.ll.ldinc       m3, a3, m0, a12
    mula.da.hh.ldinc       m0, a3, m0, a12
    mula.ad.lh             a4, m2
    mula.da.lh.ldinc       m2, a3, m1, a4
    mula.da.hl.ldinc       m1, a3, m1, a5
    mula.ad.hl             a5, m3
    mula.ad.lh             a6, m3
    mula.da.lh.ldinc       m3, a3, m1, a8
    mula.da.hl             m1, a9
    mula.ad.hl             a7, m2
    mula.ad.lh             a10, m3
    mula.ad.lh             a8, m2
    mula.ad.hl             a9, m3
    mula.da.hl             m0, a7
    mula.da.lh.ldinc       m0, a3, m0, a6
    ldinc                  m2, a3
    addi                   a3, a3, -8
    mula.da.lh.lddec       m1, a3, m0, a10
    mula.da.hl.lddec       m3, a3, m0, a11
    mula.ad.hl             a11, m2
    rsr.acclo              a2
    mul.ad.ll              a14, m3
    mula.da.ll.lddec       m0, a3, m1, a15
    mula.da.hh.lddec       m2, a3, m1, a15
    mula.ad.hh             a14, m3
    mula.da.ll             m0, a13
    mula.ad.ll             a12, m2
    mula.da.hh             m0, a13
    mula.ad.hh             a12, m2
    rsr.acclo              a3
    extui   a4, a0, 0, 9
    srai    a0, a0, 9
    add     a2, a2, a0              /* bits 9 and up */
    movi    a0, 1
    or      a4, a4, a2
    extui   a4, a4, 0, 9            /* bits below 18: only zero or not matters */
    srai    a2, a2, 9
    add     a2, a2, a3              /* bits 18 and up */
    sra     a3, a2
    extui   a3, a3, 0, 1
    movnez  a3, a0, a4              /* exactly one half: to even */
    l32i    a0, a1, 8
    add     a2, a2, a3
    l32i    a4, a1, 12
    l32i    a3, a1, 16
    add     a2, a2, a0
    sra     a2, a2
    l32i    a0, a1, 4
    min     a2, a2, a4
    max     a2, a2, a3
    l32i    a4, a1, 24
    s32i    a2, a0, 0
    addi    a0, a0, 4
    s32i    a0, a1, 4
.Lfilter_end1:
    l32i    a0, a1, 20
    retw
    .size   aptx_filter, .-aptx_filter
#endif
