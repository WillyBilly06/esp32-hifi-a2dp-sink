/* Pure playback output: the decoder writes straight into the DMA buffers of the I2S.
 *
 * decoder task                                   I2S interrupt
 *   audio_out_stream(start/stop)
 *   audio_out_pcm(frames) --> 32-bit stereo,
 *        volume --> DMA buffer                   counts the buffers played and wakes the
 *   BUSY while all buffers are full              decoder when half of them are empty
 *
 * There is no output task, no PCM ring and no copy in between. The DMA buffers are allocated once, at startup, so they lie below everything
 * a codec allocates and never split the heap between two streams; another sample rate only changes the clock.
 *
 * Jitter buffer: the total buffered audio is the DMA buffers PLUS the encoded packets still queued for the decoder (reported by the A2DP
 * layer). Encoded audio is 5-10x smaller than PCM, so nearly all of the Bluetooth jitter reserve stays compressed: playback (re)starts
 * once AUDIO_OUT_BUFFER_MS are buffered in total, and the decoder keeps the DMA buffers topped up from the queue.
 *
 * Clock drift: the phone's media clock and our APLL differ by tens of ppm. The samples are never touched: a slow moving average of the
 * TOTAL buffered audio (time constant ~2.5 s, so Bluetooth bursts do not trigger it) tunes the APLL itself, in steps of about 1.5 ppm and
 * by at most TRIM_MAX_PPM, so that the average returns to its set-point. Every decoded sample reaches the DAC exactly once.
 * Only without that clock (APLL not available, or chip revision 0, whose APLL has no fine divider) one stereo frame is dropped or repeated
 * per 2 buffers while the average is more than DRIFT_BAND_MS away from the set-point. */
#include "audio_out.h"

#include <math.h>
#include <stdatomic.h>
#include <string.h>

#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "esp_chip_info.h"
#include "esp_log.h"
#include "esp_private/regi2c_ctrl.h"
#include "esp_timer.h"
#include "soc/regi2c_apll.h"
#include "soc/soc_caps.h"

#define BUFFERS 6u  /* 15 ms at 192 kHz, 60 ms at 48 kHz: the decoder refills three at a time */
#define FRAMES 480u /* per buffer (the DMA takes up to 511) */
#define CAPACITY (BUFFERS * FRAMES)
#define DRIFT_BAND_MS 20u
#define DRIFT_SHIFT 8    /* moving average over 256 buffers (~2.5 s at 48 kHz) */
#define DRIFT_SPACING 2u /* at most one correction per 2 buffers */
#define TRIM_MAX_PPM 300 /* half a hundredth of a semitone */
#define TRIM_PPM_PER_MS 8 /* 50 ppm of drift: 6 ms beside the set-point */
#define VOLUME_RANGE_DB 50.0f /* AVRCP 1 -> -50 dB, 127 -> 0 dB, 0 -> mute */

static const char *TAG = "audio_out";

typedef enum { OUT_IDLE, OUT_PREFILL, OUT_PLAY, OUT_DRAIN } out_state_t;

/* The DMA plays its buffers round and round, from the first one on after every start. Buffer number n lies in buffer[n % BUFFERS]: the
 * numbers below `played` are done (and cleared by the driver), `played` is playing, `filled` is the one the decoder writes next. */
static int32_t *buffer[BUFFERS];
static _Atomic uint32_t played;
static _Atomic uint32_t wake_at; /* wake the decoder at this count */
static _Atomic bool learning;    /* startup: the driver tells us its buffers */
static TaskHandle_t producer;

/* Decoder task only (audio_out_stats reads some of it). */
static out_state_t state;
static uint32_t filled, fill_at; /* buffer being written and frames already in it */
static uint32_t rate_now;
static uint8_t channels_now, sample_bytes_now;
static uint32_t start_level, target, band, queued_peak; /* frames */
static int32_t level_average_q8;
static uint32_t buffers_since_trim;
static int64_t prefill_began_us, last_underrun_log_us;
static uint32_t (*encoded_probe)(void); /* encoded audio queued ahead of the decoder, in output frames (A2DP layer) */
static i2s_chan_handle_t channel;
static bool channel_enabled, channel_apll;
static uint32_t channel_rate;
static uint32_t trim_base, trim_now; /* APLL multiplier * 65536: nominal and as programmed; base 0 = cannot be tuned */

