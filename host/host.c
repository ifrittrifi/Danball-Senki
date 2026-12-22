#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void psp_recomp_register(void);
void psp_threadman_run(void);
void psp_unimplemented(uint32_t, const char *);
void psp_set_vblank_hook(void (*fn)(void));
void psp_threadman_dump(FILE *out);
void psp_ge_dump_stats(FILE *out);
int  psp_display_capture(const char *path);
/* DSW_DUMP=n: setelah n vblank, cetak status semua thread lalu berhenti. */
static long g_dump_after, g_vblanks;
static void on_vblank(void) {
    if (++g_vblanks == g_dump_after) {
        psp_threadman_dump(stderr);
        psp_ge_dump_stats(stderr);
        if (getenv("DSW_SHOT")) psp_display_capture(getenv("DSW_SHOT"));
        const char *m = getenv("DSW_MEM");          /* alamat hex: cetak 40 word */
        if (m) for (uint32_t a = strtoul(m, 0, 16), i = 0; i < 40; i++)
            fprintf(stderr, "%08X: %08X\n", a + 4 * i, psp_read32(a + 4 * i));
        exit(0);
    }
}
int main(int argc, char **argv) {
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    unsigned char *b = malloc(8u << 20); size_t n = fread(b, 1, 8u << 20, f); fclose(f);
    if (n < 52 || psp_mem_init()) return 1;
    uint32_t phoff, end = 0; memcpy(&phoff, b + 28, 4);
    for (int i = 0; i < b[44]; i++) {
        uint32_t p[8]; memcpy(p, b + phoff + 32 * i, 32);
        if (p[0] != 1) continue;
        psp_mem_write_block(p[2], b + p[1], p[4]);
        if (p[2] + p[5] > end) end = p[2] + p[5];
    }
    psp_hle_init();
    psp_io_set_root("disc_root");
    psp_sysmem_set_range((end + 0xFF) & ~0xFFu, 0);
    psp_cpu_reset();
    psp_cpu.r[26] = 0x087F0000; psp_cpu.r[27] = 0x087F1000;
    psp_recomp_register();
    psp_cpu.r[28] = 0x08DDDA30;           /* gp, from the module info */
    psp_cpu.r[29] = 0x09FFF000;
    psp_cpu.r[31] = 0;
    fprintf(stderr, "start module_start 0x08806480, end of image 0x%08X\n", end);
    if (getenv("DSW_DUMP")) { g_dump_after = atol(getenv("DSW_DUMP")); psp_set_vblank_hook(on_vblank); }
    psp_dispatch(0x08806480);
    psp_threadman_run();
    fprintf(stderr, "stopped after %u dispatches\n", psp_dispatch_count());
    psp_hle_dump_recent(stderr);
    return 0;
}
void psp_unimplemented(uint32_t addr, const char *what) {
    fprintf(stderr, "UNIMPLEMENTED at 0x%08X: %s\n", addr, what);
    exit(3);
}
