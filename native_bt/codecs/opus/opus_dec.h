/* Opus decoder for one A2DP stream, 48 kHz. Derived from libopus 1.5.2 (BSD license, see opus_dec.c). */
#ifndef DBT_OPUS_DEC_H
#define DBT_OPUS_DEC_H
#include "opus.h"
#include <stdbool.h>

typedef struct dbt_opus_decoder dbt_opus_decoder;
/* The caller owns the memory: dbt_opus_dec_size() bytes, aligned like a pointer (the samples per packet select the tables that are kept in
 * it), and, before the first packet for which dbt_opus_dec_needs_speech() is true (low bit rates), dbt_opus_dec_speech_size() bytes for the
 * speech layer. */
int dbt_opus_dec_size(int channels, int samples);
int dbt_opus_dec_init(dbt_opus_decoder *st, int channels, int samples);
int dbt_opus_dec_speech_size(void);
bool dbt_opus_dec_needs_speech(const dbt_opus_decoder *st, const unsigned char *packet);
void dbt_opus_dec_speech(dbt_opus_decoder *st, void *memory);
void dbt_opus_dec_reset(dbt_opus_decoder *st);
/* One packet; returns the samples per channel or an OPUS_ error. */
int dbt_opus_dec_decode(dbt_opus_decoder *st, const unsigned char *data, opus_int32 len, opus_int16 *pcm, int frame_size);
#endif
