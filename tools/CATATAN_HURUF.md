# Catatan huruf (bahan terjemahan Jepang -> Inggris)

Alat: `lihat_huruf.py` (lihat contoh di bagian atas berkasnya).

Temuan sejauh ini:

- Huruf dan teks disimpan sebagai tekstur T4 (4 bit per piksel).
- Sebagian teks, misalnya dialog peringatan save data, adalah **gambar jadi**
  di dalam aset `FAI ` yang dikompres SLZ. Teks seperti ini harus digambar
  ulang saat diterjemahkan; mengganti string saja tidak cukup.
- Contoh gambar jadi: lebar 1024, tersusun swizzle, data mulai di byte 0x620
  setelah dibuka dari SLZ.
- Halaman huruf kanji diunggah per layar ke VRAM; atlas awal (hiragana,
  katakana, latin, simbol) lebarnya 256.
- Jangan simpan gambar atau data hasil ekstrak game di repo ini.
