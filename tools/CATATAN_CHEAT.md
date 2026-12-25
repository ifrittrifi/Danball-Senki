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

## Regen jurus (`regen_skill`)
C Gauge = float di unit +920 (1000 per bar), maksimum = s16 di *(0x08C38D58)+20; biaya
jurus = bit 0-2 byte +18 tabel jurus. `regen_skill` = persen dari maksimum per detik (0-100, 0 = mati), dihitung saat HUD pemain
digambar (08D56984), sama seperti regen_health; gauge kosong tetap diisi.
Terbukti di battle pada simulasi PC (regen_skill=5: 4000, 4250, 4500, lalu mentok 5000).

## Regen ammo (`regen_ammo`)
Slot senjata 8 byte mulai unit+936, slot aktif di unit+520, peluru terpakai = s16 +6. Isi magasin
tidak disimpan di unit: 08CF0198 menghitungnya (tabel senjata + bonus unit+1040), jadi regen
disisipkan di 08CF0260 (s1 = unit, s0 = slot, s2 = magasin), hanya untuk unit HUD pemain.
Persen dari magasin per detik, minimal 1 peluru. Diuji di PC: terpakai 1 kembali 0.
Ganti senjata di battle: tombol bawah (D-pad); tembak: kotak.

## Regen cooldown jurus (`regen_cooldown`)
Bar isi ulang di bawah ikon R = float objek menu jurus +712 (hitung mundur, 60 per detik, bar penuh
1200; jurus yang diuji mulai dari 660). Dikurangi di 08CA105C; disisipi di 08CA10A4 (f12 = pengurangan
frame ini). Persen = bagian bar penuh yang ditambahkan tiap detik di atas pemulihan asli:
5 = dua kali lebih cepat, 100 = sekitar 1 detik. Diuji di PC (10: 180 per detik, asli 60).
Memakai jurus di simulasi: pedang, dekati musuh yang dikunci sampai tanda larangan merah hilang,
tekan R lalu tombol muka. Kode 3 dari 08CA51B0 = C Gauge kurang, 2 = senjata tidak cocok.

## `money`, `exp_multiplier`, `max_all_weapon_mastery`, `unlock_all_slot_core`
- money: angka = uang ditahan sebesar itu; `false` = mati.
- exp_multiplier: EXP karakter (08834E64) dan EXP senjata (08835030) di EBOOT utama dikali angka
  (pola yang sama dengan kode CWCheat publik v1.01). Belum diuji lewat kemenangan battle.
- max_all_weapon_mastery: rekaman karakter +12+8*jenis (u32 exp, +4 s16 level), 7 jenis, maks 25;
  jurus dari level ikut dipelajari. Diuji di PC (level 25 di memori).
- unlock_all_slot_core: rekaman LBX +1 bit 3-4 = ukuran core box (3 = L). Diuji di PC: layar Core
  Custom menampilkan L, slot 50 menjadi 78. Hanya LBX yang sudah dimiliki.

## Toko (`unlock_all_in_shop`) dan urutan part (`all_parts_in_inventory`)
Toko: 0x170A pasangan {0, penanda} mulai state+0x19E32; di save uji 645 sudah terbuka.
Belum dilihat di layar toko.

Belum: memasukkan part ber-stat tertinggi lebih dulu (inventaris 255 per jenis). Nilai
LP/DF tidak ada langsung di tabel master 44 byte; sumbernya belum ditemukan. Sampel
kepala dari layar customize (save uji): Joker LP138 DF28, G-Rex 159/22, XF-05 92/13,
ZX3 109/18.
