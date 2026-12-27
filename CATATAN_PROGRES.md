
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
