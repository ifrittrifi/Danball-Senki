# Rencana cheat

Daftar yang diminta:

| Cheat | Jenis | Catatan |
|---|---|---|
| Uang maksimal | data | Kode CWCheat publik ada untuk v1.00/1.01/2.02; alamat harus dicocokkan dengan EBOOT v1.02 |
| Buka semua part | data | Perlu daftar inventaris; kode publik ada untuk sebagian |
| Tension tak terbatas | kode overlay battle | Kode publik "テンション減らない" |
| Regen LP | data per frame | Cari struktur unit pemain di memori battle |
| Regen BP | data per frame | Sama seperti LP |
| Regen bar di samping LP/BP | data per frame | Nama bar belum diketahui (mungkin tension atau charge); perlu screenshot |
| Ammo tak terbatas | kode overlay battle | Kode publik "弾減らない" |

## Cara penerapan

- Kode CWCheat tipe tulis data bisa dijalankan tiap vblank dari `switch/main.c`.
- Kode yang menambal instruksi MIPS **tidak berpengaruh** di rekompilasi statis: fungsinya
  sudah menjadi C. Harus dibuat hook (`tools/hooks.txt`, `game/hooks.c`) atau diganti
  dengan penulisan data per frame.
- Alamat bergeser antar versi game, jadi tiap kode diperiksa dulu terhadap isi memori.
- Menu/opsi: `cheat.ini` di folder game, semua mati secara bawaan.

## Yang dibutuhkan

- `dump1.bin` dan `dump2.bin` saat battle (L + R + Minus), sebelum dan sesudah LP/BP berkurang.
- Screenshot HUD battle yang menunjukkan bar yang dimaksud, dan angka uang saat itu.

## Regen health dan baterai

`regen_health` / `regen_battery` di cheat.ini = persen dari nilai maksimum per detik (0-100, 0 = mati).
