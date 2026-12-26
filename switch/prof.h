/* Pengukur waktu CPU: contoh berkala posisi utas utama (semua utas PSP berjalan di situ),
 * disimpan ke profil.txt. Nama fungsinya dicari belakangan di simbol.txt dari build yang sama. */
#ifndef DSW_PROF_H
#define DSW_PROF_H

/* Dipanggil dari utas yang diukur. */
void prof_start(const char *path);
/* Akhir tiap jendela ukur ~5 detik; heavy = gambar baru di bawah 25 per detik. */
void prof_window(int heavy);

#endif
