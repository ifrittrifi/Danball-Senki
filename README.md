# Danball Senki W → Nintendo Switch (eksperimen)

Upaya port homebrew **Danball Senki W** (PSP, NPJH50618, disc 1.02) dengan rekompilasi statis.
**Belum bisa dimainkan dan belum ada `.nro`.**

**Repo ini harus tetap privat.** Folder `generated/` berisi kode hasil terjemahan dari game, jadi
jangan dibagikan atau dijadikan publik (riwayat git juga menyimpannya). File game asli (ISO, EBOOT)
tidak disertakan.

## Status

- EBOOT (modul `Aska`) didekripsi; 34.759 fungsi diterjemahkan ke C dan terkompilasi di Linux.
- 249 panggilan sistem dipakai game (294 di tabel impor); 301 instruksi VFPU masih trap.
- Boot: `module_start` jalan, lalu crash (lompat ke alamat 0). Dugaan: FPL, Mutex, LwMutex,
  dan `sceKernelMemset` belum diimplementasikan.
- Belum dikerjakan: data disc, grafis, audio, backend Switch.

## Workflow (manual)

**Actions > build > Run workflow**, lalu unduh artifact `dsw-test-nro`. Ini program uji boot, bukan
game yang bisa dimainkan. Di SD card:

    sdmc:/switch/dsw/dsw-test.nro
    sdmc:/switch/dsw/EBOOT.elf     (EBOOT milikmu yang sudah didekripsi)

Buka hbmenu lewat sebuah game sambil menahan R. Catatan ada di `sdmc:/switch/dsw/dsw.log`.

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
