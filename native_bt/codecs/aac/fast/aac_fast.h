/* AAC-LC decoder: faster replacements for dct4.c, fft.c, imdct.c, dequant.c, stproc.c and huffman.c of the Helix decoder, with the same
 * results. Derived from the Helix sources, RealNetworks Public Source License, see the license block in aac_spectrum.c. */
#ifndef AAC_FAST_H
#define AAC_FAST_H
#include <stdint.h>

/* ---- spectrum: codewords to signal values */
typedef struct { uint32_t last; int32_t previous; } aac_code_t;          /* see gen_aac_tables.py */
extern const aac_code_t aac_codes[];
extern const unsigned char aac_codebook[12];

/* Bit reader: the next bit is bit 31 - pos of w0 (pos 0 .. 31), w1 follows; next: following word in the packet, zero from the word `end`. */
typedef struct { const uint32_t *next, *end; uint32_t w0, w1; int32_t pos; } aac_bits_t;

/* n values (coefficients) of a band. value[k]: signal value of the quantized value k; signed codebooks read -k at value[8 - k] (quads) or
 * value[32 - k] (pairs).
 * Return the bitwise or of the magnitudes. */
int aac_quads_signed(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value);     /* codebooks 1, 2 */
int aac_quads(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value);            /* 3, 4 */
int aac_pairs_signed(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value);     /* 5, 6 */
int aac_pairs(aac_bits_t *b, const aac_code_t *code, int *to, int n, const int *value);            /* 7 .. 10 */
/* mid / side to left / right, values below 2^30; bits[0], bits[1]: bitwise or of the magnitudes */
void aac_mid_side(int *left, int *right, int n, int *bits);

/* ---- synthesis: inverse MDCT, window, 16-bit output */
/* n: 1024 or 128 lines. */
void aac_turn_in(int *x, int n, const int *rot, int shift);                 /* dct4.c PreMultiply(Rescale); shift 0 .. */
void aac_reverse(int *x, int half, const unsigned char *order);             /* fft.c BitReverse; half: words per half */
void aac_first8(int *x, int count);                                         /* R8FirstPass */
void aac_first4(int *x, int count);                                         /* R4FirstPass */
void aac_core4(int *x, int groups, int size, const int *rot);               /* one stage of R4Core: groups of `size` steps, 4, 8, 16, 32, 128 */
void aac_turn_out(int *x, int n, const int *rot, int skip);                 /* PostMultiply; skip: words from one rotation to the next */
void aac_turn_out_shift(int *x, int n, const int *rot, int skip, int shift);/* PostMultiplyRescale */
/* From both ends of a window part to the middle: count values up and down each */
typedef struct {
    const int *up, *down;                                                   /* transform output: rising, falling */
    int *over_up, *over_down;                                               /* overlap */
    short *pcm_up, *pcm_down;
    const int *previous, *current;                                          /* window halves for the old and the new part */
    int channels, count;
} aac_window_t;
void aac_window(const aac_window_t *w);                                     /* count a multiple of 4 */
#endif
