# Danball Senki W → Nintendo Switch (eksperimen)

Upaya port homebrew **Danball Senki W** (PSP, NPJH50618, disc 1.02) dengan rekompilasi statis.
**Belum bisa dimainkan dan belum ada `.nro`.**

Repo ini tidak berisi file, data, atau kode game. Kamu harus memakai salinan milikmu sendiri.

## Status

- EBOOT (modul `Aska`) didekripsi; 34.759 fungsi diterjemahkan ke C dan terkompilasi di Linux.
- 249 panggilan sistem dipakai game (294 di tabel impor); 301 instruksi VFPU masih trap.
- Boot: `module_start` jalan, lalu crash (lompat ke alamat 0). Dugaan: FPL, Mutex, LwMutex,
  dan `sceKernelMemset` belum diimplementasikan.
- Belum dikerjakan: data disc, grafis, audio, backend Switch.

## Workflow

- **linux**: build recompiler, jalankan tes.
- **switch**: cek bahwa runtime bisa dikompilasi dengan devkitA64.

Workflow sengaja tidak membangun gamenya: hasil build mengandung kode game, dan artifact di repo
publik bisa diunduh orang lain.

## Build lokal

Perlu Linux, gcc, cmake, python3, dan `EBOOT.BIN` milikmu yang sudah didekripsi
(misalnya dengan [pspdecrypt](https://github.com/John-K/pspdecrypt)):

    tools/build_host.sh /path/EBOOT.elf
    mkdir -p disc_root && out/dswhost /path/EBOOT.elf

## Kredit dan lisensi

- [psprecomp](https://github.com/sp00nznet/psprecomp) oleh sp00nznet (MIT), versi dari
  [PES6-NX](https://gitlab.com/alexyt2021es/PES6-NX) / PES6ANDROIDPORT (GPL-3.0), ditambah
  perbaikan deteksi impor untuk ELF tanpa section header.
- Repo ini GPL-3.0 (`LICENSE`).
