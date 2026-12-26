# Arsip bug: penyebab dan solusi

Status: **selesai** (ada bukti), **selesai, belum diuji di perangkat**, atau **terbuka**.

## Terjemahan Inggris

### Crash "Bad Execution Address" saat buka/keluar submenu Customize
- Status: TERBUKA. Perbaikan di bawah mengatasi crash menu, tetapi penyisiran New Game
  menemukan game macet saat Battle Start walau memakai ISO asli. Dimatikan di build
  Switch; jangan pakai cheat atau --eboot sebelum diperbaiki.
- Penyebab: tiap kotak teks dibuat (fungsi `08939744`, parameter `a1`) berkapasitas
  5 atau 80 huruf, pas untuk teks Jepang. Teks Inggris lebih panjang meluber dari
  buffer vertex (64 byte per huruf) dan menimpa objek heap sebelahnya; panggilan
  virtual berikutnya lompat ke alamat tak sah.
- Solusi: instruksi `08939768` `andi s1,a1,0xFF` (30B100FF) menjadi
  `ori s1,a1,0x80` (34B10080).
  - Switch: `switch/cheat_patches.cmake` (`fix_text_capacity`).
  - ISO: `tools/terjemah.py --eboot EBOOT.elf`.
  - PPSSPP: cheat `_L 0x20139768 0x34B10080`.
- Cara melacak: `break unknown_call` di gdb, lalu periksa tautan antar blok heap
  (header 32 byte: +0 ukuran, +4 blok berikut, +8 blok sebelum, +26 tanda AA55).
- Dugaan yang terbukti SALAH (jangan diulang): blok teks membesar; kalimat lewat
  254 byte; jumlah baris; kompresi/pengemasan ulang; memori habis (sisa > 2,5 MB).
  Mode `--uji-*` dan `--aman` di terjemah.py dipakai untuk uji ini.

### Deskripsi baris menu terpotong
- Selesai. Penyebab: teks satu baris diberi ganti baris saat diterjemahkan.
  Solusi: baris digabung lagi bila sumbernya satu baris.

### Teks psp.cpk tidak ikut diterjemahkan
- Selesai. Penyebab: hanya arsip `_ins` yang dipindai. Solusi: patch dua arsip.

## Port Switch

### Kana dan tekstur UI hilang
- Selesai. SIGNAL SYNC dianggap akhir daftar GE.

### Menu putih tanpa tekstur
- Selesai. Operand matriks VFPU yang mulai di tengah matriks salah alamat;
  overlay battle diterjemahkan ulang.

### Kotak gelap di belakang garis tepi karakter
- Selesai. Tekstur yang melewati ujung VRAM: baris yang masih ada dipertahankan;
  stencil test PSP diterapkan.

### Cutscene cerita berhenti saat film dilompati
- Selesai. Film yang dilompati kini melaporkan frame dan tanda selesai.

### Suara lama berulang
- Selesai. Suara VAG berakhir di ujung datanya; mode grain/output SAS diterapkan.

### Kilatan biru sebelum video, layar merah setelah battle
- Selesai.

### Game membuat lebih dari 64 pool
- Selesai. Batas FPL dinaikkan.

### Panggilan ke alamat 0
- Terbuka (sementara dicatat lalu dilewati, dengan dump otomatis).

### Freeze (putaran tak berujung di tabel Lua, 0892AA6C)
- Terbuka. macet.bin 2026-12-24 (balik dari battle ke field, ra 0892AA24, tabel
  08F51070, node 092D7F30): banyak objek string di 08F53000-08F53FFF sudah tertimpa
  objek C++ game (vtable 08BBA658 / 08BB9548), jadi hash kuncinya sampah dan pencarian
  rantai tabel berputar. Memori skrip dipakai ulang selagi masih dirujuk; siapa yang
  melepasnya belum diketahui. Langkah berikut: periksa alokator partisi/VPL/FPL di HLE
  terhadap blok yang tumpang tindih.

