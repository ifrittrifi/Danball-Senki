/* Penghitung beban. Semuanya terus bertambah (tidak pernah dinolkan); pembacanya
 * mengambil selisih antara dua saat. */
#ifndef PSPRECOMP_UKUR_H
#define PSPRECOMP_UKUR_H
#include <stdint.h>
#include <time.h>

typedef struct {
    uint64_t list_ns;       /* CPU mengolah daftar gambar (mencakup tiga baris berikut) */
    uint64_t decode_ns;     /* membaca dan menerjemahkan tekstur PSP */
    uint64_t upload_ns;     /* filter dan unggah tekstur */
    uint64_t wait_ns;       /* menunggu GPU */
    uint64_t idle_ns;       /* semua thread game menunggu waktu: CPU menganggur */
    uint64_t sd_us, sd_bytes;
    uint64_t verts, draws, uploads, upload_px, filters;
    uint64_t pipeline_ns, pipelines;   /* shader baru disiapkan */
    uint64_t baca_balik;    /* gambar GPU disalin ke CPU sambil ditunggu */
} psp_ukur_t;

extern psp_ukur_t psp_ukur;

static inline uint64_t psp_ukur_ns(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}
#endif
