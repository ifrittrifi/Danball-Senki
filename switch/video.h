/* Pemutar cutscene PSMF (H.264 + ATRAC3+) memakai FFmpeg. */
#pragma once
#include <stdint.h>

#define VIDEO_W 480
#define VIDEO_H 272

/* Bagian yang bergantung platform, supaya dekodernya bisa diuji di PC. */
typedef struct {
    void (*present)(const uint32_t *rgba);             /* VIDEO_W x VIDEO_H */
    void (*audio)(const int16_t *pcm, int frames);     /* 44,1 kHz stereo */
    int (*audio_queued)(void);                         /* frame yang belum diputar (48 kHz) */
    uint64_t (*usec)(void);
    void (*sleep_usec)(uint64_t us);
    int (*stop)(void);                                 /* 1 = pemain melewati video */
} video_io;

typedef struct { int skipped; unsigned gap_ms; } video_stats;   /* frame dilompati, jeda terlama */

/* Putar PSMF yang dimulai di posisi `at` pada berkas `path`. Selesai atau dilewati:
 * jumlah frame yang tampil. Gagal dibuka: -1. */
int video_play(const char *path, long long at, const video_io *io, video_stats *st);
