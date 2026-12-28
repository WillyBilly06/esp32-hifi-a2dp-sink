#ifndef PURE_SINK_SOUND_H
#define PURE_SINK_SOUND_H
/* Sound stage for audio_out_set_stage(): deep bass and loudness, for every sample rate. */
#include "audio_out.h"

/* Boost below about 100 Hz: a low shelf with half of it at SOUND_BASS_HZ. */
#define SOUND_BASS_DB 6.0f
#define SOUND_BASS_HZ 120.0f
/* Added to the volume as far as the loudest peak of the current song leaves room. */
#define SOUND_LOUD_DB 6.0f

extern const audio_out_stage_t sound_stage;
#endif
