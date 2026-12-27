#include <psprecomp/render.h>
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
uint32_t psp_display_framebuffer(void);
uint32_t psp_display_stride(void);
int      psp_display_format(void);

#ifdef DSW_VULKAN
#include <psprecomp/render_vk.h>
int host_vk_start(int scale);
static int g_vk;
#endif
/* DSW_SCALE=2: render at 2x and capture what the Switch would show. */
static void capture(const char *path) {
#ifdef DSW_VULKAN
    if (g_vk) {
        static uint32_t pix[1920 * 1088];
        const int k = g_vk, w = 480 * k, h = 272 * k;
        FILE *o = fopen(path, "wb");
        if (!o) return;
        if (psp_vk_read_display(pix, psp_display_framebuffer(), psp_display_stride(), psp_display_format())) {
            fprintf(o, "P6\n%d %d\n255\n", w, h);
            for (int i = 0; i < w * h; i++) fwrite(&pix[i], 1, 3, o);
        }
        fclose(o);
        return;
    }
#endif
    if (psp_render_scale() == 1) { psp_display_capture(path); return; }
    static uint32_t img[1920 * 1088];
    const int w = 480 * psp_render_scale(), h = 272 * psp_render_scale();
    FILE *f = fopen(path, "wb");
    if (!f) return;
    if (psp_render_read_display(img, psp_display_framebuffer(), psp_display_stride(), psp_display_format())) {
        fprintf(f, "P6\n%d %d\n255\n", w, h);
        for (int i = 0; i < w * h; i++) fwrite(&img[i], 1, 3, f);
    }
    fclose(f);
}
/* DSW_DUMP=n: setelah n vblank, cetak status semua thread lalu berhenti. */
static long g_dump_after, g_vblanks;
static void on_vblank(void) {
    psp_ge_selesaikan();                       /* penggambar beres sebelum layar dibaca */
    ++g_vblanks;
#ifdef DSW_VULKAN
    if (g_vk) {                                /* what the presenter does */
        VkImage im; int w, h;
        psp_vk_display(psp_display_framebuffer(), psp_display_stride(), psp_display_format(), &im, &w, &h);
    }
#endif
    /* DSW_KEYS="vblank:mask,...": hold `mask` (hex) for 6 vblanks from `vblank`. */
    const char *k = getenv("DSW_KEYS");
    if (k) {
        uint32_t mask = 0;
        while (*k) {
            char *e; long at = strtol(k, &e, 10); uint32_t m = (uint32_t)strtoul(e + 1, &e, 16);
            if (g_vblanks >= at && g_vblanks < at + 6) mask |= m;
            k = *e ? e + 1 : e;
        }
        psp_ctrl_set(mask, 128, 128);
    }
    /* DSW_EVERY=n: a screenshot shot_<vblank>.ppm every n vblanks. */
    const char *ev = getenv("DSW_EVERY");
    if (ev && g_vblanks % atol(ev) == 0) {
        char name[64]; snprintf(name, sizeof name, "shot_%05ld.ppm", g_vblanks);
        capture(name);
    }
    if (g_vblanks == g_dump_after) {
        psp_threadman_dump(stderr);
        psp_ge_dump_stats(stderr);
        if (getenv("DSW_SHOT")) psp_display_capture(getenv("DSW_SHOT"));
        const char *m = getenv("DSW_MEM");          /* alamat hex: cetak 40 word */
        if (m) for (uint32_t a = strtoul(m, 0, 16), i = 0; i < 40; i++)
            fprintf(stderr, "%08X: %08X\n", a + 4 * i, psp_read32(a + 4 * i));
        exit(0);
    }
}
#include <psprecomp/overlay.h>
#include "rpool.h"
void psp_threadman_set_realtime(int on);
static void unknown_call(uint32_t a) { psp_unimplemented(a, "panggilan ke alamat tak dikenal"); }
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
    psp_ovl_init(unknown_call);
    psp_cpu.r[28] = 0x08DDDA30;           /* gp, from the module info */
    psp_cpu.r[29] = 0x09FFF000;
    psp_cpu.r[31] = 0;
    fprintf(stderr, "start module_start 0x08806480, end of image 0x%08X\n", end);
    /* DSW_UNSLZ=berkas: bongkar entri SLZ (offset 0x60 pada .rif) memakai dekompresor game
     * sendiri (0x08AD36F8), hasilnya ke <berkas>.bin. */
    if (getenv("DSW_UNSLZ")) {
        const char *in = getenv("DSW_UNSLZ");
        FILE *r = fopen(in, "rb"); if (!r) return 1;
        static unsigned char z[4u << 20]; const size_t zn = fread(z, 1, sizeof z, r); fclose(r);
        uint32_t dsize; memcpy(&dsize, z + 0x60 + 12, 4);
        if (zn < 0x80 || memcmp(z + 0x60, "SLZ", 3) || dsize > (4u << 20)) return 2;
        psp_mem_write_block(0x09000000, z + 0x60, (uint32_t)(zn - 0x60));
        psp_cpu.r[4] = 0x09000000; psp_cpu.r[5] = 0x09800000;
        psp_dispatch(0x08AD36F8);
        static unsigned char d[4u << 20]; psp_mem_read_block(d, 0x09800000, dsize);
        char out[512]; snprintf(out, sizeof out, "%s.bin", in);
        FILE *w = fopen(out, "wb"); if (!w) return 1;
        fwrite(d, 1, dsize, w); fclose(w);
        fprintf(stderr, "%s: ret=%u size=%u head=%02X%02X%02X%02X\n", in, psp_cpu.r[2], dsize, d[0], d[1], d[2], d[3]);
        return 0;
    }
    if (getenv("DSW_DUMP")) { g_dump_after = atol(getenv("DSW_DUMP")); psp_set_vblank_hook(on_vblank); }
    psp_dispatch(0x08806480);
    if (getenv("DSW_SCALE")) psp_render_set_scale(atoi(getenv("DSW_SCALE")));
    if (!getenv("DSW_SERIAL")) rpool_start();
    if (getenv("DSW_PARALEL")) psp_ge_paralel_mulai();
#ifdef DSW_VULKAN
    if (getenv("DSW_VK")) {
        const int k = psp_render_scale();
        if (host_vk_start(k)) { fprintf(stderr, "vulkan: gagal\n"); return 1; }
        g_vk = k;
    }
#endif
    if (getenv("DSW_REALTIME")) psp_threadman_set_realtime(1);
    psp_threadman_run();
    fprintf(stderr, "stopped after %u dispatches\n", psp_dispatch_count());
    psp_hle_dump_recent(stderr);
    return 0;
}
void psp_unimplemented(uint32_t addr, const char *what) {
    fprintf(stderr, "UNIMPLEMENTED at 0x%08X: %s\n", addr, what);
    exit(3);
}
