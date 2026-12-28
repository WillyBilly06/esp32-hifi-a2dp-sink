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
#ifndef APTX_DEC_H
#define APTX_DEC_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct aptx_dec aptx_dec_t;
size_t aptx_dec_bytes(void);
void aptx_dec_init(aptx_dec_t *d, bool hd);
void aptx_dec_reset(aptx_dec_t *d);
/* Decodes codewords (4 bytes, HD: 6 bytes) to four stereo samples each, 24 bits in the upper part of 32. Stops when the output is full or
 * at a wrong parity. Returns the number of input bytes used, *written: output bytes. The first codewords give no samples. */
size_t aptx_dec_decode(aptx_dec_t *d, const uint8_t *in, size_t bytes, int32_t *out, size_t out_bytes, size_t *written);
/* Same for a stream that may start inside a codeword: skips bytes until the parity is right for 23 codewords. */
size_t aptx_dec_sync(aptx_dec_t *d, const uint8_t *in, size_t bytes, int32_t *out, size_t out_bytes, size_t *written, bool *synced, size_t *dropped);
/* Bytes that are waiting for the rest of their codeword; a loss of synchronisation is being repaired. */
unsigned aptx_dec_pending(const aptx_dec_t *d);
bool aptx_dec_lost(const aptx_dec_t *d);
#endif
