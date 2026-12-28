#ifndef DBT_OPUS_MULT_H
#define DBT_OPUS_MULT_H
/* Products with a shift for processors with a 32 x 32 -> 64 bit multiplier (Xtensa LX6: mulsh / mull). The generic versions of libopus put
 * them together from 16-bit parts; these give the same results for all inputs. Included before every Opus source, so that the library
 * itself stays untouched. MULT32_32_Q31 is not listed: its generic version rounds twice, which is part of the decoder's output. */
#if defined(__XTENSA__) || defined(DBT_OPUS_MULT_TEST)
#ifdef HAVE_CONFIG_H
#include "config.h"
#endif
#include "arch.h"
#include "macros.h"
#define DBT_HIGH(a, b) ((opus_int32)(((opus_int64)(opus_int32)(a) * (opus_int32)(b)) >> 32))
#define DBT_TOP(a) ((opus_int32)((opus_uint32)(opus_int32)(a) << 16))

#undef MULT16_32_Q16
#define MULT16_32_Q16(a, b) DBT_HIGH(DBT_TOP(a), b)
#undef MAC16_32_Q16
#define MAC16_32_Q16(c, a, b) ADD32(c, DBT_HIGH(DBT_TOP(a), b))
#undef MULT16_32_Q15
#define MULT16_32_Q15(a, b) ((opus_val32)(((opus_int64)(opus_val16)(a) * (opus_val32)(b)) >> 15))
#undef MAC16_32_Q15                              /* b fits in 31 bits */
#define MAC16_32_Q15(c, a, b) ADD32(c, DBT_HIGH(DBT_TOP(a), SHL32(b, 1)))
#undef MULT32_32_Q16
#define MULT32_32_Q16(a, b) ((opus_val32)(((opus_int64)(opus_val32)(a) * (opus_val32)(b)) >> 16))

#undef silk_SMULWB
#define silk_SMULWB(a, b) DBT_HIGH(a, DBT_TOP(b))
#undef silk_SMLAWB
#define silk_SMLAWB(a, b, c) ((a) + DBT_HIGH(b, DBT_TOP(c)))
#undef silk_SMULWT
#define silk_SMULWT(a, b) DBT_HIGH(a, (opus_int32)((opus_uint32)(b) & 0xffff0000u))
#undef silk_SMLAWT
#define silk_SMLAWT(a, b, c) ((a) + DBT_HIGH(b, (opus_int32)((opus_uint32)(c) & 0xffff0000u)))
#undef silk_SMULWW
#define silk_SMULWW(a, b) ((opus_int32)(((opus_int64)(opus_int32)(a) * (opus_int32)(b)) >> 16))
#undef silk_SMLAWW
#define silk_SMLAWW(a, b, c) ((a) + silk_SMULWW(b, c))
#endif
#endif
