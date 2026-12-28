/* Opus decoder, CELT layer: interface between celt_dec.c and celt_bands_dec.c. Derived from libopus 1.5.2 (BSD license, see celt_dec.c). */
#ifndef CELT_DEC_H
#define CELT_DEC_H
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "celt.h"
#include "bands.h"
#include "celt_tables.h"
#include "entdec.h"
#include "modes.h"
#include "os_support.h"
#include "quant_bands.h"
#include "stack_alloc.h"
#include "vq.h"



/* celt_dec.c: bands start .. end - 1 (end 0: as before) and channels of the next frame; state after a gap or a change of the coding mode */
void celt_dec_setup(CELTDecoder *st, int start, int end, int channels);
void celt_dec_reset(CELTDecoder *st);
void celt_dec_tables(CELTDecoder *st, void *memory, int samples);     /* tables into memory of celt_tables_size(samples) bytes */

/* celt_bands_dec.c */
int celt_decode_allocation(const CELTMode *m, int start, int end, const int *offsets, const int *cap, int alloc_trim, int *intensity, int *dual_stereo,
                           opus_int32 total, opus_int32 *balance, int *bits, int *ebits, int *fine_priority, int C, int LM, ec_dec *d);
void celt_decode_bands(const CELTMode *m, int start, int end, celt_norm *X, celt_norm *Y, unsigned char *collapse_masks, const int *pulses,
                       int short_blocks, int spread, int dual_stereo, int intensity, const int *tf_res, opus_int32 total_bits, opus_int32 balance,
                       ec_dec *d, int LM, int coded_bands, opus_uint32 *seed, int disable_inv, const celt_tables_t *tables);
void celt_anti_collapse(const CELTMode *m, celt_norm *X, const unsigned char *collapse_masks, int LM, int C, int size, int start, int end,
                        const opus_val16 *logE, const opus_val16 *prev1logE, const opus_val16 *prev2logE, const int *pulses, opus_uint32 seed);
/* freq may start N values (2 N bytes) below X in the same memory: every value is read before its place is written. */
void celt_denormalise(const CELTMode *m, const celt_norm *X, celt_sig *freq, const opus_val16 *bandLogE, int start, int end, int M, int downsample, int silence);
#endif
