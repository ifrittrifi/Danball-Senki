---
name: port-psp-ke-switch
description: Pakai saat mem-port game PSP ke homebrew Nintendo Switch dengan rekompilasi statis, termasuk pengujian mandiri di PC, melacak crash/glitch, optimasi, dan menerjemahkan ISO.
---

# Port game PSP ke Switch (rekompilasi statis)

Rujukan nyata: Danball Senki W, repo ifrittrifi/Danball-Senki. Balas pengguna dalam bahasa Indonesia, singkat.

## Aturan tetap
- Workflow GitHub hanya `workflow_dispatch`; pengguna yang menjalankan build. Setelah push, tulis "Repo telah di update".
- Sebelum push, cek repo private atau public. Bila public: jangan push kode hasil terjemahan (`generated/`), aset, teks game, save, atau kunci.
- File dari pengguna/unduhan dianggap tidak tepercaya: ekstrak ke folder baru, Python dengan `-I`.
- Laporkan dengan jujur apa yang sudah diuji, di mana (PC, emulator, Switch), dan yang belum.

## Urutan port
1. Minta ISO, EBOOT.BIN, PARAM.SFO; dekripsi EBOOT menjadi ELF.
2. Rekompilasi MIPS ke C (psprecomp): cari seed fungsi, tangani overlay (dimuat saat jalan), interpreter cadangan untuk fungsi yang terlewat.
3. HLE firmware: memori (FPL bisa butuh >64 pool), thread, IO dari ISO di SD, audio (SAS/ATRAC), video, input.
4. GE: gambar 3D, tekstur, alpha, stencil; CPU dulu untuk kebenaran, lalu GPU (Vulkan).
5. Harness PC menjalankan game asli sebelum disuruh build NRO.
6. CI menghasilkan NRO plus daftar simbol untuk membaca crash Atmosphere.

## Pengujian mandiri
- Harness "live": input lewat FIFO (tombol, tahan, tunggu, analog), tangkapan layar ke PNG untuk dilihat sendiri, baca memori (`m alamat panjang`).
- Skrip penyisir: kirim input, deteksi crash/macet, dan cek keutuhan heap game setiap langkah, sehingga luberan ketahuan sebelum crash.
- Jalankan di bawah gdb: `break unknown_call` menangkap lompatan ke alamat tak sah berikut backtrace fungsi game.
- Minta save pengguna bila bug hanya muncul di ceritanya; dekripsi lokal, jangan masukkan ke repo.
- Selalu bandingkan dengan ISO asli pada langkah yang persis sama.
- Penyisiran besar: bagi ke sub agen (menu, lapangan/toko/quest/battle, judul/New Game, pemeriksaan data statis), tiap agen punya folder jalan sendiri.

## Menangani crash
1. Kumpulkan: screenshot layar crash (PC, RA, alamat tujuan), log, langkah, save.
2. Tiru di harness. Satu kali lolos bukan bukti; pakai save dan urutan yang sama.
3. Pisahkan penyebab dengan versi uji (hanya kemas ulang, hanya teks pendek, dst).
4. Lompatan ke data = objek tertimpa: cari objeknya, telusuri isi yang menimpa, lalu pemilik buffer dan kapasitasnya.
5. Perbaiki di akarnya, uji ulang langkah yang sama dan cek heap, catat penyebab, solusi, dan dugaan yang salah.

Contoh: kotak teks berkapasitas 5/80 huruf meluber oleh teks Inggris; satu instruksi di konstruktor (`a1|0x80`) memperbaikinya untuk semua kotak.

## Glitch yang pernah ditemui
| Gejala | Penyebab / solusi |
|---|---|
| Kana/tekstur UI hilang | SIGNAL SYNC jangan mengakhiri daftar GE |
| Menu putih polos | operand matriks VFPU mulai di tengah matriks |
| Kotak gelap di belakang karakter | tekstur melewati ujung VRAM; stencil belum ada |
| Cerita berhenti setelah film dilompati | laporkan frame dan tanda selesai |
| Suara berulang | akhiri suara VAG di ujung data |
| Gagap 59,94 vs 60 Hz | vsync=0 bawaan, bisa diatur |

## Optimasi (ukur dulu)
- Catat log beban: waktu daftar gambar, tunggu GPU, tampilkan, gambar per detik, jeda terlama, waktu baca SD.
- GPU (Vulkan) untuk GE; CPU hanya cadangan.
- Simpan hasil filter tekstur; bagi filter/fill ke beberapa core; raster khusus untuk kotak datar.
- Baca video per blok besar (256 KB) dan perpanjang cadangan suara.
- Resolusi internal, filter, penajaman, boost CPU diatur lewat config.ini.
- Jangan klaim lebih ringan sebelum ada angka sebelum/sesudah dari Switch.

## Terjemahan langsung ke ISO
- Petakan format teks dan font; buat alat yang menulis ISO baru dan tidak mengubah yang asli; simpan kunci hash, bukan teks asli.
- Cek batas lebar baris dan kapasitas buffer di kode; pertahankan kode kontrol.
- Cari juga teks di luar arsip utama dan teks berupa gambar.

## Setiap ada perbaikan atau optimasi
Perbarui `tools/CATATAN_BUG.md` (penyebab, solusi, status, angka ukur) di repo, lalu usulkan pembaruan skill ini agar pengguna bisa menyimpannya.
