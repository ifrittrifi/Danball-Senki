/* Pengecek untuk rencana menggambar di core lain: apakah game menimpa data gambar
 * (daftar, titik, indeks, tekstur, palet) sebelum mengirim daftar berikutnya?
 * Hanya membaca memori game; tidak mengubah jalannya permainan. */
#ifndef PSPRECOMP_GE_CEK_H
#define PSPRECOMP_GE_CEK_H
#include <stdint.h>

enum { GE_CEK_DAFTAR, GE_CEK_TITIK, GE_CEK_INDEKS, GE_CEK_TEKSTUR, GE_CEK_PALET, GE_CEK_JENIS };

extern int psp_ge_cek;               /* 1 = nyala (config.ini: cek_paralel) */

void ge_cek_catat(int jenis, uint32_t addr, uint32_t len);
void ge_cek_tekstur(const uint32_t *reg);
void ge_cek_tunggu(void);            /* game menunggu gambar selesai: ambil sidik */
void ge_cek_kirim(void);             /* game mengirim daftar baru: bandingkan */
/* Untuk uji: jumlah frame yang datanya berubah, per jenis. */
unsigned ge_cek_berubah(int jenis);
#endif
