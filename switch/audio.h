/* Keluaran suara lewat audout. */
#pragma once
void audio_start(void);
void audio_stop(void);
#include <stdint.h>
/* Jalur suara pemutar video: PCM 44,1 kHz stereo. */
void audio_video_write(const int16_t *pcm, int frames);
int  audio_video_queued(void);     /* frame 48 kHz yang belum diputar */
void audio_video_stop(void);       /* buang sisanya */
