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
