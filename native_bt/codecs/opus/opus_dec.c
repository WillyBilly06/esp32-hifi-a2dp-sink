/* Copyright (c) 2010 Xiph.Org Foundation, Skype Limited
   Written by Jean-Marc Valin and Koen Vos */
/*
   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions
   are met:

   - Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.

   - Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
   ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
   A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER
   OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
   EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
   PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
   PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
   LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
   NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/


/* Top level of the Opus decoder (from src/opus_decoder.c of libopus 1.5.2): 48 kHz output, no error correction data, no gain. Same output.
 * Music (CELT) takes the short way through decode_music(); speech, hybrid and concealed frames and the changes between them take
 * decode_frame(). The SILK layer has its own memory, needed from the first packet that uses it. */
#include "opus_dec.h"
#include "config.h"
#include "API.h"
#include "celt/celt_dec.h"
#include "define.h"
#include "mathops.h"
#include "src/opus_private.h"
#include "structs.h"

struct dbt_opus_decoder {
   void *silk;
   silk_DecControlStruct control;
   int channels, stream_channels, bandwidth, mode, prev_mode, frame_size, prev_redundancy;
};
enum { F2_5 = 120, F5 = 240, F10 = 480, F20 = 960 };

static CELTDecoder *celt_of(dbt_opus_decoder *st) { return (CELTDecoder *)((char *)st + align(sizeof *st)); }
static int state_size(int channels) { return align(sizeof(dbt_opus_decoder)) + align(celt_decoder_get_size(channels)); }
int dbt_opus_dec_size(int channels, int samples) { return state_size(channels) + celt_tables_size(samples); }
int dbt_opus_dec_speech_size(void)
{
   int size = 0;
   (void)silk_Get_Decoder_Size(&size);
   return size;
}
void dbt_opus_dec_speech(dbt_opus_decoder *st, void *memory)
{
   st->silk = memory;
   (void)silk_InitDecoder(memory);
}
bool dbt_opus_dec_needs_speech(const dbt_opus_decoder *st, const unsigned char *packet) { return !st->silk && !(packet[0] & 0x80); }

int dbt_opus_dec_init(dbt_opus_decoder *st, int channels, int samples)
{
   OPUS_CLEAR((char *)st, state_size(channels));
   st->stream_channels = st->channels = channels;
   st->control.API_sampleRate = 48000;
   st->control.nChannelsAPI = channels;
   st->frame_size = F2_5;
   if (celt_decoder_init(celt_of(st), 48000, channels) != OPUS_OK) return OPUS_INTERNAL_ERROR;
   celt_dec_tables(celt_of(st), (char *)st + state_size(channels), samples);
   return OPUS_OK;
}
void dbt_opus_dec_reset(dbt_opus_decoder *st)
{
   celt_dec_reset(celt_of(st));
   if (st->silk) (void)silk_ResetDecoder(st->silk);
   st->stream_channels = st->channels;
   st->bandwidth = st->mode = st->prev_mode = st->prev_redundancy = 0;
   st->frame_size = F2_5;
}

static int end_band(int bandwidth)
{
   static const unsigned char end[5] = {13, 17, 17, 19, 21};
   return end[bandwidth - OPUS_BANDWIDTH_NARROWBAND];
}

static int decode_music(dbt_opus_decoder *st, const unsigned char *data, opus_int32 len, opus_int16 *pcm, int frame_size)
{
   const int size = st->frame_size;
   int ret;
   ec_dec d;
   if (size > frame_size) return OPUS_BAD_ARG;
   ec_dec_init(&d, (unsigned char *)data, len);
   celt_dec_setup(celt_of(st), 0, end_band(st->bandwidth), st->stream_channels);
   ret = celt_decode_with_ec(celt_of(st), data, len, pcm, size, &d, 0);
   st->prev_mode = MODE_CELT_ONLY;
   st->prev_redundancy = 0;
   return ret < 0 ? ret : size;
}

static void fade(const opus_int16 *from, const opus_int16 *to, opus_int16 *out, int n)
{
   int i;
   for (i = 0; i < F2_5; i++) {
      const opus_val16 w = MULT16_16_Q15(celt_window[i], celt_window[i]);
      int c;
      for (c = 0; c < n; c++, from++, to++) *out++ = SHR32(MAC16_16(MULT16_16(w, *to), Q15ONE - w, *from), 15);
   }
}

