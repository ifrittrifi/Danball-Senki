# Catatan progres (per 2026-12-23)

Optimasi dan bug dijeda dulu; pekerjaan berikutnya: terjemahan Inggris
(lihat `CATATAN_HURUF.md`).

## Sudah dikerjakan
- Simpanan hasil filter tekstur; filter dibagi ke 3 core (belum diuji di Switch).
- Cheat di `cheat.ini`: `money`, `all_parts_in_inventory`, `unlock_all_skills`,
  `unlock_all_partners`, `regen_health`, `regen_battery`, `unlimited_tension`,
  `unlimited_ammo`. Empat cheat pertama diuji di PC; cheat battle belum diuji.
- Kilatan biru sebelum video dan layar merah setelah battle: teratasi.

## Belum selesai
- Berat di resolusi 3: butuh log dari build terbaru (baris `beban:`), cheat mati.
- Freeze (putaran tak berujung di tabel Lua, 0892AA6C): sebab belum diketahui;
  butuh `macet.bin` + log.
- Layar gelap sebelum gameplay: butuh log + lama gelap dalam detik.
- Cheat battle, pemakaian jurus saat battle, cheat regen bar, kamera bebas.
- Unlock part di save 100%: sebagian model LBX tidak muat di inventori.

## Pengukur CPU (profil.txt)
switch/prof.c mengambil contoh posisi utas utama sekitar 300x per detik. Kolom `berat` hanya berisi
jendela ~5 detik dengan gambar baru di bawah 25 per detik. Butuh profil.txt + simbol.txt dari build
yang sama. Logika catat dan tools/profil.py sudah diuji di PC dengan libnx tiruan; bagian libnx belum
pernah jalan di Switch.

## Muat tekstur (2026-12-26)
Jeda saat ganti adegan (baris `lambat:` dengan `tekstur` 70-126 ms) ditekan: decode format 4/8/32 bit
dikerjakan per potongan 16 byte, sidik isi memakai empat jalur, pembesaran polos menyalin per baris.
Hasil decode sama persis dengan yang lama (diuji 1620 kombinasi di PC). Belum diukur di Switch.
Yang paling berat di battle masih logika game (`lain`): butuh profil.txt + simbol.txt.

## Profil battle (2026-12-26, profil.txt dari build 09:25)
Sampel utas utama pada jendela berat: pemrosesan titik (ge_draw_prim) 14%, tidur menunggu waktu 13%,
emulasi VFPU sekitar 11%, muat tekstur 3%. Jalur operand VFPU tanpa prefix sekarang di-inline
(hasil sama persis dengan yang lama untuk 2 juta operasi acak di PC). Belum diukur di Switch.
Langkah besar yang tersisa: memindahkan pengolahan daftar gambar ke core lain (berisiko, belum dikerjakan).

## Pengolahan titik dirampingkan (2026-12-27, ge_xform.c)
Keadaan yang tetap dalam satu perintah gambar dihitung sekali; normal dilewati bila tidak dipakai;
segitiga belakang dibuang sebelum disalin; titik berindeks dipakai ulang. Keluaran sama dengan yang
lama pada 20.000 perintah acak di PC (nilai NaN dianggap setara). Belum diukur di Switch.
Profil 16:45 (CPU di-overclock pengguna) dibaca tanpa simbol.txt build itu: pemetaan dengan
pergeseran alamat dari simbol lama, jadi angka bagian render/VFPU hanya perkiraan.

## Rencana menggambar di core lain (2026-12-27)
Log HLE uji PC (layar awal): tiap frame sceGeListEnQueue, lalu langsung sceGeDrawSync. Memindah
penggambaran ke core lain dan tetap menunggu di DrawSync hampir tidak menghemat apa pun. Hemat hanya
ada bila DrawSync tidak menunggu (ditunggu saat daftar berikutnya), dan itu aman hanya bila game
tidak menimpa data gambar di antaranya. Pengecek aktif secara bawaan, matikan dengan `cek_paralel=0` (hle/ge_cek.c), hasil
di log baris "paralel:". Keputusan menunggu log dari battle di Switch.
Hasil cek 2026-12-27 (battle di Switch): hanya data titik yang ditimpa (sampai 150/150 frame);
daftar, indeks, tekstur, palet tetap. Cara tunda wajib menyalin titik. Pengecek timpa diganti
pengukur perkiraan hemat (simulasi dua cara: aman dan tunda).
Yang juga harus aman sebelum pemisahan: callback GE dikirim dari utas utama, render_vk hanya dipakai
satu utas pada satu waktu (display, block transfer, pool filter tekstur).

Tambahan ukur (2026-12-27): baris log "olah:" (statistik titik, waktu olah vs serahkan ke GPU) dan
baris "lr" di profil.txt (pemanggil panggilan sistem). Baca dengan simbol.txt dari build yang sama.

## Menggambar di core lain (config `paralel`, bawaan 1)

- Semua pengolahan daftar gambar dikerjakan thread di core 1 (`hle/ge_kerja.c`, `hle/ge.c`).
  Game menunggu di DrawSync/ListSync dan saat mengirim daftar baru, sama seperti urutan di PSP.
- Callback GE ditampung dan diteruskan oleh thread game. Sebelum menampilkan, video, atau dump,
  penggambar ditunggu dulu.
- Kembali ke cara lama: `paralel=0` di config.ini. Source sebelum perubahan: commit `b5089d2`
  (atau `git revert` commit yang menambahkan bagian ini).
- Log: "game menunggu penggambar X ms". profil.txt hanya mencuplik thread game, jadi waktu
  menggambar tidak lagi muncul di sana.
- Uji PC: `DSW_PARALEL=1` (dan `DSW_GE_LAMBAT=us` untuk memancing masalah urutan). Layar identik
  dengan cara lama pada dua pertarungan 3 lawan 3 dan menu, termasuk lewat Vulkan.
  Belum diuji di Switch.

### Jeda berkala di battle (log pertama dengan paralel=1)

- Battle berat: 28,2 gambar baru/detik (median), sebelumnya 18,7. Game hampir tidak menunggu penggambar.
- Sekali per jendela log (~5 detik) ada satu frame ~83-90 ms. Dugaan: laporan ditulis ke SD
  dari thread game. Sekarang stderr ditampung dan ditulis thread di core 2 tiap 0,5 detik;
  pelacak crash memanggil fflush. Belum diverifikasi di Switch.
