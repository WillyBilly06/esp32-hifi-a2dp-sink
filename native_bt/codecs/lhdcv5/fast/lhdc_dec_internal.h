#ifndef LHDC_DEC_INTERNAL_H
#define LHDC_DEC_INTERNAL_H
#include "lhdc_dec.h"
#include "lhdc_tables.h"

#define LHDC_NOINLINE __attribute__((noinline))

#if defined(ESP_PLATFORM)
#include "esp_cpu.h"
#include "esp_rom_sys.h"
#define LHDC_CLOCK() esp_cpu_get_cycle_count()
#define LHDC_CLOCK_PER_US() esp_rom_get_cpu_ticks_per_us()
#else
#define LHDC_CLOCK() 0u
#define LHDC_CLOCK_PER_US() 1u
#endif

struct lhdc_decoder_t {
    lhdc_dec_config_t config;
    float *out, *work;            /* 2H + 1 and H + 1 words, H samples per channel */
    uint32_t *bits;               /* one channel slice as big-endian words (behind work) */
    float *rot, *tw, *w, *dft15, *ramp;   /* transform tables in RAM (one block from tw on) */
    float *overlap[2];            /* tail of the last frame; the part that is always 0 is not stored */
    float scale;                  /* internal level to output integers */
    int gain_bytes, gain_split;   /* gain table parameters for this slice length */
    float gain_slope;
    uint32_t frame_index;
    uint16_t overlap_bytes, frame_bytes;
    uint8_t channels, initialized;
};
#endif
