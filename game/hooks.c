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
    uint32_t movie = psp_cpu.r[PSP_REG_A0];
    psp_write32(movie + 1104, 0x20);
    /* Adegan cerita di lapangan menunggu frame berjalan > 0 (088B877C), lalu
     * tanda "tamat" ini (0881A688). */
    psp_write32(movie + 1112, 1);
    psp_write8(movie + 1268, (uint8_t)(psp_read8(movie + 1268) | 2));
    psp_cpu.r[PSP_REG_V0] = 1;
}

void (*psp_hook_movie_play)(void) = movie_skip;

/* Saklar cheat (cheat.ini). Dipakai baris yang disisipkan switch/cheat_patches.cmake
 * ke salinan hasil terjemahan overlay battle. */
int dsw_cheat_lp, dsw_cheat_bp, dsw_cheat_tension, dsw_cheat_ammo;
