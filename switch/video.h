/* Pemutar cutscene PSMF (H.264 + ATRAC3+) memakai FFmpeg. */
#pragma once
#include <stdint.h>

#define VIDEO_W 480
#define VIDEO_H 272

/* Bagian yang bergantung platform, supaya dekodernya bisa diuji di PC. */
typedef struct {
    void (*present)(const uint32_t *rgba, int w, int h);
    void (*audio)(const int16_t *pcm, int frames);     /* 44,1 kHz stereo */
    int (*audio_queued)(void);                         /* frame yang belum diputar (48 kHz) */
    uint64_t (*usec)(void);
    void (*sleep_usec)(uint64_t us);
    int (*stop)(void);                                 /* 1 = pemain melewati video */
} video_io;

/* frame dilompati, jeda terlama, rata-rata waktu penajaman per frame */
typedef struct { int skipped; unsigned gap_ms; unsigned sharpen_us; } video_stats;

/* Putar PSMF yang dimulai di posisi `at` pada berkas `path`. Selesai atau dilewati:
 * jumlah frame yang tampil. Gagal dibuka: -1. sharpen=1: gambar ditajamkan ke 960x544. */
int video_play(const char *path, long long at, int sharpen, const video_io *io, video_stats *st);
