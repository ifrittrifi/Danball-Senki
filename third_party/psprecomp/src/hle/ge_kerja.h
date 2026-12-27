/* Thread penggambar di core lain: satu antrean tugas, dikerjakan berurutan.
 * Hanya thread game yang boleh memanggil kirim dan tunggu. */
#ifndef PSPRECOMP_GE_KERJA_H
#define PSPRECOMP_GE_KERJA_H
#include <stdint.h>

/* 1 = thread jalan. 0 = gagal dibuat (tugas tetap dikerjakan di thread game oleh pemanggil). */
int  ge_kerja_mulai(void (*kerjakan)(int antrean, uint32_t stall));
void ge_kerja_kirim(int antrean, uint32_t stall);
void ge_kerja_tunggu(void);          /* sampai semua tugas selesai */
void ge_kerja_henti(void);           /* selesaikan sisa tugas lalu matikan thread */
void ge_kerja_kunci(void);           /* untuk data yang dipakai dua thread */
void ge_kerja_buka(void);
#endif