### Layar gelap sebelum gameplay
- Terbuka. Butuh log dan lama gelap dalam detik.

### Berat di resolusi 3
- Terbuka. Butuh log baris `beban:` dengan cheat mati.

## Hasil pemeriksaan statis seluruh teks ISO (2026-12-23)

Lolos: dekompresi chunk SLZ tipe 2, ukuran ITOC, offset tabel, kode kontrol, jumlah
halaman, maks 112 huruf tampil per pesan (kotak min 133), 115 token (parser 512).
1.240 pesan lewat 80 huruf, jadi perbaikan kapasitas wajib aktif.

### Terjemahan sama untuk teks berbeda (terbuka)
- Penyebab: kunci `sha1` menyamakan semua kanji tanpa furigana menjadi satu tanda.
- Dampak: 15 kunci, sekitar 600 pesan; angka, nomor ronde, dan tanda ya/tidak hilang.
- Solusi: kunci per (file, id) atau tambah sidik bitmap kanji untuk pesan tersebut.

### Enam chunk bertabel glyph lama 271 (terbuka, prioritas rendah)
- psp_ins 12600:2, 49214:14, 52625:2 (terjemahannya salah dekode), 49107:8,
  52630:2, 55946:2. Belum dipastikan dipakai game.

### Belum diterjemahkan
- 43 pesan DMR. Teks guide lapangan dan Seeker board yang masih Jepang belum
  ditemukan sumbernya; chunk SLZ tipe 1/3 (termasuk skrip -ECS) belum bisa dibuka.

### Risiko yang perlu diuji di layar
- Nama item sampai 27 huruf (asli 8-10) bisa tumpang tindih.
- 830 pesan punya baris per halaman lebih banyak dari aslinya.

## Penyisiran menu lapangan (harness PC, perbaikan kapasitas aktif)

Tidak ada crash, heap rusak, atau macet pada: enam entri menu utama, Customize
(part, senjata, core parts, nama, LBX player, attack function, battle items,
maintenance), Party, Records, Settings. Belum diuji: Data Install, menerapkan
warna/part custom, menukar anggota party, sebagian item maintenance, quest Seeker board.

### Teks Inggris terpotong atau tumpang tindih (terbuka)
- Label jenis senjata dan perisai, "Restore Defaults", kontrol gerak di Settings,
  nama part panjang di daftar kaki, judul slot Core Parts, satu judul tag Seeker
  board, dua nama battle item yang menempel pada jumlahnya.
- Solusi: singkatkan terjemahan baris tersebut.

### Masih Jepang
- Pesan Seeker board dan panduan bawah layar lapangan (kalimatnya tidak ada di
  kamus; sumbernya belum dipastikan).
- Layar bantuan SELECT, judul layar, petunjuk tombol (tampaknya gambar).

## Penyisiran judul dan New Game (harness PC)

- Battle tutorial: ISO asli + perbaikan kapasitas macet saat Battle Start; ISO asli tanpa
  perbaikan lolos. Dugaan (belum terbukti): memori habis karena tiap kotak membesar.
- Heap rusak di cutscene: subtitle terjemahan 64 karakter meluber dari kotak berkapasitas
  255 quad x 5 lapis (muat 51 karakter). Perbaikan kapasitas tidak menolong; kalimat
  subtitle cutscene harus dipersingkat.
- Teks: tanda ® tampil sebagai "?", nama "Senshiman/Sensiman" tidak seragam, beberapa
  pemenggalan baris jelek.

## Terjemahan penuh (teks + tekstur)

### Hasil di PPSSPP (laporan pengguna)
New Game sampai battle berjalan normal. Belum diuji: selebihnya, termasuk Customize.

### Macet Battle Start hanya di harness PC
ISO asli lolos, teks cerita (psp_ins) terjemahan macet. Tidak terjadi di PPSSPP, jadi
dianggap masalah harness. Penyelidikan dihentikan. Temuan: bank suara yang tidak diubah
menimpa blok heap yang masih dipakai; dugaan use-after-free lama yang terpicu karena
tata letak memori bergeser (belum terbukti).

