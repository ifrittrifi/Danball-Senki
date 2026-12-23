/* Pengurai PSMF (video PSP: MPEG program stream berisi H.264 dan ATRAC3+). */
#pragma once
#include <stdint.h>
#include <stdio.h>

typedef struct {
    FILE *f;
    long long pos, end;          /* posisi baca dan akhir aliran di berkas */
    uint8_t pkt[65536];
    uint8_t audio[16384];        /* sisa data audio yang belum jadi satu frame */
    int alen;
} psmf;

enum { PSMF_END, PSMF_VIDEO, PSMF_AUDIO };

int psmf_open(psmf *p, FILE *f, long long at);
/* Paket berikutnya: PSMF_VIDEO (byte H.264 Annex B) atau PSMF_AUDIO (potongan aliran
 * ATRAC3+, ambil per frame lewat psmf_audio_frame). */
int psmf_next(psmf *p, const uint8_t **data, int *len);
void psmf_audio_push(psmf *p, const uint8_t *data, int len);
/* Satu frame ATRAC3+ tanpa kepala 8 byte; 0 bila belum lengkap. */
int psmf_audio_frame(psmf *p, uint8_t *out, int cap);