static _Atomic int32_t gain_q16 = 65536;
static _Atomic uint32_t volume_now = 127;
static _Atomic uint32_t stat_underruns, stat_dropped, stat_repeated, stat_target, stat_queued, stat_level;
static _Atomic int32_t stat_trim_ppm;
static _Atomic bool stat_playing;

/* ------------------------------------------------------------------ volume */
void audio_out_set_volume(uint8_t volume) {
    if (volume > 127) volume = 127;
    int32_t gain;
    if (volume == 127) gain = 65536;
    else if (volume == 0) gain = 0;
    else {
        float db = -VOLUME_RANGE_DB * (float)(127u - volume) / 126.0f;
        gain = (int32_t)lroundf(65536.0f * powf(10.0f, db / 20.0f));
    }
    atomic_store_explicit(&gain_q16, gain, memory_order_relaxed);
    atomic_store_explicit(&volume_now, volume, memory_order_relaxed);
}

/* -------------------------------------------------------------- sound stage */
static const audio_out_stage_t *_Atomic stage_wanted;
static const audio_out_stage_t *stage_now; /* NULL: the volume has been applied by convert() */
static uint32_t staged;                    /* frames of the buffer being written that the stage has done */
void audio_out_set_stage(const audio_out_stage_t *stage) { atomic_store_explicit(&stage_wanted, stage, memory_order_release); }
const char *audio_out_stage_name(void) {
    const audio_out_stage_t *const stage = atomic_load_explicit(&stage_wanted, memory_order_acquire);
    return stage ? stage->name : "plain";
}
static float stage_volume(void) { return (float)atomic_load_explicit(&gain_q16, memory_order_relaxed) * 0x1p-16f; }
static void stage_choose(void) {
    const audio_out_stage_t *const stage = atomic_load_explicit(&stage_wanted, memory_order_acquire);
    stage_now = stage && stage->prepare(rate_now) ? stage : NULL;
}
/* Everything up to frame `end` of a buffer, in multiples of 8; the few frames left over wait for the next piece. */
static void stage_run(int32_t *frames, uint32_t end) {
    const uint32_t n = (end - staged) & ~7u;
    if (stage_now && n) stage_now->run(frames + 2u * staged, (int)n, stage_volume());
    staged += n;
}

/* ------------------------------------------------------------- APLL tuning */
/* f = crystal * (4 + sdm2 + sdm1/256 + sdm0/65536) / (2 * (o_div + 2)). Only the multiplier is written: no recalibration, no gap. */
static void trim_begin(bool apll) {
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    trim_base = trim_now = 0;
    if (apll && chip.revision >= 100)
        trim_base = trim_now = ((4u + REGI2C_READ_MASK(I2C_APLL, I2C_APLL_DSDM2)) << 16) |
                               ((uint32_t)REGI2C_READ_MASK(I2C_APLL, I2C_APLL_DSDM1) << 8) |
                               REGI2C_READ_MASK(I2C_APLL, I2C_APLL_DSDM0);
    atomic_store_explicit(&stat_trim_ppm, 0, memory_order_relaxed);
}
static void trim_set(int32_t ppm) {
    if (ppm > TRIM_MAX_PPM) ppm = TRIM_MAX_PPM;
    if (ppm < -TRIM_MAX_PPM) ppm = -TRIM_MAX_PPM;
    const uint32_t next = trim_base + (uint32_t)((int32_t)(trim_base >> 4) * ppm / 62500); /* base * ppm / 10^6 */
    atomic_store_explicit(&stat_trim_ppm, ppm, memory_order_relaxed);
    if (next == trim_now) return;
    const uint32_t sdm = next - (4u << 16), changed = next ^ trim_now;
    if (changed >> 16) REGI2C_WRITE_MASK(I2C_APLL, I2C_APLL_DSDM2, sdm >> 16);
    if (changed >> 8 & 255u) REGI2C_WRITE_MASK(I2C_APLL, I2C_APLL_DSDM1, sdm >> 8 & 255u);
    if (changed & 255u) REGI2C_WRITE_MASK(I2C_APLL, I2C_APLL_DSDM0, sdm & 255u);
    trim_now = next;
}

