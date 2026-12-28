/* Constants of the Opus CELT decoder, see tools/gen_opus_tables.py. */
#ifndef CELT_TABLES_H
#define CELT_TABLES_H
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "arch.h"

/* Inverse MDCT. rot, rev: rotations (cos, -sin) and digit-reversed order for n4 = 480, 240, 120, 60; tw5, tw3, tw4: rotations of the radix-5,
 * 3 and 4 steps for n4 = 480, the smaller sizes use every 2nd, 4th, 8th group.
 * pulses[n][k], n = 3 .. 14, k = n .. : number of ways to place k pulses in n places, without the sign of the first. */
typedef struct { const opus_int16 *rot[4], *rev[4], *tw5, *tw3, *tw4; const opus_uint32 *pulses[15]; } celt_tables_t;
extern const celt_tables_t celt_flash_tables;
extern const opus_int16 celt_window[120];

/* Copy of the tables for frames of `samples` (and their short blocks) in fast memory of celt_tables_size() bytes. */
int celt_tables_size(int samples);
void celt_tables_copy(celt_tables_t *t, void *memory, int samples);
#endif
