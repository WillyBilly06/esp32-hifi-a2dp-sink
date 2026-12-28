#ifndef PURE_SINK_AUDIO_OUT_H
#define PURE_SINK_AUDIO_OUT_H
/* Pure playback output: the decoder task (codec worker hooks) writes straight into the DMA buffers of the I2S. */
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "dbt_queue.h" /* dbt_result_t */

/* PCM5102A wiring (no MCLK). */
#define AUDIO_OUT_GPIO_BCLK 27
#define AUDIO_OUT_GPIO_WS 25
#define AUDIO_OUT_GPIO_DATA 26

/* Audio buffered (encoded queue + DMA buffers) when playback starts or resumes after an underrun; also the output latency reported to the
 * phone. Bluetooth gaps up to about this long play through without an underrun. */
#define AUDIO_OUT_BUFFER_MS 180u

typedef struct {
    uint32_t rate, level_frames, capacity_frames, target_frames, queued_frames;
    uint32_t underruns, dropped_frames, repeated_frames;
    int32_t clock_ppm; /* tuning of the audio clock that follows the phone */
    uint8_t channels, sample_bytes, volume;
    bool playing;
} audio_out_stats_t;

/* Startup, before the Bluetooth controller: creates the I2S channel with its DMA buffers. The interrupt runs on the calling core. */
esp_err_t audio_out_init(void);
/* The decoder task, woken when there is room again after audio_out_pcm returned BUSY. */
void audio_out_set_producer(TaskHandle_t task);
/* Optional: returns the encoded audio queued ahead of the decoder, in output frames (0 if unknown). Called from the decoder task. */
void audio_out_set_encoded_probe(uint32_t (*probe)(void));

/* The next three: decoder task only. */
dbt_result_t audio_out_stream(bool start, uint32_t rate, uint8_t channels, uint8_t sample_bytes);
/* OK = all frames copied, BUSY = nothing copied, try again after the next wakeup. At most 1440 frames. */
dbt_result_t audio_out_pcm(const void *samples, uint16_t frames, uint32_t rate, uint8_t channels, uint8_t sample_bytes);
/* In every round of the task; true = call again within about 20 ms (a start that waits for more audio, or the end of a stream). */
bool audio_out_poll(void);

/* A sound stage: works on the 32-bit stereo output right in the DMA buffers, in the decoder task. prepare is called for every piece and
 * must be quick when nothing has changed; false = this rate is played without it. run gets 8 to 480 stereo frames, a multiple of 8, full
 * scale 2^31, and applies the volume (0 to 1) itself. NULL = none (any task). */
typedef struct {
    const char *name;
    bool (*prepare)(unsigned rate);
    void (*run)(int32_t *frames, int count, float volume);
} audio_out_stage_t;
void audio_out_set_stage(const audio_out_stage_t *stage);
const char *audio_out_stage_name(void);

/* AVRCP absolute volume 0..127 (any task). */
void audio_out_set_volume(uint8_t volume);
/* Approximate output latency for AVDTP delay reports. */
uint16_t audio_out_delay_100us(uint32_t rate);
void audio_out_stats(audio_out_stats_t *stats);
#endif