static __attribute__((noinline, cold)) int decode_frame(dbt_opus_decoder *st, const unsigned char *data, opus_int32 len, opus_int16 *pcm, int frame_size)
{
   CELTDecoder *const celt = celt_of(st);
   const int channels = st->channels;
   int i, celt_ret = 0, size, mode, bandwidth, transition = 0, accumulate, redundancy = 0, redundancy_bytes = 0, celt_to_silk = 0;
   opus_int16 *pcm_transition = NULL, *add = NULL;     /* add: speech that still has to be added to pcm */
   VARDECL(opus_int16, before);
   VARDECL(opus_int16, pcm_silk);
   VARDECL(opus_int16, redundant);
   ec_dec d;
   SAVE_STACK;

   if (frame_size < F2_5) return OPUS_BUFFER_TOO_SMALL;
   frame_size = IMIN(frame_size, 48000 / 25 * 3);
   if (len <= 1) {                                     /* nothing: conceal, but not more than the packet says */
      data = NULL;
      frame_size = IMIN(frame_size, st->frame_size);
   }
   if (data != NULL) {
      size = st->frame_size;
      mode = st->mode;
      bandwidth = st->bandwidth;
      ec_dec_init(&d, (unsigned char *)data, len);
   } else {
      size = frame_size;
      mode = st->prev_redundancy ? MODE_CELT_ONLY : st->prev_mode;
      bandwidth = 0;
      if (mode == 0) {
         OPUS_CLEAR(pcm, size * channels);
         return size;
      }
      if (size > F20) {
         do {
            const int ret = decode_frame(st, NULL, 0, pcm, IMIN(size, F20));
            if (ret < 0) return ret;
            pcm += ret * channels;
            size -= ret;
         } while (size > 0);
         return frame_size;
      }
      if (size < F20) {
         if (size > F10) size = F10;
         else if (mode != MODE_SILK_ONLY && size > F5 && size < F10) size = F5;
      }
   }
   accumulate = mode != MODE_CELT_ONLY && frame_size >= F10;
   if (data != NULL && st->prev_mode > 0 && ((mode == MODE_CELT_ONLY && st->prev_mode != MODE_CELT_ONLY && !st->prev_redundancy) ||
                                             (mode != MODE_CELT_ONLY && st->prev_mode == MODE_CELT_ONLY))) transition = 1;
   if (transition && mode == MODE_CELT_ONLY) {
      ALLOC(before, F5 * channels, opus_int16);
      pcm_transition = before;
      (void)decode_frame(st, NULL, 0, pcm_transition, IMIN(F5, size));
   }
   if (size > frame_size) {
      RESTORE_STACK;
      return OPUS_BAD_ARG;
   }
   frame_size = size;

   if (mode != MODE_CELT_ONLY) {
      opus_int16 *to = pcm;
      int done = 0;
      if (!accumulate) {
         ALLOC(pcm_silk, IMAX(F10, frame_size) * channels, opus_int16);
         to = add = pcm_silk;
      }
      if (st->prev_mode == MODE_CELT_ONLY) (void)silk_ResetDecoder(st->silk);
      st->control.payloadSize_ms = IMAX(10, 1000 * size / 48000);
      if (data != NULL) {
         st->control.nChannelsInternal = st->stream_channels;
         st->control.internalSampleRate = mode != MODE_SILK_ONLY ? 16000 : bandwidth == OPUS_BANDWIDTH_NARROWBAND ? 8000 : bandwidth == OPUS_BANDWIDTH_MEDIUMBAND ? 12000 : 16000;
      }
      st->control.enable_deep_plc = 0;
      do {
         opus_int32 n = 0;
         if (silk_Decode(st->silk, &st->control, data == NULL, done == 0, &d, to, &n, 0)) {
            if (data != NULL) {
               RESTORE_STACK;
               return OPUS_INTERNAL_ERROR;
            }
            n = frame_size;
            OPUS_CLEAR(to, frame_size * channels);
         }
         to += n * channels;
         done += n;
      } while (done < frame_size);
      /* a CELT frame of 5 ms for the change from or to CELT */
      if (data != NULL && ec_tell(&d) + 17 + 20 * (mode == MODE_HYBRID) <= 8 * len) {
         redundancy = mode == MODE_HYBRID ? ec_dec_bit_logp(&d, 12) : 1;
         if (redundancy) {
            celt_to_silk = ec_dec_bit_logp(&d, 1);
            redundancy_bytes = mode == MODE_HYBRID ? (opus_int32)ec_dec_uint(&d, 256) + 2 : len - ((ec_tell(&d) + 7) >> 3);
            len -= redundancy_bytes;
            if (len * 8 < ec_tell(&d)) len = redundancy_bytes = redundancy = 0;
            d.storage -= redundancy_bytes;
         }
      }
   }
   if (redundancy) transition = 0;
   if (transition && mode != MODE_CELT_ONLY) {
      ALLOC(before, F5 * channels, opus_int16);
      pcm_transition = before;
      (void)decode_frame(st, NULL, 0, pcm_transition, IMIN(F5, size));
   }
   celt_dec_setup(celt, 0, bandwidth ? end_band(bandwidth) : 0, st->stream_channels);
   if (redundancy) {
      ALLOC(redundant, F5 * channels, opus_int16);
      if (celt_to_silk) (void)celt_decode_with_ec(celt, data + len, redundancy_bytes, redundant, F5, NULL, 0);
   }
   celt_dec_setup(celt, mode != MODE_CELT_ONLY ? 17 : 0, 0, st->stream_channels);
   if (mode != MODE_SILK_ONLY) {
      if (mode != st->prev_mode && st->prev_mode > 0 && !st->prev_redundancy) celt_dec_reset(celt);
      celt_ret = celt_decode_with_ec(celt, data, len, pcm, IMIN(F20, frame_size), &d, accumulate);
   } else {
      if (!accumulate) OPUS_CLEAR(pcm, frame_size * channels);
      if (st->prev_mode == MODE_HYBRID && !(redundancy && celt_to_silk && st->prev_redundancy)) {   /* fade out with a silent frame */
         static const unsigned char silence[2] = {0xFF, 0xFF};
         celt_dec_setup(celt, 0, 0, st->stream_channels);
         (void)celt_decode_with_ec(celt, silence, 2, pcm, F2_5, NULL, accumulate);
      }
   }
   if (add != NULL) for (i = 0; i < frame_size * channels; i++) pcm[i] = SAT16(ADD32(pcm[i], add[i]));
   if (redundancy && !celt_to_silk) {
      opus_int16 *const last = pcm + channels * (frame_size - F2_5);
      celt_dec_reset(celt);
      celt_dec_setup(celt, 0, 0, st->stream_channels);
      (void)celt_decode_with_ec(celt, data + len, redundancy_bytes, redundant, F5, NULL, 0);
      fade(last, redundant + channels * F2_5, last, channels);
   }
   if (redundancy && celt_to_silk && (st->prev_mode != MODE_SILK_ONLY || st->prev_redundancy)) {
      OPUS_COPY(pcm, redundant, F2_5 * channels);
      fade(redundant + channels * F2_5, pcm + channels * F2_5, pcm + channels * F2_5, channels);
   }
   if (transition) {
      if (size >= F5) {
         OPUS_COPY(pcm, pcm_transition, F2_5 * channels);
         fade(pcm_transition + channels * F2_5, pcm + channels * F2_5, pcm + channels * F2_5, channels);
      } else fade(pcm_transition, pcm, pcm, channels);
   }
   st->prev_mode = mode;
   st->prev_redundancy = redundancy && !celt_to_silk;
   RESTORE_STACK;
   return celt_ret < 0 ? celt_ret : size;
}