### Kapasitas dan lebar kotak teks
- Kapasitas huruf = jumlah quad / jumlah lapis. Bantuan bawah 40, subtitle cutscene 51,
  popup dan dialog 80 atau lebih. Terjemahan dipersingkat agar muat; tanpa patch kode.
- Lebar baris dialog sekitar 310 satuan advance. Lebih dari itu kata terpotong.

### Format yang perlu ditangani
- Seeker board dan panduan lapangan ada di arsip SeekFile, slot 2048 byte.
- Tekstur: AIF di chunk GAMI/RGMI/TDMR, penanda swizzle di offset 0x32 bernilai 1.

### Diperbaiki (pencegahan, bukan penyebab macet yang terbukti)
- Potongan SLZ harus genap (dibaca u16).
- Saat blok teks RMD membesar, field 0x48, 0x4C, 0x68 ikut digeser.

### Masih terbuka
Label bertumpuk atau terpotong, beberapa nama tertukar karena kunci kamus sama,
sekitar 26 pesan bertabel huruf lama belum diterjemahkan.

## Seeker Board rusak memori (diperbaiki)
- Gejala: membuka Seeker Board dengan ISO terjemahan merusak heap lalu crash. ISO asli aman.
- Sebab: kotak nama berkapasitas sekitar 7 huruf dan tag sekitar 10; teks Inggris dari
  berkas data Seeker Board (psp_ins 13010) dan arsip SeekFile meluber.
- Solusi: berkas itu dan teks SeekFile tidak diterjemahkan; gambar di SeekFile tetap diganti.
- Uji harness tanpa patch kode: Timeline, Tag List, Quest List, Customize, Party,
  Maintenance, Records: heap utuh. Battle belum bisa diuji di harness.

## Tekstur yang sebelumnya terlewat
Header menu dan kartu bab ada di dalam SeekFile (SLZ tipe 2). Gambar lain memakai SLZ
tipe 1/3 atau berada di chunk HSEM.

## Panduan lapangan (SeekFile psp_ins 1107)
261 pesan diterjemahkan (maks 44 huruf; asli maks 54). Uji harness dengan semua pesan
diganti yang terpanjang: heap utuh. Teks Seeker Board (1109 dan 13010) tetap asli.

## Crash saat membuka peta kota (ISO terjemahan)
- Gejala: PPSSPP "Invalid Memory Access" begitu peta dibuka; blok heap setelah buffer teks tertimpa.
- Sebab: label tempat di peta hanya muat 16 huruf (termasuk spasi); "Misora Town Station" 19 huruf.
- Solusi: semua label peta di inggris.tsv dibatasi 16 huruf. Peta Misora Town sudah diuji, heap utuh.

## Crash di lapangan: objek pendengar sudah mati (2026-12-24)
- Jejak: 0897400C -> 0897589C, muatan 08975964 dari alamat sampah. Objek 08F58410 sudah
  berisi string skrip, jadi pemiliknya (a0) juga sampah.
- Pengaman: dsw_listener_ok() melewati panggilan itu (baris "lewati:" di log).
- Sebab dasar (siapa melepas objek terlalu cepat) belum diketahui; mungkin sekeluarga
  dengan freeze 0892AA6C.

## Macet di alokator (0897 4C5C) setelah pengaman pertama

- Gejala: MACET, ra 08974C5C. Daftar blok kosong heap (arena 08F49C80) berujung ke alamat di
  luar RAM, sehingga pencarian blok berputar tanpa henti.
- Koreksi: 0897589C adalah free() heap, bukan pelepas pendengar C++.
- Jalur: free() (08973FD0) mencoba kolam blok tetap dulu; bebas ganda ditolak kolam, lalu
  diteruskan ke heap dengan header palsu.
- Perbaikan: dsw_free_ok() hanya meneruskan blok bertanda AA55 yang heapnya cocok.
- Belum diketahui: siapa yang membebaskan dua kali (log "lewati:" kini memuat pemanggilnya).
  Bila blok sudah dipakai ulang sebelum bebas kedua, isinya masih bisa tertimpa.

