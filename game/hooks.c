/* Pengganti fungsi game (lihat tools/hooks.txt). Tidak berisi kode game. */
#include "psprecomp/cpu.h"
#include "psprecomp/mem.h"

#include <stdio.h>
#include <time.h>

/* Pemutar video pembuka/demo. Belum ada decoder PMF (H.264 + ATRAC3+), dan
 * kalau pemutar ini gagal, title mencoba lagi terus-menerus. Jadi laporkan
 * "berhasil" dengan status berhenti (0x20): game menganggap videonya sudah
 * selesai dan lanjut ke layar berikutnya. */
void (*dsw_play_movie)(void);      /* pemutar, dipasang switch/main.c */

static void movie_skip(void) {
    if (dsw_play_movie) dsw_play_movie();      /* lalu status di bawah: "sudah selesai" */
    uint32_t movie = psp_cpu.r[PSP_REG_A0];
    psp_write32(movie + 1104, 0x20);
    /* Adegan cerita di lapangan menunggu frame berjalan > 0 (088B877C), lalu
     * tanda "tamat" ini (0881A688). */
    psp_write32(movie + 1112, 1);
    psp_write8(movie + 1268, (uint8_t)(psp_read8(movie + 1268) | 2));
    psp_cpu.r[PSP_REG_V0] = 1;
}

void (*psp_hook_movie_play)(void) = movie_skip;

/* 0897589C(a0 = heap, a1 = header blok) adalah free() milik game, bukan pelepas pendengar.
 * Penunjuk dari kolam blok 32 byte yang dibebaskan dua kali ditolak kolamnya lalu jatuh ke
 * sini; "header"-nya adalah isi blok tetangga, dan kalau byte +25 kebetulan bukan nol, blok
 * palsu itu masuk daftar kosong heap (crash/macet belakangan). Blok heap asli selalu
 * bertanda AA55 di +26 dan menyimpan alamat heapnya di +20; selain itu jangan disentuh. */
/* Mulai 0x08400000: memori volatile dipinjam game sekitar penyimpanan. */
static int in_ram(uint32_t a) { return a >= 0x08400000u && a < PSP_RAM_BASE + PSP_RAM_SIZE && !(a & 3u); }

int dsw_free_ok(void) {
    const uint32_t heap = psp_cpu.r[PSP_REG_A0], node = psp_cpu.r[PSP_REG_A0 + 1];
    if (in_ram(heap) && in_ram(node) && psp_read16(node + 26) == 0xAA55u &&
        psp_read32(node + 20) == heap) {
        const uint32_t obj = psp_read32(node + 28);
        if (!obj || in_ram(obj)) return 1;
    }
    static int logged;
    if (logged < 32) {
        logged++;
        const uint32_t sp = psp_cpu.r[29];
        const int via_free = psp_cpu.r[31] == 0x0897400Cu && in_ram(sp);
        /* dua pemanggil di atas free(), untuk mencari siapa yang membebaskan dua kali */
        fprintf(stderr, "lewati: free palsu (ptr %08X heap %08X ra %08X dari %08X %08X)\n",
                node + 32, heap, psp_cpu.r[31], via_free ? psp_read32(sp + 4) : 0u,
                via_free ? psp_read32(sp + 16) : 0u);
    }
    return 0;
}

/* Penulis huruf (0893CE98, 0893D02C): a0 = buffer {+4 kapasitas, +6 isi}, a1 = tujuan.
 * Tiap huruf 64 byte; game tidak memeriksa kapasitas. */
int dsw_text_room(void) {
    const uint32_t box = psp_cpu.r[PSP_REG_A0];
    if (!in_ram(box) || psp_read16(box + 6) < psp_read16(box + 4)) return 1;
    psp_cpu.r[PSP_REG_V0] = psp_cpu.r[PSP_REG_A0 + 1];
    static int logged;
    if (logged < 8) {
        logged++;
        fprintf(stderr, "teks: kotak penuh (%u huruf), sisa huruf tidak digambar\n", (unsigned)psp_read16(box + 4));
    }
    return 0;
}

/* Jumlah quad yang diminta dari pengalokasi buffer (089D9988). Hanya kotak subtitle
 * cutscene yang meminta 255. */
uint32_t dsw_quad_cap(uint32_t n) {
    if ((n & 0xFFFFu) != 255u) return n;
    static int logged;
    if (!logged++) fprintf(stderr, "teks: kotak subtitle diperbesar (255 -> 640 quad)\n");
    return 640u;
}

/* Loop tenggat di 0897B850: menunggu vblank sampai hitungan mencapai target (s5), dan
 * selalu minimal satu kali -- juga saat gambar sudah telat, sehingga sampai 16,7 ms
 * terbuang tiap gambar di battle berat. Hitungan >= target = telat. Pada tunggu
 * terakhir yang normal hitungan masih target-1, jadi batas 30 fps tidak berubah. */
int psp_vblank_telat(void) {
    if (psp_cpu.r[31] != 0x0897B874u) return 0;
    const uint32_t hitungan = psp_read32(psp_cpu.r[20] - 20812u);
    return (int32_t)(hitungan - psp_cpu.r[21]) >= 0;
}