/* --------------------------------------------------------------------- I2S */
/* A buffer has been played; the driver clears it after this, so a buffer that is not refilled in time plays as silence. */
static bool IRAM_ATTR buffer_played(i2s_chan_handle_t handle, i2s_event_data_t *event, void *context) {
    (void)handle;
    (void)context;
    uint32_t count = atomic_load_explicit(&played, memory_order_relaxed);
    if (atomic_load_explicit(&learning, memory_order_relaxed)) {
        if (count < BUFFERS) buffer[count] = event->dma_buf;
    } else {
        /* An interrupt that came too late stands for more than one buffer. */
        for (unsigned i = 0; i < BUFFERS && buffer[count % BUFFERS] != event->dma_buf; ++i) ++count;
    }
    ++count;
    const uint32_t before = atomic_exchange_explicit(&played, count, memory_order_seq_cst);
    const uint32_t wanted = atomic_load_explicit(&wake_at, memory_order_seq_cst);
    BaseType_t higher = pdFALSE;
    if (producer && (int32_t)(before - wanted) < 0 && (int32_t)(count - wanted) >= 0) vTaskNotifyGiveFromISR(producer, &higher);
    return higher == pdTRUE;
}
static void channel_stop(void) {
    if (channel && channel_enabled) (void)i2s_channel_disable(channel);
    channel_enabled = false;
}
static void channel_delete(void) {
    channel_stop();
    if (channel) (void)i2s_del_channel(channel);
    channel = NULL;
    channel_rate = 0;
}
static esp_err_t channel_start(void) {
    atomic_store_explicit(&played, 0, memory_order_relaxed);
    atomic_store_explicit(&wake_at, 0, memory_order_relaxed);
    const esp_err_t err = i2s_channel_enable(channel);
    channel_enabled = err == ESP_OK;
    return err;
}
static esp_err_t channel_create(uint32_t rate, bool apll) {
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = BUFFERS;
    chan_cfg.dma_frame_num = FRAMES;
    chan_cfg.auto_clear_after_cb = true; /* underrun plays zeros, never stale audio */
    esp_err_t err = i2s_new_channel(&chan_cfg, &channel, NULL);
    if (err != ESP_OK) {
        channel = NULL;
        return err;
    }
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(rate),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = I2S_GPIO_UNUSED,
                     .bclk = AUDIO_OUT_GPIO_BCLK,
                     .ws = AUDIO_OUT_GPIO_WS,
                     .dout = AUDIO_OUT_GPIO_DATA,
                     .din = I2S_GPIO_UNUSED,
                     .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false}},
    };
#if SOC_I2S_SUPPORTS_APLL
    if (apll) std_cfg.clk_cfg.clk_src = I2S_CLK_SRC_APLL;
#else
    (void)apll;
#endif
    err = i2s_channel_init_std_mode(channel, &std_cfg);
    const i2s_event_callbacks_t callbacks = {.on_sent = buffer_played};
    if (err == ESP_OK) err = i2s_channel_register_event_callback(channel, &callbacks, NULL);
    if (err == ESP_OK) {
        /* one round of silence tells where the driver has put its buffers */
        atomic_store(&learning, true);
        err = channel_start();
        for (unsigned ms = 0; err == ESP_OK && atomic_load(&played) < BUFFERS; ++ms) {
            if (ms > 500u) err = ESP_ERR_TIMEOUT;
            vTaskDelay(1);
        }
        channel_stop();
        atomic_store(&learning, false);
    }
    if (err != ESP_OK) {
        channel_delete();
        return err;
    }
    channel_rate = rate;
    channel_apll = apll;
    trim_begin(apll);
    return ESP_OK;
}
static esp_err_t channel_prepare(uint32_t rate) {
    channel_stop();
    if (channel && channel_rate == rate) return ESP_OK;
    if (channel) {
        i2s_std_clk_config_t clock = I2S_STD_CLK_DEFAULT_CONFIG(rate);
#if SOC_I2S_SUPPORTS_APLL
        if (channel_apll) clock.clk_src = I2S_CLK_SRC_APLL;
#endif
        if (i2s_channel_reconfig_std_clock(channel, &clock) == ESP_OK) {
            channel_rate = rate;
            trim_begin(channel_apll);
            return ESP_OK;
        }
        channel_delete();
    }
    esp_err_t err = channel_create(rate, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "I2S with APLL at %u Hz failed (%s), using the default clock", (unsigned)rate, esp_err_to_name(err));
        err = channel_create(rate, false);
    }
    return err;
}

