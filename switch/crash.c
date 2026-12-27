/* Pelacak crash. Selalu aktif: saat program mati karena crash, log berisi alamat,
 * register, jejak panggilan port dan jejak panggilan game, lalu memori game disimpan.
 * Alamat port ditulis sebagai "+offset" (cocokkan dengan simbol.txt dari build itu). */
#include <switch.h>
#include <stdalign.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include "crash.h"

alignas(16) u8 __nx_exception_stack[0x8000];
u64 __nx_exception_stack_size = sizeof __nx_exception_stack;

static const char *g_dump;
static u64 g_text, g_text_end;            /* kode program di memori */

/* Boleh dibaca atau tidak, supaya pelacak sendiri tidak ikut crash. */
static int readable(u64 a, u64 n) {
    MemoryInfo mi; u32 page;
    if (!a || (a & 7) || R_FAILED(svcQueryMemory(&mi, &page, a))) return 0;
    return (mi.perm & Perm_R) && a + n <= mi.addr + mi.size;
}

static int in_text(u64 a) { return a >= g_text && a < g_text_end; }

static void game_trace(void) {
    const uint32_t *r = psp_cpu.r;
    fprintf(stderr, "CRASH: game ra %08X sp %08X a0 %08X a1 %08X a2 %08X a3 %08X v0 %08X s0 %08X s1 %08X\n",
            r[31], r[29], r[4], r[5], r[6], r[7], r[2], r[16], r[17]);
    /* Alamat kembali yang tersisa di stack game, dari yang terdekat. */
    const uint32_t sp = r[29] & ~3u;
    if (!psp_mem.ram || sp < 0x08000000u || sp >= 0x08000000u + PSP_RAM_SIZE) return;
    fprintf(stderr, "CRASH: jejak game:");
    int n = 0;
    for (uint32_t a = sp; a < 0x08000000u + PSP_RAM_SIZE && a < sp + 0x2000 && n < 40; a += 4) {
        uint32_t v;
        memcpy(&v, psp_mem.ram + (a - 0x08000000u), 4);
        if (v >= 0x08804000u && v < 0x08E00000u && !(v & 3)) { fprintf(stderr, " %08X", v); n++; }
    }
    fprintf(stderr, "\n");
}

static void save_memory(void) {
    if (!g_dump || !psp_mem.ram || !psp_mem.vram) return;
    FILE *f = fopen(g_dump, "wb");
    if (!f) return;
    fwrite(psp_mem.vram, 1, PSP_VRAM_SIZE, f);
    fwrite(psp_mem.ram, 1, PSP_RAM_SIZE, f);
    fclose(f);
    fprintf(stderr, "CRASH: memori disimpan ke crash.bin\n");
}

void __libnx_exception_handler(ThreadExceptionDump *d) {
    static int again;
    if (again++) return;
    const u64 pc = d->pc.x, lr = d->lr.x, sp = d->sp.x;
    fprintf(stderr, "CRASH: jenis 0x%X pc %016lX (+%lX) lr %016lX (+%lX) far %016lX sp %016lX\n",
            (unsigned)d->error_desc, pc, in_text(pc) ? pc - g_text : 0,
            lr, in_text(lr) ? lr - g_text : 0, d->far.x, sp);
    fprintf(stderr, "CRASH: dasar kode %016lX, pelacak di +%lX\n", g_text,
            (u64)(uintptr_t)&__libnx_exception_handler - g_text);
    for (int i = 0; i < 29; i++)
        fprintf(stderr, "%sx%d=%lX%s", i % 6 ? " " : "CRASH: ", i, d->cpu_gprs[i].x,
                i % 6 == 5 || i == 28 ? "\n" : "");
    /* Jejak lewat rantai frame pointer, lalu pindai stack untuk yang terlewat. */
    fprintf(stderr, "CRASH: rantai port:");
    u64 fp = d->fp.x;
    for (int i = 0; i < 32 && readable(fp, 16); i++) {
        const u64 *p = (const u64 *)(uintptr_t)fp;
        if (in_text(p[1])) fprintf(stderr, " +%lX", p[1] - g_text);
        if (p[0] <= fp) break;
        fp = p[0];
    }
    fprintf(stderr, "\nCRASH: stack port:");
    int n = 0;
    for (u64 a = (sp + 7) & ~7ull; n < 40 && a < sp + 0x2000 && readable(a, 8); a += 8) {
        const u64 v = *(const u64 *)(uintptr_t)a;
        if (in_text(v)) { fprintf(stderr, " +%lX", v - g_text); n++; }
    }
    fprintf(stderr, "\n");
    game_trace();
    fflush(stderr);
    save_memory();
    fflush(stderr);
}

/* abort() (kehabisan memori, pemeriksaan gagal di pustaka atau driver grafis) tidak
 * lewat penangan di atas: program hanya hilang. Catat dulu, baru teruskan. */
void __real_abort(void);
void __wrap_abort(void) {
    static int again;
    if (!again++) {
        const u64 from = (u64)(uintptr_t)__builtin_return_address(0);
        fprintf(stderr, "CRASH: abort() dipanggil dari +%lX\n", in_text(from) ? from - g_text : from);
        game_trace();
        fflush(stderr);
        save_memory();
        fflush(stderr);
    }
    __real_abort();
}

static void at_exit(void) { fprintf(stderr, "keluar: normal\n"); }

void crash_init(const char *dump) {
    g_dump = dump;
    MemoryInfo mi; u32 page;
    if (R_SUCCEEDED(svcQueryMemory(&mi, &page, (u64)(uintptr_t)&crash_init))) {
        g_text = mi.addr;
        g_text_end = mi.addr + mi.size;
    }
    atexit(at_exit);
    fprintf(stderr, "pelacak crash: aktif, build " __DATE__ " " __TIME__ "\n");
}