/* Saklar cheat (cheat.ini). Dipakai baris yang disisipkan switch/cheat_patches.cmake
 * ke salinan hasil terjemahan overlay battle. */
int dsw_cheat_lp, dsw_cheat_bp, dsw_cheat_tension, dsw_cheat_ammo, dsw_cheat_skill,
    dsw_cheat_regen_ammo, dsw_cheat_cooldown, dsw_cheat_exp;

static uint64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u;
}

/* Tambah `rate` persen dari nilai di `max` ke nilai di `cur` tiap satu detik, tidak
 * melebihi nilai di `max`.
 * Dipanggil dari kode HUD battle tiap kali digambar. Jeda panjang (battle baru,
 * dialog) memulai hitungan dari awal. Yang sudah habis (<= 0) tidak dihidupkan lagi. */
void dsw_regen(uint32_t cur, uint32_t max, int rate) {
    static struct { uint32_t addr; uint64_t tick, seen; } slot[8];
    static unsigned next;
    const uint64_t now = now_ms();
    unsigned i = 0;
    while (i < 8 && slot[i].addr != cur) i++;
    if (i == 8 || now - slot[i].seen > 500) {
        if (i == 8) i = next++ % 8;
        slot[i].addr = cur;
        slot[i].tick = slot[i].seen = now;
        return;
    }
    slot[i].seen = now;
    if (now - slot[i].tick < 1000) return;
    slot[i].tick += 1000;
    /* max = 0: C Gauge (jurus), maksimumnya di tabel konstanta game, bukan di unit. */
    const float v = psp_read_f32(cur);
    const float m = max ? psp_read_f32(max) : (float)(int16_t)psp_read16(psp_read32(0x08C38D58u) + 20);
    const float add = m * (float)rate / 100.0f;
    if ((max ? v > 0.0f : v >= 0.0f) && v < m)   /* gauge kosong tetap diisi */ psp_write_f32(cur, v + add < m ? v + add : m);
}

/* Mode d-pad kiri/kanan di battle (menu +928): 0 = ganti target, 1 = putar kamera.
 * Aslinya dibalik dengan d-pad atas; di port dipilih otomatis oleh tombol yang dipakai.
 * dsw_cam_mode: 0 = biarkan game, 1 = ganti target (ZL/ZR), 2 = kamera (stik kanan). */
int dsw_cam_mode;
/* Selama Y (bit 0x8000) ditahan, game hanya melayani L/R dan memaksa mode 0. Kalau yang
 * dipakai target atau kamera (tanpa L/R), bit Y disembunyikan dari menu ini saja supaya
 * d-pad tetap diproses; charge di unit tidak terganggu. 932 bit 0 tetap dinyalakan. */
uint32_t dsw_cam_apply(uint32_t menu, uint32_t pressed, uint32_t held) {
    psp_write32(menu + 928, dsw_cam_mode == 2);
    if ((held & 0x8000u) && !(pressed & 0x300u) && ((pressed & 0xCu) || dsw_cam_mode == 2)) {
        psp_write8(menu + 932, (uint8_t)(psp_read8(menu + 932) | 1u));
        held &= ~0x8000u;
    }
    return held;
}

/* exp_multiplier: EXP yang baru didapat dikali; batasnya EXP maksimum game. */
uint32_t dsw_exp_kali(uint32_t gain) {
    if ((int32_t)gain <= 0 || dsw_cheat_exp < 2) return gain;
    const uint64_t v = (uint64_t)gain * (uint32_t)dsw_cheat_exp;
    return v > 9999999u ? 9999999u : (uint32_t)v;
}

/* Unit yang sedang ditampilkan HUD (dikendalikan pemain). */
uint32_t dsw_hud_unit;

/* Regen ammo: tiap detik peluru terpakai berkurang rate% dari isi magasin (minimal 1).
 * Peluru terpakai ada di unit + 936 + slot*8 + 6. Dipanggil saat game menghitung sisa
 * peluru; hanya unit pemain. */
void dsw_regen_ammo(uint32_t unit, uint32_t slot, int mag, int rate) {
    static struct { uint32_t addr; uint64_t tick, seen; } st[4];
    static unsigned next;
    if (unit != dsw_hud_unit || slot > 3 || mag <= 0) return;
    const uint32_t addr = unit + 936 + slot * 8 + 6;
    const uint64_t now = now_ms();
    unsigned i = 0;
    while (i < 4 && st[i].addr != addr) i++;
    if (i == 4 || now - st[i].seen > 2000) {
        if (i == 4) i = next++ % 4;
        st[i].addr = addr;
        st[i].tick = st[i].seen = now;
        return;
    }
    st[i].seen = now;
    if (now - st[i].tick < 1000) return;
    st[i].tick = now;
    const int used = (int16_t)psp_read16(addr);
    const int add = (mag * rate + 99) / 100;
    if (used > 0) psp_write16(addr, (uint16_t)(used > add ? used - add : 0));
}