/* ------------------------------------------------------------------ levels */
static uint32_t queued_frames(void) {
    uint32_t queued = encoded_probe ? encoded_probe() : 0;
    if (queued > 2u * rate_now) queued = 0; /* implausible estimate: ignore */
    atomic_store_explicit(&stat_queued, queued, memory_order_relaxed);
    return queued;
}
/* Frames in the DMA buffers, with the one that is playing. */
static uint32_t output_frames(void) {
    const int32_t ahead = (int32_t)(filled - atomic_load_explicit(&played, memory_order_acquire));
    return ahead > 0 ? (uint32_t)ahead * FRAMES + fill_at : 0;
}
static void prefill(void) {
    channel_stop();
    atomic_store_explicit(&played, 0, memory_order_relaxed);
    filled = fill_at = 0;
    staged = 0;
    state = OUT_PREFILL;
    prefill_began_us = esp_timer_get_time();
    atomic_store_explicit(&stat_playing, false, memory_order_relaxed);
}
/* Start once enough audio waits, here and in the packet queue. If it does not come, or if the queue is unknown, start anyway after a while. */
static bool start_when_ready(void) {
    const uint32_t queued = queued_frames(), here = filled * FRAMES + fill_at;
    const int64_t waited = esp_timer_get_time() - prefill_began_us;
    if (!here || (here + queued < start_level && waited < (queued ? 2000 : 1000) * (int64_t)AUDIO_OUT_BUFFER_MS)) return false;
    if (filled < BUFFERS) memset(buffer[filled] + 2u * fill_at, 0, (FRAMES - fill_at) * 8u);
    for (uint32_t i = filled + 1u; i < BUFFERS; ++i) memset(buffer[i], 0, FRAMES * 8u);
    const esp_err_t err = channel_start();
    if (err != ESP_OK) {
        /* The decoder keeps getting BUSY, times out and the stream is retired. */
        ESP_LOGE(TAG, "i2s_channel_enable: %s", esp_err_to_name(err));
        prefill_began_us = esp_timer_get_time();
        return false;
    }
    state = OUT_PLAY;
    level_average_q8 = (int32_t)((here + queued) << 8); /* start the drift average at the real level */
    atomic_store_explicit(&stat_playing, true, memory_order_relaxed);
    ESP_LOGI(TAG, "playing (buffered %u ms: output %u + encoded %u, after %u ms)", (unsigned)((here + queued) * 1000u / rate_now),
             (unsigned)(here * 1000u / rate_now), (unsigned)(queued * 1000u / rate_now), (unsigned)(waited / 1000));
    return true;
}
static void underrun(void) {
    const uint32_t count = atomic_fetch_add_explicit(&stat_underruns, 1, memory_order_relaxed) + 1u;
    prefill();
    if (prefill_began_us - last_underrun_log_us > 2000000) {
        last_underrun_log_us = prefill_began_us;
        ESP_LOGW(TAG, "underrun #%u, re-buffering %u ms", (unsigned)count, (unsigned)AUDIO_OUT_BUFFER_MS);
    }
}
/* Once per buffer: -1 = drop a frame, 1 = repeat one; 0 = nothing, or the clock has been tuned. */
static int follow_clock(void) {
    const uint32_t queued = queued_frames(), total = output_frames() + queued;
    if (queued > queued_peak) queued_peak = queued;
    /* At high rates the queue may never hold the full target: then the set-point is what it has reached. */
    uint32_t set_point = CAPACITY * 3u / 4u + queued_peak;
    if (set_point > target) set_point = target;
    atomic_store_explicit(&stat_target, set_point, memory_order_relaxed);
    atomic_store_explicit(&stat_level, total - queued, memory_order_relaxed);
    level_average_q8 += ((int32_t)(total << 8) - level_average_q8) >> DRIFT_SHIFT;
    if (++buffers_since_trim < DRIFT_SPACING) return 0;
    const int32_t away = (level_average_q8 >> 8) - (int32_t)set_point; /* too much buffered = play faster */
    if (trim_base) {
        buffers_since_trim = 0;
        trim_set((int32_t)((int64_t)away * (1000 * TRIM_PPM_PER_MS) / (int32_t)rate_now));
        return 0;
    }
    if (away <= (int32_t)band && away >= -(int32_t)band) return 0;
    buffers_since_trim = 0;
    return away > 0 ? -1 : 1;
}

