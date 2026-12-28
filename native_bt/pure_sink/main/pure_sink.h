#ifndef PURE_SINK_H
#define PURE_SINK_H
#include "sdkconfig.h"
/* Task layout. Controller and host share core 1 (as in esp32_probe); the decoder, which also writes the output, owns core 0.
 * With CONFIG_FREERTOS_UNICORE everything shares core 0 and the priorities do the rest: controller, host, decoder. */
#if CONFIG_FREERTOS_UNICORE
#define PURE_SINK_RADIO_CORE 0
#else
#define PURE_SINK_RADIO_CORE 1
#endif
#define PURE_SINK_HOST_PRIORITY 20
#define PURE_SINK_DECODER_PRIORITY 19
#define PURE_SINK_DECODER_CORE 0
#define PURE_SINK_DECODER_STACK 6656u /* Opus needs the most, about 5 KB */
#define PURE_SINK_BACKGROUND_CORE PURE_SINK_RADIO_CORE

/* "heap[why]: free/min/largest" for MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT. */
void pure_sink_heap_log(const char *why);
/* The minimum in the logs counts from here on (called when a codec is opened). */
void pure_sink_heap_restart(void);
#endif
