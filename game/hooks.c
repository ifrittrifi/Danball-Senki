/* Pengganti fungsi game (lihat tools/hooks.txt). Tidak berisi kode game. */
#include "psprecomp/cpu.h"
#include "psprecomp/mem.h"

#include <stdio.h>

/* Pemutar video pembuka/demo. Belum ada decoder PMF (H.264 + ATRAC3+), dan
 * kalau pemutar ini gagal, title mencoba lagi terus-menerus. Jadi laporkan
 * "berhasil" dengan status berhenti (0x20): game menganggap videonya sudah
 * selesai dan lanjut ke layar berikutnya. */
static void movie_skip(void) {
    static int told;
    if (!told) { told = 1; fprintf(stderr, "video: dilewati (belum ada decoder)\n"); }
    psp_write32(psp_cpu.r[PSP_REG_A0] + 1104, 0x20);
    psp_cpu.r[PSP_REG_V0] = 1;
}

void (*psp_hook_movie_play)(void) = movie_skip;
