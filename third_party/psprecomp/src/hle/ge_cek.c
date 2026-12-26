#include "ge_cek.h"
#include "psprecomp/mem.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define RENTANG 8192                 /* rentang memori per frame */
#define TABEL   16384                /* pangkat dua, lebih besar dari RENTANG */
#define LAPOR   150                  /* frame per baris laporan (~5 detik) */

int psp_ge_cek;

typedef struct { uint32_t addr, len; uint64_t sidik; int jenis; } rentang;

static rentang g_r[RENTANG];
static uint16_t g_tabel[TABEL];      /* nomor rentang + 1 */
static int g_n, g_disidik;
static int g_akhir[GE_CEK_JENIS];    /* nomor + 1 rentang terakhir per jenis, untuk disambung */
static unsigned g_frame, g_berubah[GE_CEK_JENIS], g_penuh;
static unsigned long long g_t_kirim, g_t_tunggu, g_sum_tunggu, g_sum_lanjut;

static unsigned long long ns_kini(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long long)t.tv_sec * 1000000000ull + (unsigned long long)t.tv_nsec;
}

/* Hanya RAM utama: VRAM diisi GPU, bukan ditulis game lewat memori ini. */
static const uint8_t *host(uint32_t addr, uint32_t len) {
    if (addr < PSP_RAM_BASE || addr - PSP_RAM_BASE >= PSP_RAM_SIZE || len > PSP_RAM_SIZE - (addr - PSP_RAM_BASE)) return NULL;
    return psp_mem_ptr(addr, len);
}

void ge_cek_catat(int jenis, uint32_t addr, uint32_t len) {
    addr &= PSP_ADDR_MASK;
    if (!len || !host(addr, len)) return;
    if (g_akhir[jenis]) {                       /* bersambung dengan yang terakhir? */
        rentang *a = &g_r[g_akhir[jenis] - 1];
        if (addr >= a->addr && addr <= a->addr + a->len) {
            const uint32_t ujung = addr + len - a->addr;
            if (ujung <= a->len) return;
            if (g_akhir[jenis] > g_disidik) { a->len = ujung; return; }
        }
    }
    uint32_t i = ((addr ^ (len << 7) ^ (uint32_t)jenis) * 2654435761u) >> 18;
    for (;; i = (i + 1) & (TABEL - 1)) {
        if (!g_tabel[i]) break;
        const rentang *a = &g_r[g_tabel[i] - 1];
        if (a->addr == addr && a->len == len && a->jenis == jenis) return;
    }
    if (g_n >= RENTANG) { g_penuh++; return; }
    g_r[g_n] = (rentang){ addr, len, 0, jenis };
    g_tabel[i] = (uint16_t)++g_n;
    g_akhir[jenis] = g_n;
}

void ge_cek_tekstur(const uint32_t *r) {
    if ((r[0xD3] & 1) || !(r[0x1E] & 1)) return;          /* mode hapus / tanpa tekstur */
    static const uint8_t bit[16] = { 16, 16, 16, 32, 4, 8, 16, 32, 4, 8, 8 };
    const uint32_t addr = (r[0xA0] & 0xFFFFF0) | ((r[0xA8] & 0x0F0000) << 8);
    const uint32_t lebar = r[0xA8] & 0x7FF;
    uint32_t tinggi = 1u << ((r[0xB8] >> 8) & 15);
    if (tinggi > 512) tinggi = 512;
    ge_cek_catat(GE_CEK_TEKSTUR, addr, lebar * tinggi * bit[r[0xC3] & 15] / 8);
}

static uint64_t sidik(const uint8_t *p, uint32_t n) {
    uint64_t h = 0x9E3779B97F4A7C15ull ^ n, w;
    for (; n >= 8; p += 8, n -= 8) { memcpy(&w, p, 8); h = (h ^ w) * 0x100000001B3ull; h ^= h >> 29; }
    if (n) { w = 0; memcpy(&w, p, n); h = (h ^ w) * 0x100000001B3ull; h ^= h >> 29; }
    return h;
}

void ge_cek_tunggu(void) {
    if (g_disidik == g_n) return;
    for (int i = g_disidik; i < g_n; i++) g_r[i].sidik = sidik(host(g_r[i].addr, g_r[i].len), g_r[i].len);
    g_disidik = g_n;
    g_t_tunggu = ns_kini();
    if (g_t_kirim) g_sum_tunggu += g_t_tunggu - g_t_kirim;
}

static void kosongkan(void) {
    g_n = g_disidik = 0;
    memset(g_tabel, 0, sizeof g_tabel);
    memset(g_akhir, 0, sizeof g_akhir);
}

static void lapor(void) {
    fprintf(stderr, "paralel: %u frame, data berubah sebelum daftar berikutnya: daftar %u, titik %u, indeks %u, "
            "tekstur %u, palet %u; kirim->tunggu %.1f ms, tunggu->kirim %.1f ms, penuh %u\n",
            g_frame, g_berubah[GE_CEK_DAFTAR], g_berubah[GE_CEK_TITIK], g_berubah[GE_CEK_INDEKS],
            g_berubah[GE_CEK_TEKSTUR], g_berubah[GE_CEK_PALET],
            (double)g_sum_tunggu / g_frame / 1e6, (double)g_sum_lanjut / g_frame / 1e6, g_penuh);
}

void ge_cek_kirim(void) {
    const unsigned long long t = ns_kini();
    if (g_disidik) {                           /* sudah ditunggu: inilah frame berikutnya */
        unsigned beda = 0;
        for (int i = 0; i < g_disidik; i++)
            if (sidik(host(g_r[i].addr, g_r[i].len), g_r[i].len) != g_r[i].sidik) beda |= 1u << g_r[i].jenis;
        for (int j = 0; j < GE_CEK_JENIS; j++) g_berubah[j] += (beda >> j) & 1;
        g_frame++;
        g_sum_lanjut += t - g_t_tunggu;
        kosongkan();
        if (g_frame >= LAPOR) {
            lapor();
            g_frame = g_penuh = 0;
            memset(g_berubah, 0, sizeof g_berubah);
            g_sum_tunggu = g_sum_lanjut = 0;
        }
        g_t_kirim = 0;
    }
    if (!g_t_kirim) g_t_kirim = ns_kini();
}

unsigned ge_cek_berubah(int jenis) { return g_berubah[jenis]; }
