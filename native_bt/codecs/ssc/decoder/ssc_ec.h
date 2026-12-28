/* SSC range decoder (opus 1.1 entdec with EC_CODE_BITS = 24). Internal header. */
#ifndef SSC_EC_H
#define SSC_EC_H

#include <stdint.h>

typedef uint32_t opus_uint32;
typedef int32_t opus_int32;
typedef int16_t opus_int16;
typedef int16_t opus_val16;
typedef int32_t opus_val32;
typedef opus_uint32 ec_window;

/* Private names: these would otherwise clash with libopus (24-bit vs 32-bit range coder) when both are linked. */
#define ec_dec_init ssc_ec_dec_init
#define ec_tell ssc_ec_tell
#define ec_tell_frac ssc_ec_tell_frac
#define ec_decode ssc_ec_decode
#define ec_decode_bin ssc_ec_decode_bin
#define ec_dec_update ssc_ec_dec_update
#define ec_dec_bit_logp ssc_ec_dec_bit_logp
#define ec_dec_icdf ssc_ec_dec_icdf
#define ec_dec_bits ssc_ec_dec_bits
#define ec_dec_uint ssc_ec_dec_uint
#define ec_laplace_decode ssc_ec_laplace_decode
#define ec_dec ssc_ec_dec

/* Same layout as opus 1.1 ec_ctx. */
typedef struct ec_dec {
    unsigned char *buf;
    opus_uint32 storage;
    opus_uint32 end_offs;
    ec_window end_window;
    int nend_bits;
    int nbits_total;
    opus_uint32 offs;
    opus_uint32 rng;
    opus_uint32 val;
    opus_uint32 ext;
    int rem;
    int error;
} ec_dec;

/* Number of significant bits of v (EC_ILOG; 0 for 0). The builtin maps to one instruction (NSAU on Xtensa,
 * CLZ on ARM); the plain loop it replaces cost up to 24 iterations per ec_tell. */
static inline int ssc_ilog32(opus_uint32 v) {
#if defined(__GNUC__) || defined(__clang__)
    return v ? 32 - __builtin_clz((unsigned)v) : 0;
#else
    int r = 0;
    while (v) { r++; v >>= 1; }
    return r;
#endif
}

void ec_dec_init(ec_dec *d, unsigned char *buf, opus_uint32 storage);

static inline int ec_tell(ec_dec *d) { return d->nbits_total - ssc_ilog32(d->rng); }

/* opus ec_tell_frac: bits used, in 1/8 bit. Same values as the three squaring steps of opus 1.1 (a table of the 8 limits). */
static inline opus_uint32 ec_tell_frac(ec_dec *d) {
    static const uint32_t limit[8] = {35733, 38967, 42495, 46340, 50535, 55109, 60097, 65535};
    const int l = ssc_ilog32(d->rng);
    const uint32_t r = d->rng >> (l - 16);
    uint32_t b = (r >> 12) - 8;
    b += r > limit[b];
    return ((opus_uint32)d->nbits_total << 3) - (((uint32_t)l << 3) + b);
}

/* Inline forms of the most frequent operations (same results as the functions below). */
static inline void ssc_normalize(ec_dec *d) {
    while (d->rng <= 0x8000u) {
        const int last = d->rem, next = d->offs < d->storage ? d->buf[d->offs++] : 0;
        d->rem = next;
        d->nbits_total += 8;
        d->rng <<= 8;
        d->val = ((d->val << 8) + (255u & ~(uint32_t)((last << 8 | next) >> 1))) & 0x7fffffu;
    }
}
static inline unsigned ssc_ec_fs(ec_dec *d, unsigned ft) {
    const uint32_t ext = d->ext = d->rng / ft, s = d->val / ext + 1;
    return ft - (s < ft ? s : ft);
}
static inline void ssc_ec_take(ec_dec *d, unsigned fl, unsigned fh, unsigned ft) {
    const uint32_t s = d->ext * (ft - fh);
    d->val -= s;
    d->rng = fl > 0 ? d->ext * (fh - fl) : d->rng - s;
    ssc_normalize(d);
}
unsigned ec_decode(ec_dec *d, unsigned ft);
unsigned ec_decode_bin(ec_dec *d, unsigned bits);
void ec_dec_update(ec_dec *d, unsigned fl, unsigned fh, unsigned ft);
int ec_dec_bit_logp(ec_dec *d, unsigned logp);
int ec_dec_icdf(ec_dec *d, const unsigned char *icdf, unsigned ftb);
opus_uint32 ec_dec_bits(ec_dec *d, unsigned bits);
opus_uint32 ec_dec_uint(ec_dec *d, opus_uint32 ft);
int ec_laplace_decode(ec_dec *dec, unsigned fs, int decay);

/* Energy dequantisation (ssc_energy.c). Energies are int16 Q10 log2 units, layout [c*22 + band]. */
void ssc_unquant_coarse_energy(int nbEBands, int start, int end, opus_val16 *oldEBands,
                               int intra, ec_dec *dec, int C, opus_int32 budget);
void ssc_unquant_fine_energy(int nbEBands, int start, int end, opus_val16 *oldEBands,
                             const int *fine_quant, ec_dec *dec, int C);
void ssc_unquant_energy_finalise(int nbEBands, int start, int end, opus_val16 *oldEBands,
                                 const int *fine_quant, const int *fine_priority,
                                 int bits_left, ec_dec *dec, int C);

#endif
