#include "ge_cek.h"

#include <stdio.h>
#include <string.h>

#define LAPOR 150                    /* daftar per baris laporan */

int psp_ge_cek;

/* "Jam game" = jam nyata dikurangi waktu menggambar (yang akan pindah ke core lain) ditambah
 * waktu menunggu yang tersisa. selesai = kapan core lain rampung menurut jam itu. */
static struct { uint64_t selesai, tunggu; } g_cara[2];
static uint64_t g_gambar;            /* total waktu menggambar sejak mulai */
static uint64_t g_awal_gambar, g_awal_tunggu[2];
static unsigned g_daftar, g_potong, g_sync;

static struct { uint64_t titik, idx, tulang, cahaya, datar, perintah, kecil, ns, ns_gpu; } g_prim;

void ge_cek_prim(uint32_t vt, int cahaya, unsigned n, uint64_t ns, uint64_t ns_gpu) {
    const int datar = (vt >> 23) & 1;
    g_prim.titik += n;
    if ((vt >> 11) & 3) g_prim.idx += n;
    if (datar) g_prim.datar += n;
    else {
        if ((vt >> 9) & 3) g_prim.tulang += n;
        if (cahaya) g_prim.cahaya += n;
    }
    g_prim.perintah++;
    if (n <= 6) g_prim.kecil++;
    g_prim.ns += ns;
    g_prim.ns_gpu += ns_gpu;
}

static void lapor_prim(unsigned daftar) {
    const double t = g_prim.titik ? (double)g_prim.titik : 1, p = g_prim.perintah ? (double)g_prim.perintah : 1;
    fprintf(stderr, "olah: %.0f titik per daftar (berindeks %.0f%%, bertulang %.0f%%, bercahaya %.0f%%, 2D %.0f%%), "
            "%.0f perintah gambar (kecil %.0f%%); olah titik %.1f ms, serahkan ke GPU %.1f ms\n",
            t / daftar, 100 * g_prim.idx / t, 100 * g_prim.tulang / t, 100 * g_prim.cahaya / t, 100 * g_prim.datar / t,
            p / daftar, 100 * g_prim.kecil / p,
            (double)(g_prim.ns - g_prim.ns_gpu) / daftar / 1e6, (double)g_prim.ns_gpu / daftar / 1e6);
    memset(&g_prim, 0, sizeof g_prim);
}

static uint64_t jam(int c, uint64_t kini) { return kini - g_gambar + g_cara[c].tunggu; }

void ge_cek_jalan(uint64_t mulai, uint64_t selesai) {
    const uint64_t lama = selesai - mulai;
    for (int c = 0; c < 2; c++) {
        const uint64_t lepas = jam(c, mulai);      /* saat game menyerahkan potongan ini */
        g_cara[c].selesai = (g_cara[c].selesai > lepas ? g_cara[c].selesai : lepas) + lama;
    }
    g_gambar += lama;
    g_potong++;
}

static void samakan(int c, uint64_t kini) {        /* game menunggu core lain di sini */
    const uint64_t j = jam(c, kini);
    if (g_cara[c].selesai > j) g_cara[c].tunggu += g_cara[c].selesai - j;
}

void ge_cek_tunggu(uint64_t kini) {
    samakan(0, kini);
    g_sync++;
}

uint64_t ge_cek_hemat(int c) {
    const uint64_t gambar = g_gambar - g_awal_gambar, tunggu = g_cara[c].tunggu - g_awal_tunggu[c];
    return gambar > tunggu ? gambar - tunggu : 0;
}

void ge_cek_kirim(uint64_t kini) {
    samakan(1, kini);
    if (g_daftar == LAPOR) {
        fprintf(stderr, "paralel: %u daftar, gambar %.1f ms per daftar (%.1f potongan, %.1f kali ditunggu); "
                "perkiraan hemat: aman %.1f ms, tunda %.1f ms\n", g_daftar,
                (double)(g_gambar - g_awal_gambar) / g_daftar / 1e6, (double)g_potong / g_daftar,
                (double)g_sync / g_daftar, (double)ge_cek_hemat(0) / g_daftar / 1e6,
                (double)ge_cek_hemat(1) / g_daftar / 1e6);
        lapor_prim(g_daftar);
        g_awal_gambar = g_gambar;
        for (int c = 0; c < 2; c++) g_awal_tunggu[c] = g_cara[c].tunggu;
        g_daftar = g_potong = g_sync = 0;
    }
    g_daftar++;
}
