/* Cheat unlock_all_parts: beri semua part LBX, senjata, dan part inti. */
#ifndef DSW_UNLOCK_H
#define DSW_UNLOCK_H
/* Aman dipanggil berulang (yang sudah dimiliki tidak ditambah lagi).
 * Mengembalikan jumlah yang baru ditambahkan, 0 bila data game belum siap. */
int dsw_unlock_parts(void);
#endif
