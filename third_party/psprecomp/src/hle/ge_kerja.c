#include "ge_kerja.h"

#include <stdio.h>

#ifdef __SWITCH__
#include <switch.h>
typedef Mutex lock_t;
typedef CondVar cond_t;
#define LOCK(m)    mutexLock(m)
#define UNLOCK(m)  mutexUnlock(m)
#define WAIT(c, m) condvarWait(c, m)
#define WAKE(c)    condvarWakeAll(c)
static Thread g_thread;
#else
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
typedef pthread_mutex_t lock_t;
typedef pthread_cond_t cond_t;
#define LOCK(m)    pthread_mutex_lock(m)
#define UNLOCK(m)  pthread_mutex_unlock(m)
#define WAIT(c, m) pthread_cond_wait(c, m)
#define WAKE(c)    pthread_cond_broadcast(c)
static pthread_t g_thread;
#endif

#define N 64                          /* tugas paling banyak menunggu */

static lock_t g_lock, g_data;
static cond_t g_ada, g_maju;          /* ada tugas baru / satu tugas selesai */
static struct { int antrean; uint32_t stall; } g_tugas[N];
static unsigned g_tulis, g_baca;      /* g_baca maju setelah tugasnya selesai */
static int g_jalan, g_stop;
static void (*g_kerjakan)(int, uint32_t);

static void putaran(void) {
    LOCK(&g_lock);
    for (;;) {
        while (g_baca == g_tulis && !g_stop) WAIT(&g_ada, &g_lock);
        if (g_baca == g_tulis) break;
        const int antrean = g_tugas[g_baca % N].antrean;
        const uint32_t stall = g_tugas[g_baca % N].stall;
        UNLOCK(&g_lock);
#ifndef __SWITCH__
        {   /* uji: perlambat sembarang untuk memancing masalah urutan */
            const char *s = getenv("DSW_GE_LAMBAT");
            if (s && rand() % 4 == 0) {
                struct timespec t = { 0, (long)(rand() % atoi(s)) * 1000L };
                nanosleep(&t, NULL);
            }
        }
#endif
        g_kerjakan(antrean, stall);
        LOCK(&g_lock);
        g_baca++;
        WAKE(&g_maju);
    }
    UNLOCK(&g_lock);
}

#ifdef __SWITCH__
static void masuk(void *arg) { (void)arg; putaran(); }
#else
static void *masuk(void *arg) { (void)arg; putaran(); return NULL; }
#endif

int ge_kerja_mulai(void (*kerjakan)(int, uint32_t)) {
    if (g_jalan) return 1;
    g_kerjakan = kerjakan;
    g_tulis = g_baca = 0;
    g_stop = 0;
#ifdef __SWITCH__
    mutexInit(&g_lock);
    mutexInit(&g_data);
    condvarInit(&g_ada);
    condvarInit(&g_maju);
    /* Core 1, prioritas sama dengan thread game (yang di core 0). Tumpukan 1 MB. */
    if (R_FAILED(threadCreate(&g_thread, masuk, NULL, NULL, 0x100000, 0x2C, 1))) return 0;
    if (R_FAILED(threadStart(&g_thread))) { threadClose(&g_thread); return 0; }
#else
    pthread_mutex_init(&g_lock, NULL);
    pthread_mutex_init(&g_data, NULL);
    pthread_cond_init(&g_ada, NULL);
    pthread_cond_init(&g_maju, NULL);
    if (pthread_create(&g_thread, NULL, masuk, NULL)) return 0;
#endif
    g_jalan = 1;
    return 1;
}

void ge_kerja_kirim(int antrean, uint32_t stall) {
    LOCK(&g_lock);
    while (g_tulis - g_baca >= N) WAIT(&g_maju, &g_lock);
    g_tugas[g_tulis % N].antrean = antrean;
    g_tugas[g_tulis % N].stall = stall;
    g_tulis++;
    WAKE(&g_ada);
    UNLOCK(&g_lock);
}

void ge_kerja_tunggu(void) {
    if (!g_jalan) return;
    LOCK(&g_lock);
    while (g_baca != g_tulis) WAIT(&g_maju, &g_lock);
    UNLOCK(&g_lock);
}

void ge_kerja_henti(void) {
    if (!g_jalan) return;
    LOCK(&g_lock);
    g_stop = 1;
    WAKE(&g_ada);
    UNLOCK(&g_lock);
#ifdef __SWITCH__
    threadWaitForExit(&g_thread);
    threadClose(&g_thread);
#else
    pthread_join(g_thread, NULL);
#endif
    g_jalan = 0;
}

void ge_kerja_kunci(void) { LOCK(&g_data); }
void ge_kerja_buka(void)  { UNLOCK(&g_data); }
