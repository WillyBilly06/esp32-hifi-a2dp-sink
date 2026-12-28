/* SBC decoder: faster sample reading and synthesis with the results of the original decoder, see sbc_fast.c. */
#ifndef SBC_FAST_H
#define SBC_FAST_H
#include <stdint.h>

/* next bit: bit 31 - pos of w0 (pos 0 .. 31), w1 follows; next: address of the following word */
typedef struct { const uint32_t *next; uint32_t w0, w1; int32_t pos; } sbc_bits_t;
/* sample = (value * factor + offset) >> shift; 0 bits: factor and offset 0 */
typedef struct { int32_t bits; uint32_t factor, offset; int32_t shift; } sbc_band_t;
void sbc_samples(sbc_bits_t *b, const sbc_band_t *band, int bands, int32_t *to, int blocks);

#define SBC_WINDOW_WORDS 74
extern const int32_t sbc_window[SBC_WINDOW_WORDS + 5];
extern const signed char sbc_window_use[][3];
void sbc_block8(const int32_t *samples, int16_t *memory, int16_t *pcm, int step, const int32_t *window);
void sbc_block4(const int32_t *samples, int16_t *memory, int16_t *pcm, int step, const int32_t *constants);
#endif
