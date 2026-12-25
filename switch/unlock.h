/* Cheat all_parts_in_inventory: beri semua part LBX, senjata, dan part inti. */
#ifndef DSW_UNLOCK_H
#define DSW_UNLOCK_H
/* Aman dipanggil berulang (yang sudah dimiliki tidak ditambah lagi).
 * Mengembalikan jumlah yang baru ditambahkan, 0 bila data game belum siap. */
int dsw_unlock_parts(void);
int dsw_unlock_shop(void);      /* semua barang dibuka di toko */
/* 25 partner mempelajari semua jurus spesial (必殺ファンクション). Mengembalikan jumlah karakter yang berubah. */
int dsw_unlock_skills(void);
/* 25 karakter partner masuk daftar party beserta LBX-nya. */
int dsw_unlock_partners(void);
/* Penguasaan 7 jenis senjata milik 25 partner dijadikan maksimum. Mengembalikan jumlah yang naik. */
int dsw_max_mastery(void);
/* Core box semua LBX yang dimiliki dijadikan ukuran L. Mengembalikan jumlah LBX yang berubah. */
int dsw_unlock_core_slots(void);
#endif