/* -------------------------------------------------------------- PCM -> DMA */
/* n frames of the stream's format as 32-bit stereo, with the volume. Full volume passes every bit. */
static void convert(int32_t *out, const void *samples, uint32_t n, int32_t gain) {
    const bool unity = gain >= 65536;
    const uint32_t step = channels_now == 2 ? 1u : 0u;
    if (sample_bytes_now == 4) {
        const int32_t *s = samples, g = unity ? 0 : gain << 15;
        if (unity && step) memcpy(out, s, n * 8u);
        else if (unity) for (; n; --n, ++s, out += 2) out[0] = out[1] = s[0];
        else for (; n; --n, s += 1u + step, out += 2) {
            const int32_t a = s[0], b = s[step];
            out[0] = (int32_t)((uint32_t)(int32_t)(((int64_t)a * g) >> 32) << 1);
            out[1] = (int32_t)((uint32_t)(int32_t)(((int64_t)b * g) >> 32) << 1);
        }
    } else if (sample_bytes_now == 2) {
        const int16_t *s = samples;
        for (; n; --n, s += 1u + step, out += 2) { /* |sample * gain| <= 2^31 */
            out[0] = s[0] * gain;
            out[1] = s[step] * gain;
        }
    } else { /* packed 24 bit, little endian */
        const uint8_t *s = samples;
        for (; n; --n, s += 3u * (1u + step), out += 2) {
            const uint8_t *r = s + 3u * step;
            const int32_t a = (int32_t)((uint32_t)s[0] << 8 | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 24);
            const int32_t b = (int32_t)((uint32_t)r[0] << 8 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 24);
            out[0] = unity ? a : (int32_t)(((int64_t)a * gain) >> 16);
            out[1] = unity ? b : (int32_t)(((int64_t)b * gain) >> 16);
        }
    }
}

dbt_result_t audio_out_pcm(const void *samples, uint16_t frames, uint32_t rate, uint8_t channels, uint8_t sample_bytes) {
    if (!samples || !frames || frames > CAPACITY / 2u) return DBT_INVALID;
    if ((state != OUT_PREFILL && state != OUT_PLAY) || rate != rate_now || channels != channels_now || sample_bytes != sample_bytes_now)
        return DBT_INVALID; /* PCM outside a started stream or with another format */
    if (state == OUT_PLAY && (int32_t)(filled - atomic_load_explicit(&played, memory_order_acquire)) <= 0) underrun();
    if (state == OUT_PREFILL) {
        if (!filled && !fill_at) prefill_began_us = esp_timer_get_time(); /* the wait counts from the first audio on */
        (void)start_when_ready();
    }
    const uint32_t done = state == OUT_PLAY ? atomic_load_explicit(&played, memory_order_acquire) : 0;
    const uint32_t room = (done + BUFFERS - filled) * FRAMES - fill_at;
    if (room < frames) {
        if (state == OUT_PLAY) { /* sleep until half of the buffers are empty: then several frames are decoded in a row */
            const uint32_t at = filled - BUFFERS / 2u;
            atomic_store_explicit(&wake_at, at, memory_order_seq_cst);
            if ((int32_t)(atomic_load_explicit(&played, memory_order_seq_cst) - at) >= 0 && producer) xTaskNotifyGive(producer);
        }
        return DBT_BUSY;
    }
    const uint8_t *in = samples;
    const uint32_t in_bytes = (uint32_t)channels * sample_bytes;
    if (staged >= fill_at) stage_choose(); /* no change while frames wait for the stage */
    const int32_t gain = stage_now ? 65536 : atomic_load_explicit(&gain_q16, memory_order_relaxed);
    for (uint32_t left = frames; left;) {
        uint32_t n = FRAMES - fill_at;
        if (n > left) n = left;
        int32_t *const out = buffer[filled % BUFFERS];
        convert(out + 2u * fill_at, in, n, gain);
        in += n * in_bytes;
        left -= n;
        fill_at += n;
        stage_run(out, fill_at);
        if (fill_at < FRAMES) break;
        fill_at = staged = 0;
        ++filled;
        const int slip = state == OUT_PLAY ? follow_clock() : 0;
        if (slip < 0) { /* leave out the last frame */
            --filled;
            fill_at = staged = FRAMES - 1u;
            atomic_fetch_add_explicit(&stat_dropped, 1, memory_order_relaxed);
        } else if (slip > 0 && (int32_t)(filled - atomic_load(&played)) < (int32_t)BUFFERS && left < FRAMES) {
            memcpy(buffer[filled % BUFFERS], out + 2u * (FRAMES - 1u), 8u); /* play the last frame twice */
            fill_at = staged = 1;
            atomic_fetch_add_explicit(&stat_repeated, 1, memory_order_relaxed);
        }
    }
    return DBT_OK;
}

