/* Penggambar dibagi per baris ke beberapa core: thread game mengerjakan bagian
 * pertama, pekerja mengerjakan sisanya, lalu saling menunggu per perintah gambar.
 * Switch: homebrew mendapat core 0-2. PC (uji): pthread. */
#include "rpool.h"

#include <stdio.h>

#ifdef __SWITCH__
#include <switch.h>
typedef Mutex lock_t;
typedef CondVar cond_t;
#define LOCK(m)     mutexLock(m)
#define UNLOCK(m)   mutexUnlock(m)
#define WAIT(c, m)  condvarWait(c, m)
#define WAKE(c)     condvarWakeAll(c)
#else
#include <pthread.h>
typedef pthread_mutex_t lock_t;
typedef pthread_cond_t cond_t;
#define LOCK(m)     pthread_mutex_lock(m)
#define UNLOCK(m)   pthread_mutex_unlock(m)
#define WAIT(c, m)  pthread_cond_wait(c, m)
#define WAKE(c)     pthread_cond_broadcast(c)
#endif

#define BANDS 3

void psp_render_set_pool(int bands, void (*run)(void (*)(void *, int, int), void *));

static lock_t g_lock;
static cond_t g_go, g_done;
static void (*g_job)(void *, int, int);
static void *g_ctx;
static unsigned g_gen;
static int g_pending;

static void work(int band) {
    unsigned seen = 0;
    for (;;) {
        LOCK(&g_lock);
        while (g_gen == seen) WAIT(&g_go, &g_lock);
        seen = g_gen;
        void (*job)(void *, int, int) = g_job;
        void *ctx = g_ctx;
        UNLOCK(&g_lock);
        job(ctx, band, BANDS);
        LOCK(&g_lock);
        if (--g_pending == 0) WAKE(&g_done);
        UNLOCK(&g_lock);
    }
}

static void run(void (*job)(void *, int, int), void *ctx) {
    LOCK(&g_lock);
    g_job = job;
    g_ctx = ctx;
    g_pending = BANDS - 1;
    g_gen++;
    WAKE(&g_go);
    UNLOCK(&g_lock);
    job(ctx, 0, BANDS);
    LOCK(&g_lock);
    while (g_pending) WAIT(&g_done, &g_lock);
    UNLOCK(&g_lock);
}

#ifdef __SWITCH__
static Thread g_thread[BANDS - 1];
static void entry(void *arg) { work((int)(intptr_t)arg); }
static int start_worker(int i) {
    return R_SUCCEEDED(threadCreate(&g_thread[i], entry, (void *)(intptr_t)(i + 1), NULL, 0x20000, 0x2C, i + 1)) &&
           R_SUCCEEDED(threadStart(&g_thread[i]));
}
#else
static void *entry(void *arg) { work((int)(long)arg); return NULL; }
static int start_worker(int i) {
    pthread_t t;
    return pthread_create(&t, NULL, entry, (void *)(long)(i + 1)) == 0;
}
#endif

void rpool_start(void) {
#ifdef __SWITCH__
    mutexInit(&g_lock);
    condvarInit(&g_go);
    condvarInit(&g_done);
#else
    pthread_mutex_init(&g_lock, NULL);
    pthread_cond_init(&g_go, NULL);
    pthread_cond_init(&g_done, NULL);
#endif
    for (int i = 0; i < BANDS - 1; i++)
        if (!start_worker(i)) {      /* tanpa pool: tetap jalan satu core */
            fprintf(stderr, "render: pekerja %d gagal dibuat\n", i + 1);
            return;
        }
    psp_render_set_pool(BANDS, run);
    fprintf(stderr, "render: %d core\n", BANDS);
}
