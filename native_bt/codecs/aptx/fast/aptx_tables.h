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
#ifndef APTX_TABLES_H
#define APTX_TABLES_H
#include <stdint.h>

typedef struct { int32_t value, dither, select; } aptx_level_t;                /* by |quantized value| */
typedef struct { const aptx_level_t *level; int32_t select_max, order; } aptx_band_table_t;     /* order: taps of the adaptive predictor */
extern const aptx_band_table_t aptx_bands[2][4];                               /* [HD][subband] */
extern const int32_t aptx_factors[32];
extern const uint32_t aptx_inner[12], aptx_outer[12];
#endif
