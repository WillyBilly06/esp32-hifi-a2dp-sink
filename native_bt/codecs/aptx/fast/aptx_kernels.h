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
/* The inner loops. aptx_kernels.c has portable versions; on the Xtensa LX6 (ESP32) aptx_loops_lx6.S replaces them (same results). */
#ifndef APTX_KERNELS_H
#define APTX_KERNELS_H
#include <stdint.h>

#if defined(__XTENSA__)
#define APTX_LX6 1
#else
#define APTX_LX6 0
#endif

#include "aptx_tables.h"

typedef struct {
    int32_t factor, select;                  /* quantizer step and its logarithm */
    int32_t sign0, sign1, s0, s1;            /* two-pole predictor: signs of the last two changes, weights */
    int32_t last;                            /* decoded value << 8 */
    int32_t difference, predicted;           /* output of the adaptive predictor, predicted value */
    int32_t pos;                             /* newest difference in the history */
} aptx_band_t;                               /* field order is used by the assembly */
/* Decodes one value of a subband: q = quantized value. weight: one per tap. history: differences << 4, newest first from pos on, every
 * value twice, order + 1 places apart, so that one block of order + 1 values is always in sequence. */
void aptx_band(aptx_band_t *b, int32_t q, int32_t dither, const aptx_band_table_t *t, int32_t *weight, int32_t *history);

/* 16-tap synthesis filter for `count` signals with the same coefficients (aptx_inner / aptx_outer). Samples are split at bit 9: signal[i]
 * points to the low parts, the high parts are 32 places behind them. All signals of a call start at an even or all at an odd place.
 * out[i] = sum >> shift (21 or 22), rounded to even, limited to 24 bits. */
void aptx_filter(const uint32_t *coeff, const int16_t *const *signal, int32_t *out, int count, int shift);
#endif
