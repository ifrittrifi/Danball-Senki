/* Pengukur untuk rencana menggambar di core lain: berapa waktu yang akan dihemat, dihitung dari
 * waktu nyata tiap potongan daftar gambar. Tidak mengubah jalannya permainan.
 *
 * Dua cara dihitung sekaligus:
 *   aman  - core lain menggambar, game tetap menunggu di DrawSync/ListSync seperti di PSP.
 *   tunda - game tidak menunggu di sana, baru menunggu saat mengirim daftar berikutnya. */
#ifndef PSPRECOMP_GE_CEK_H
#define PSPRECOMP_GE_CEK_H
#include <stdint.h>

extern int psp_ge_cek;               /* 1 = nyala (config.ini: cek_paralel) */

/* Waktu dalam ns, jam monoton. */
void ge_cek_jalan(uint64_t mulai, uint64_t selesai);   /* satu potongan daftar baru diolah */
void ge_cek_tunggu(uint64_t kini);                     /* game menunggu gambar selesai */
void ge_cek_kirim(uint64_t kini);                      /* game mengirim daftar baru */
/* Satu perintah gambar: jenis titik (VTYPE), bercahaya atau tidak, jumlah titik, lamanya, dan
 * bagian dari lama itu yang dipakai menyerahkan hasil ke penggambar (GPU). */
void ge_cek_prim(uint32_t vtype, int cahaya, unsigned titik, uint64_t ns, uint64_t ns_gpu);
/* Untuk uji: total hemat (ns) sejak laporan terakhir; cara 0 = aman, 1 = tunda. */
uint64_t ge_cek_hemat(int cara);
#endif
