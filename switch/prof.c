#include <switch.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "prof.h"

#define SLOTS 65536u                      /* pangkat dua */
typedef struct { s32 at; u32 all, heavy, window; } slot;

static slot g_slot[SLOTS];
#define PEMANGGIL 4096u                   /* pangkat dua: asal panggilan sistem (svc) */
static slot g_lr[PEMANGGIL];
static const char *g_path;
static Thread g_thread;
static Handle g_target;
static volatile int g_run;
static volatile u32 g_seq;               /* naik tiap akhir jendela */
static volatile int g_heavy;
static u32 g_n_all, g_n_heavy, g_n_window, g_lost, g_failed;

void prof_window(int heavy) {
    g_heavy = heavy;
    g_seq++;
}

/* at = jarak dari prof_start, supaya tidak bergantung alamat muat. */
static void add(s32 at) {
    u32 i = ((u32)at >> 2) * 2654435761u & (SLOTS - 1);
    for (u32 n = 0; n < 64; n++, i = (i + 1) & (SLOTS - 1)) {
        if (g_slot[i].at == at || !(g_slot[i].all | g_slot[i].window)) {
            g_slot[i].at = at;
            g_slot[i].window++;
            g_n_window++;
            return;
        }
    }
    g_lost++;
}

static void add_lr(s32 at) {
    u32 i = ((u32)at >> 2) * 2654435761u & (PEMANGGIL - 1);
    for (u32 n = 0; n < 32; n++, i = (i + 1) & (PEMANGGIL - 1)) {
        if (g_lr[i].at == at || !(g_lr[i].all | g_lr[i].window)) {
            g_lr[i].at = at;
            g_lr[i].window++;
            return;
        }
    }
}

static void close_window(int heavy) {
    for (u32 i = 0; i < PEMANGGIL; i++) {
        g_lr[i].all += g_lr[i].window;
        if (heavy) g_lr[i].heavy += g_lr[i].window;
        g_lr[i].window = 0;
    }
    for (u32 i = 0; i < SLOTS; i++) {
        g_slot[i].all += g_slot[i].window;
        if (heavy) g_slot[i].heavy += g_slot[i].window;
        g_slot[i].window = 0;
    }
    g_n_all += g_n_window;
    if (heavy) g_n_heavy += g_n_window;
    g_n_window = 0;
}

static void save(void) {
    FILE *f = fopen(g_path, "w");
    if (!f) return;
    fprintf(f, "# patokan prof_start; kolom: jarak_heksa semua berat\n");
    fprintf(f, "# contoh %u, berat %u, terbuang %u, gagal %u\n", g_n_all, g_n_heavy, g_lost, g_failed);
    for (u32 i = 0; i < SLOTS; i++) {
        if (!g_slot[i].all) continue;
        const s32 at = g_slot[i].at;
        fprintf(f, "%s%x %u %u\n", at < 0 ? "-" : "", at < 0 ? -at : at, g_slot[i].all, g_slot[i].heavy);
    }
    for (u32 i = 0; i < PEMANGGIL; i++) {
        if (!g_lr[i].all) continue;
        const s32 at = g_lr[i].at;
        fprintf(f, "lr %s%x %u %u\n", at < 0 ? "-" : "", at < 0 ? -at : at, g_lr[i].all, g_lr[i].heavy);
    }
    fclose(f);
}

static void run(void *arg) {
    (void)arg;
    u32 seen = 0, windows = 0, r = 1;
    while (g_run) {
        r = r * 1103515245u + 12345u;     /* jarak acak: tidak ikut irama frame */
        svcSleepThread(2000000ll + (r >> 16) % 2000000u);
        ThreadContext ctx;
        u64 pc = 0, lr = 0;
        if (R_SUCCEEDED(svcSetThreadActivity(g_target, ThreadActivity_Paused))) {
            /* Jangan menulis apa pun selama utas berhenti: ia bisa sedang memegang kunci. */
            if (R_SUCCEEDED(svcGetThreadContext3(&ctx, g_target))) { pc = ctx.pc.x; lr = ctx.lr; }
            svcSetThreadActivity(g_target, ThreadActivity_Runnable);
        }
        if (pc) add((s32)((s64)pc - (s64)(uintptr_t)&prof_start));
        else g_failed++;
        /* Berhenti tepat sesudah instruksi svc: catat juga pemanggilnya. */
        if (pc && lr && (*(const u32 *)(uintptr_t)(pc - 4) & 0xFFE0001Fu) == 0xD4000001u)
            add_lr((s32)((s64)lr - (s64)(uintptr_t)&prof_start));
        if (seen != g_seq) {
            seen = g_seq;
            close_window(g_heavy);
            if (++windows % 6 == 0) save();          /* tiap ~30 detik */
        }
    }
    save();
}

static void prof_stop(void) {
    if (!g_run) return;
    g_run = 0;
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
}

void prof_start(const char *path) {
    if (!envIsSyscallHinted(0x32) || !envIsSyscallHinted(0x33)) {
        fprintf(stderr, "profil: tidak tersedia di loader ini\n");
        return;
    }
    g_path = path;
    g_target = threadGetCurHandle();
    g_run = 1;
    if (R_FAILED(threadCreate(&g_thread, run, NULL, NULL, 0x8000, 0x2A, -2)) || R_FAILED(threadStart(&g_thread))) {
        g_run = 0;
        fprintf(stderr, "profil: utas pengukur gagal dibuat\n");
        return;
    }
    atexit(prof_stop);
    fprintf(stderr, "profil: aktif, disimpan ke profil.txt tiap 30 detik\n");
}
