#ifndef LDAC_TABLES_H
#define LDAC_TABLES_H
#include <stdint.h>

/* Transform constants for N = 128 and 256 lines: LDAC_FFT_FLOATS(N) for ldac_fft_*, then 2 N for ldac_synth. */
#define LDAC_FFT_FLOATS(n) ((n) == 256 ? 168 : 84)
extern const float ldac_tab_128[340], ldac_tab_256[680];
extern const uint8_t ldac_order[16];
extern const uint32_t ldac_step[16], ldac_rstep[16], ldac_quad[81], ldac_duo[8];
extern const uint8_t ldac_qu_lines[34], ldac_band_qus[17], ldac_sf_weight[8][34], ldac_grad_shape[1275];
typedef struct { const uint8_t *sym, *len; uint32_t bits; } ldac_code_t;
extern const ldac_code_t ldac_sf0[4], ldac_sf1[4];
#endif
