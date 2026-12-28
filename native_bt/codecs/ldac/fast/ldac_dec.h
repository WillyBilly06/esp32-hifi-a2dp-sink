/* LDAC decoder for one stream: 128 or 256 samples per frame and channel, 32-bit output. */
#ifndef LDAC_DEC_H
#define LDAC_DEC_H
#include <stdbool.h>
#include <stdint.h>

typedef struct ldac_dec ldac_dec_t;
typedef enum { LDAC_DEC_MONO, LDAC_DEC_DUAL, LDAC_DEC_STEREO } ldac_dec_mode_t;

uint32_t ldac_dec_bytes(unsigned samples, ldac_dec_mode_t mode);          /* size of the decoder, 8-byte aligned; 0: not supported */
void ldac_dec_init(ldac_dec_t *d, unsigned samples, ldac_dec_mode_t mode);
void ldac_dec_reset(ldac_dec_t *d);                                       /* forget the last frame */
/* frame: 3 header bytes (checked by the caller) and size - 3 <= 512 bytes of data. false: damaged frame, no output. */
bool ldac_dec_frame(ldac_dec_t *d, const uint8_t *frame, unsigned size);
int32_t *ldac_dec_pcm(ldac_dec_t *d);                                     /* interleaved samples of the last frame */
#endif
