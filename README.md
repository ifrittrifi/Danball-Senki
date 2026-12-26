# Danball Senki W → Nintendo Switch (eksperimen)

Upaya port homebrew **Danball Senki W** (PSP, NPJH50618, disc 1.02) dengan rekompilasi statis.
**Belum bisa dimainkan dan belum ada `.nro`.**

**Repo ini harus tetap privat.** Folder `generated/` berisi kode hasil terjemahan dari game, jadi
jangan dibagikan atau dijadikan publik (riwayat git juga menyimpannya). File game asli (ISO, EBOOT)
tidak disertakan.

## Status

- 34.831 fungsi diterjemahkan; `tools/seeds.txt` berisi alamat fungsi yang dipanggil lewat pointer.
- Sudah ada: Mutex, LwMutex, FPL, `sceKernelMemset/Memcpy`, `WaitEventFlagCB`.
- Boot di PC: thread, memori, dan display list GE berjalan, lalu game keluar sendiri
  (`libc:_exit: something wrong`). Penyebabnya belum diketahui.
- Belum dikerjakan: data disc, tampilan grafis, audio, input.

## Workflow (manual)

**Actions > build > Run workflow**, lalu unduh artifact `Danball-Senki-nro`. Ini program uji boot, bukan
game yang bisa dimainkan. Di SD card:

    sdmc:/switch/Danball-Senki/Danball-Senki.nro
    sdmc:/switch/Danball-Senki/EBOOT.elf     (EBOOT milikmu yang sudah didekripsi)
    sdmc:/switch/Danball-Senki/Danball-Senki.iso   (ISO milikmu)

Buka hbmenu lewat sebuah game sambil menahan R. Catatan ada di `sdmc:/switch/Danball-Senki/Danball-Senki.log`.

## Renderer

Vulkan (NVK) lewat [MesaBO2-Switch](https://github.com/ifrittrifi/MesaBO2-Switch). Gambar PSP masih
dibuat rasterizer CPU yang sederhana, lalu ditampilkan lewat Vulkan.

- Layar biru tua: game belum memilih framebuffer.
- Layar merah tua: game berhenti (lihat `Danball-Senki.log`).
- Keluar: tekan **+** dan **-** bersamaan.
- Tombol: A = lingkaran, B = silang, X = segitiga, Y = kotak, stik kiri = analog, ZL/ZR = ganti target (juga sambil charge Y; Y+L/R tetap ganti senjata), stik kanan = putar kamera (di battle tanpa d-pad atas).

Status di uji PC: game berjalan terus 60 frame per detik virtual, tetapi layarnya masih hitam.
Belum ada berkas game yang dibuka.

## Build sendiri

Perlu Linux, gcc, cmake, dan python3:

    tools/build_host.sh
    mkdir -p disc_root && out/dswhost /path/EBOOT.elf

`EBOOT.elf` (EBOOT milikmu yang sudah didekripsi, misalnya dengan
[pspdecrypt](https://github.com/John-K/pspdecrypt)) tetap diperlukan saat dijalankan karena data
game dimuat dari situ.

## Kredit dan lisensi

- [psprecomp](https://github.com/sp00nznet/psprecomp) oleh sp00nznet (MIT), versi dari
  [PES6-NX](https://gitlab.com/alexyt2021es/PES6-NX) / PES6ANDROIDPORT (GPL-3.0), ditambah
  perbaikan deteksi impor untuk ELF tanpa section header.
- Repo ini GPL-3.0 (`LICENSE`).

## Pengaturan

`sdmc:/switch/Danball-Senki/config.ini` dibuat otomatis saat pertama dijalankan:

```
resolusi=3
filter_tekstur=2
video=1
penajaman_video=1
vsync=0
```

Angkanya kelipatan resolusi asli PSP: `1` = 480x272, `2` = 960x544, `3` = 1440x816 (bawaan), `4` = 1920x1088. Makin besar makin berat.

Semua piksel selalu digambar GPU lewat Vulkan (tidak bisa diubah; baris `gpu=` di `config.ini` lama diabaikan); CPU mengurus logika game, posisi titik, dan membaca tekstur. Penggambar CPU hanya dipakai otomatis bila GPU gagal dinyalakan.

Nilai di `config.ini` yang sudah ada tidak diubah oleh versi baru; edit sendiri atau hapus berkasnya supaya dibuat ulang.

`profil=1` (bawaan, juga bila barisnya tidak ada) mencatat fungsi yang memakan waktu CPU ke `profil.txt`, diperbarui tiap 30 detik. Baca dengan `python3 -I tools/profil.py profil.txt simbol.txt` memakai `simbol.txt` dari build yang sama (artifact `Danball-Senki-simbol`). `profil=0` mematikan.

`filter_tekstur=1` mematikan filter (paling ringan). Tekstur di atas 256x256 dan yang terus berubah tidak difilter.

`video=1` (bawaan): cutscene diputar, A/B/+ untuk melewati. Memakai FFmpeg (`switch-ffmpeg`, dibangun dengan GPL, jadi NRO-nya berlisensi GPL).

`penajaman_video=1` (bawaan): video diperbesar ke 960x544 lalu garis tepinya dipertegas. `0`: apa adanya. Waktu per frame tercatat di log.


L + R + Minus menyimpan `dump.bin` (isi memori PSP, untuk mencari bug gambar). Berisi data game, jangan dibagikan ke umum.