dbt_result_t audio_out_stream(bool start, uint32_t rate, uint8_t channels, uint8_t sample_bytes) {
    if (!start) {
        if (state == OUT_PLAY) { /* play out what is buffered, then stop the clocks (audio_out_poll) */
            if (fill_at) {
                memset(buffer[filled % BUFFERS] + 2u * fill_at, 0, (FRAMES - fill_at) * 8u);
                stage_run(buffer[filled % BUFFERS], FRAMES);
                fill_at = staged = 0;
                ++filled;
            }
            state = OUT_DRAIN;
            atomic_store_explicit(&wake_at, filled, memory_order_seq_cst);
        } else if (state == OUT_PREFILL) {
            channel_stop();
            state = OUT_IDLE;
            ESP_LOGI(TAG, "stream stop");
        }
        atomic_store_explicit(&stat_playing, false, memory_order_relaxed);
        return DBT_OK;
    }
    if (!rate || channels < 1 || channels > 2 || sample_bytes < 2 || sample_bytes > 4) return DBT_INVALID;
    const esp_err_t err = channel_prepare(rate);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "output for %u Hz failed: %s", (unsigned)rate, esp_err_to_name(err));
        state = OUT_IDLE;
        return DBT_INVALID;
    }
    rate_now = rate;
    channels_now = channels;
    sample_bytes_now = sample_bytes;
    start_level = target = (uint32_t)((uint64_t)rate * AUDIO_OUT_BUFFER_MS / 1000u);
    band = rate * DRIFT_BAND_MS / 1000u;
    queued_peak = buffers_since_trim = 0;
    atomic_store_explicit(&stat_target, target, memory_order_relaxed);
    prefill();
    ESP_LOGI(TAG, "stream start: %u Hz %s %s -> I2S 32-bit stereo, buffer %u ms (output %u ms + encoded queue)", (unsigned)rate,
             sample_bytes == 2 ? "S16" : sample_bytes == 3 ? "S24" : "S32", channels == 1 ? "mono" : "stereo", (unsigned)AUDIO_OUT_BUFFER_MS,
             (unsigned)(CAPACITY * 1000u / rate));
    return DBT_OK;
}

bool audio_out_poll(void) {
    if (state == OUT_PREFILL) {
        if (filled || fill_at) return !start_when_ready();
    } else if (state == OUT_DRAIN) {
        if ((int32_t)(atomic_load_explicit(&played, memory_order_acquire) - filled) < 0) return true;
        channel_stop();
        state = OUT_IDLE;
        ESP_LOGI(TAG, "stream stop (drained)");
    }
    return false;
}

esp_err_t audio_out_init(void) {
    if (channel) return ESP_OK;
    const esp_err_t err = channel_prepare(48000);
    if (err != ESP_OK) return err;
    ESP_LOGI(TAG, "I2S BCLK=%d WS=%d DATA=%d, DMA %ux%u frames", AUDIO_OUT_GPIO_BCLK, AUDIO_OUT_GPIO_WS, AUDIO_OUT_GPIO_DATA,
             (unsigned)BUFFERS, (unsigned)FRAMES);
    return ESP_OK;
}

void audio_out_set_producer(TaskHandle_t task) { producer = task; }
void audio_out_set_encoded_probe(uint32_t (*probe)(void)) { encoded_probe = probe; }

uint16_t audio_out_delay_100us(uint32_t rate) {
    (void)rate; /* the drift control holds the total at the startup buffer */
    return (uint16_t)(AUDIO_OUT_BUFFER_MS * 10u);
}

void audio_out_stats(audio_out_stats_t *s) {
    if (!s) return;
    memset(s, 0, sizeof(*s));
    s->level_frames = atomic_load_explicit(&stat_level, memory_order_relaxed);
    s->rate = rate_now;
    s->channels = channels_now;
    s->sample_bytes = sample_bytes_now;
    s->capacity_frames = CAPACITY;
    s->target_frames = atomic_load_explicit(&stat_target, memory_order_relaxed);
    s->queued_frames = atomic_load_explicit(&stat_queued, memory_order_relaxed);
    s->underruns = atomic_load_explicit(&stat_underruns, memory_order_relaxed);
    s->dropped_frames = atomic_load_explicit(&stat_dropped, memory_order_relaxed);
    s->repeated_frames = atomic_load_explicit(&stat_repeated, memory_order_relaxed);
    s->clock_ppm = atomic_load_explicit(&stat_trim_ppm, memory_order_relaxed);
    s->volume = (uint8_t)atomic_load_explicit(&volume_now, memory_order_relaxed);
    s->playing = atomic_load_explicit(&stat_playing, memory_order_relaxed);
}