## Adegan berat turun ke 3 fps (log 2026-12-25)

- Gejala: ~250 unggahan tekstur di SETIAP frame, gambar ~315 ms.
- Sebab (disimpulkan dari log): tempat tekstur hanya 256, adegan butuh lebih, jadi saling
  menggusur; tiap ganti ukuran juga menunggu GPU (idle).
- Perbaikan: 768 tempat + petunjuk letak; gambar lama dibuang setelah fence, tanpa menunggu.

## Lonjakan "unggah" 100-300 ms (log 2026-12-25)

- Gejala: ribuan unggahan per frame padahal "tekstur" (decode) hanya 1 ms, turun sedikit
  demi sedikit tiap frame.
- Sebab: tekstur yang tidak kebagian jatah filter membiarkan gen basi, sehingga tiap gambar
  yang memakainya menghitung sidik seluruh isinya lagi.
- Perbaikan: sidik dihitung sekali per isi; dicoba lagi paling banyak sekali per frame.

## Analog: gerak melingkar tersendat (arah hanya 8)
- Penyebab: `map_stick` di `switch/main.c` sendiri yang membagi stik jadi 8 sektor. Game mendukung 360 derajat.
- Game membuang zona mati 64 satuan **per sumbu** (objek pad 0x08FF42B0, +220).
- Perbaikan: tiap sumbu = 128 ± (64 + |komponen arah| * m); m = 63 lari, 39 jalan.
- Sisa (kode game): arah dekat sumbu masih menempel ke sumbu, sekitar 10 derajat saat lari, 22 saat jalan.
- Diuji di simulasi PC, belum di Switch.

## Optimasi kompilasi (2026-12-25)
- Kode game dan runtime `-O2`; render, ge, render_vk, vfpu, sascore `-O3` (switch/CMakeLists.txt).
- Diuji di PC (boot, muat save, field). Harness harus memasang hook dan cheat_patches, kalau tidak macet di video.
- Sekali dari 14 jalan (runtime semua -O3) ada panggilan ke alamat sampah saat memuat; tidak terulang di 8 jalan
  konfigurasi akhir. Belum diketahui penyebabnya. Bila di Switch muncul crash baru, coba kembali ke -O1.

## Tunggu vblank saat gambar sudah telat
Loop tenggat game (0897B850) menunggu vblank sampai hitungan mencapai target, minimal
satu kali -- juga bila targetnya sudah lewat. Di log Switch "diam" 6-23 ms per gambar
pada battle berat. `psp_vblank_telat` (game/hooks.c) melewati tunggu itu hanya bila
hitungan >= target; thread lain tetap diberi giliran 200 us. Bila muncul gejala suara
putus atau muat data macet saat frame berat, nonaktifkan fungsi itu lebih dulu.

Penggambaran di core lain: game memanggil sceGeDrawSync(0) tepat setelah mengirim
daftar gambar, jadi menjalankan GE di thread lain tidak tumpang tindih dengan logika
game kecuali DrawSync dibuat berbohong (data verteks bisa tertimpa saat dibaca).

## Pemangkasan pemborosan penggambaran (2026-12-26)
- ge_xform.c: titik diproyeksikan sekali; segitiga yang seluruhnya di dalam bidang potong tidak dipotong.
  Diuji: keluaran sama persis (hash) dengan kode lama, jalur ini ~1,9x lebih cepat.
- render_vk.c: scissor, blend constants dan push constants dikirim hanya bila berubah.
  Belum diuji di Switch; bila gambar rusak, periksa bagian ini dulu (g.state_ok).

## Kontrol battle: kamera dan target (2026-12-26)
- Menu battle (vtable 08CB0478) +928: 0 = d-pad kiri/kanan ganti target, 1 = putar kamera;
  d-pad atas membaliknya (kode 08CA8958). Hook di 08CA8868 memilih mode: stik kanan = kamera,
  selain itu target (ZL/ZR). Diuji di simulasi PC, belum di Switch.
