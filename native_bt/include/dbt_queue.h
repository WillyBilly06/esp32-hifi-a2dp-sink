#ifndef DBT_QUEUE_H
#define DBT_QUEUE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>

/* One controller-task producer, one host-task consumer. No borrowed RX data.
 * Caller input/output buffers must be disjoint from queue storage. */
#ifdef DBT_QUEUE_WORDS
#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif
#ifdef CONFIG_FREERTOS_UNICORE
#define DBT_QUEUE_BYTES 16384u /* one core leaves 32 KB more of that memory: twice the queue, so the host wakes up half as often */
#else
#define DBT_QUEUE_BYTES 8192u /* seven full-size packets: see dbt_queue_use_words */
#endif
#else
#define DBT_QUEUE_BYTES 4096u
#endif
#define DBT_MAX_H4_BYTES 1029u /* 1024-byte host ACL payload + H4/ACL header. */
#define DBT_CONTROL_RESERVE_BYTES 520u

typedef enum {
    DBT_OK = 0,
    DBT_EMPTY,
    DBT_INVALID,
    DBT_NO_SPACE,
    DBT_UNSUPPORTED,
    DBT_BUSY,
    /* Accepted work with a retained, explicitly resumable lifetime. This is
     * an internal completion state, never a wire-protocol success response. */
    DBT_PENDING,
    DBT_CANCELLED,
    /* Internal codec continuation: one bounded unit made progress without a
     * PCM loan. Retain input and resume on a later worker quantum. This value
     * must never be translated into a wire-protocol success or acknowledgement. */
    DBT_PROGRESS
} dbt_result_t;

typedef struct {
    _Atomic uint32_t written;
    _Atomic uint32_t read;
    _Atomic uint32_t rejected;
    _Atomic uint32_t high_water;
#ifdef DBT_QUEUE_WORDS
    volatile uint32_t *words; /* DBT_QUEUE_BYTES of memory that takes aligned 32-bit accesses only, see dbt_queue_use_words */
#else
    uint8_t bytes[DBT_QUEUE_BYTES];
#endif
} dbt_queue_t;

/* Initialize before registering callbacks. Never reset a live queue. */
void dbt_queue_init(dbt_queue_t *queue);
#ifdef DBT_QUEUE_WORDS
/* Storage for the ring, after init and before the first push; it must be aligned to 4 bytes and stay for good. Built this way the queue
 * needs no byte-addressable memory: every record is a length word and whole payload words. */
void dbt_queue_use_words(dbt_queue_t *queue, uint32_t *words);
#endif
/* Consumer only: overwrite and drop everything that has been published. */
void dbt_queue_discard(dbt_queue_t *queue);
dbt_result_t dbt_queue_push(dbt_queue_t *queue, const uint8_t *data,
                            uint16_t size, bool reserve_control);
/* Clears consumed payload before publishing the read position. Normal media
 * records keep the original copy cost. The consumer output remains borrowed
 * storage owned by its caller, which must clear its own sensitive copies. */
dbt_result_t dbt_queue_push_sensitive(dbt_queue_t *queue, const uint8_t *data,
                                      uint16_t size, bool reserve_control);
dbt_result_t dbt_queue_pop(dbt_queue_t *queue, uint8_t *data,
                           uint16_t capacity, uint16_t *size);
/* Call only from the consumer; it is a snapshot, not a reservation. */
uint32_t dbt_queue_used(const dbt_queue_t *queue);

#endif