int dbt_opus_dec_decode(dbt_opus_decoder *st, const unsigned char *data, opus_int32 len, opus_int16 *pcm, int frame_size)
{
   opus_int16 size[48];
   unsigned char toc;
   int i, count, offset, done = 0;
   if (len <= 0) return OPUS_BAD_ARG;
   count = opus_packet_parse_impl(data, len, 0, &toc, NULL, size, &offset, NULL, NULL, NULL);
   if (count < 0) return count;
   i = opus_packet_get_samples_per_frame(data, 48000);
   if (count * i > frame_size) return OPUS_BUFFER_TOO_SMALL;
   st->frame_size = i;
   st->mode = toc & 0x80 ? MODE_CELT_ONLY : (toc & 0x60) == 0x60 ? MODE_HYBRID : MODE_SILK_ONLY;
   st->bandwidth = opus_packet_get_bandwidth(data);
   st->stream_channels = toc & 4 ? 2 : 1;
   for (i = 0, data += offset; i < count; data += size[i++]) {
      const int music = st->mode == MODE_CELT_ONLY && size[i] > 1 && (st->prev_mode == MODE_CELT_ONLY || st->prev_mode == 0);
      const int ret = music ? decode_music(st, data, size[i], pcm + done * st->channels, frame_size - done) : decode_frame(st, data, size[i], pcm + done * st->channels, frame_size - done);
      if (ret < 0) return ret;
      done += ret;
   }
   return done;
}

int opus_packet_get_bandwidth(const unsigned char *data)
{
   if (data[0] & 0x80) {
      const int bandwidth = OPUS_BANDWIDTH_MEDIUMBAND + ((data[0] >> 5) & 3);
      return bandwidth == OPUS_BANDWIDTH_MEDIUMBAND ? OPUS_BANDWIDTH_NARROWBAND : bandwidth;
   }
   if ((data[0] & 0x60) == 0x60) return data[0] & 0x10 ? OPUS_BANDWIDTH_FULLBAND : OPUS_BANDWIDTH_SUPERWIDEBAND;
   return OPUS_BANDWIDTH_NARROWBAND + ((data[0] >> 5) & 3);
}

int opus_packet_get_nb_samples(const unsigned char packet[], opus_int32 len, opus_int32 Fs)
{
   int count, samples;
   if (len < 1) return OPUS_BAD_ARG;
   count = packet[0] & 3;
   if (count == 3) {
      if (len < 2) return OPUS_INVALID_PACKET;
      count = packet[1] & 0x3F;
   } else count = count ? 2 : 1;
   samples = count * opus_packet_get_samples_per_frame(packet, Fs);
   return samples * 25 > Fs * 3 ? OPUS_INVALID_PACKET : samples;       /* 120 ms */
}