- Selama Y ditahan, game hanya melayani L/R dan memaksa mode 0. Hook menyembunyikan bit Y dari
  menu itu saja saat target/kamera dipakai tanpa L/R, sehingga charge tetap jalan (diuji di PC).

## Save di NPC robot macet di "Now Loading" (2026-12-26)
- Sebab: sceKernelVolatileMemTryLock (0xA14F40B2) belum ada. Game meminjam memori volatile
  (0x08400000) untuk layar "Now Loading" saat menyimpan dan mencoba terus sampai berhasil.
  File save sendiri sudah tertulis. Tanda di log: "unimplemented firmware call 0xA14F40B2".
- Perbaikan (misc.c): daftarkan TryLock, PowerLock, PowerUnlock; kembalikan saveName pilihan
  pada mode list. hooks.c: penjaga free() menerima alamat mulai 0x08400000, supaya blok di
  memori volatile tidak dianggap palsu lalu bocor.
- Diuji di simulasi PC (simpan, keluar menu, jalan, muat ulang). Belum di Switch.

## Macet di pertarungan ramai: memori game penuh (2026-12-26)
- Gejala: "MACET ... ra 0893F748"; heap utama sisa ~40 KB. Satu daftar bagian animasi gagal dibuat
  lengkap (tidak melingkar), lalu putaran di 0893FDA0 dkk. berjalan tanpa akhir.
- Kode game menghitung heap = sisa memori - 0x24A730, paling besar 0x1200000 (18 MB). Dengan
  RAM 32 MB hanya dapat 14,9 MB. PSP_RAM_SIZE sekarang 36 MB sehingga heap 18 MB penuh
  (diuji di PC: pertarungan jalan). Belum diuji di Switch.
- Log tiap 5 detik: "memori game: terpakai .. sisa ..". Bila sisa terus turun antar pertarungan,
  ada kebocoran yang harus dicari. dump/macet.bin sekarang 38 MB.

## Penggabungan gambar di Vulkan (2026-12-26)
- render_vk.c: gambar beruntun dengan pipeline, tekstur, scissor, dan konstanta yang sama
  digabung jadi satu vkCmdDraw. Jumlahnya di log: "gambar digabung". Belum diuji di Switch;
  bila gambar rusak atau urutannya salah, periksa flush_draw dulu.

## Macet di lapangan: kotak teks meluber (macet_3, 26 Des)
- Gejala: `MACET ... ra 08942DF0`, daftar objek tampilan berputar pada anggota 0.
- Sebab: kotak berkapasitas 80 huruf diisi 92 huruf (64 byte per huruf), menimpa header heap
  dan objek sesudahnya.
- Perbaikan Switch (switch/cheat_patches.cmake): `fix_text_capacity` aktif lagi (minimal 128) dan
  `fix_text_overflow` membuang huruf yang melewati kapasitas (log: `teks: kotak penuh`).
- Harness PC (ISO di simulasi): battle dari save lolos, heap terpakai ~11 dari 18 MB.
  Battle tutorial New Game, yang dulu macet dengan perbaikan lama (heap masih ~15 MB), belum diuji ulang.

## Subtitle cutscene diperbesar di port Switch (26 Des)
- `fix_subtitle_capacity`: buffer 255 quad menjadi 640 di pengalokasi 089D9988, jadi 128 huruf
  (5 lapis). Log: `teks: kotak subtitle diperbesar`.
- Untuk port Switch, teks tidak perlu dipersingkat demi kapasitas (dialog dan subtitle <= 128 huruf).
  Lebar baris (~310 satuan advance) tetap berlaku. ISO untuk PPSSPP tidak terpengaruh.
- Diuji di harness PC dengan ISO di simulasi (teks Jepang): kotak terbentuk, New Game sampai
  lapangan pertama tanpa heap rusak. Subtitle 64 huruf ISO terjemahan dan battle tutorial belum diuji.
