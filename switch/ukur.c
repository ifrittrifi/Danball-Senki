/* Dua jenis baris di log:
 *   lambat: satu gambar baru butuh AMBANG_MS atau lebih (transisi menu, macet sesaat)
 *   ukur:   rata-rata per gambar baru selama ~5 detik
 * gambar = olah daftar gambar; tekstur, unggah dan tunggu GPU adalah bagian darinya.
 * diam = CPU menganggur menunggu waktu. lain = logika game, suara, dan sisanya. */
#include <stdio.h>
#include "psprecomp/ukur.h"
#include "ukur.h"

#define AMBANG_MS 50u
#define BATAS_BARIS 600

static psp_ukur_t g_frame, g_period;            /* keadaan di awal selang */
static uint64_t g_frame_at, g_period_at, g_present, g_present_frame, g_present_period;
static uint32_t g_fb;
static uint64_t g_flip_frame, g_flip_period;
uint64_t psp_display_flips(void);
static unsigned g_fresh, g_lines;
static uint64_t g_line_at;                     /* baris "lambat" terakhir ditulis */

static double ms(uint64_t ns) { return (double)ns / 1e6; }

static void tulis(const char *nama, const psp_ukur_t *a, uint64_t total, uint64_t present, unsigned bagi,
                  uint64_t flip) {
    const psp_ukur_t *b = &psp_ukur;
    const uint64_t list = b->list_ns - a->list_ns, idle = b->idle_ns - a->idle_ns;
    const uint64_t sd = (b->sd_us - a->sd_us) * 1000u;
    const uint64_t known = list + present + idle + sd;
    const double n = bagi ? (double)bagi : 1.0;
    fprintf(stderr, "%s %.1f ms = gambar %.1f (tekstur %.1f, unggah %.1f, tunggu GPU %.1f), tampil %.1f, "
                    "SD %.1f, diam %.1f, lain %.1f | verteks %.0f, gambar %.0f, unggah %.0f (%.0f Kpx), filter %.0f, SD %.0f KB, baca balik %.0f, shader baru %.0f (%.1f ms), flip %llu\n",
            nama, ms(total) / n, ms(list) / n, ms(b->decode_ns - a->decode_ns) / n,
            ms(b->upload_ns - a->upload_ns) / n, ms(b->wait_ns - a->wait_ns) / n, ms(present) / n, ms(sd) / n,
            ms(idle) / n, ms(total > known ? total - known : 0) / n,
            (double)(b->verts - a->verts) / n, (double)(b->draws - a->draws) / n,
            (double)(b->uploads - a->uploads) / n, (double)(b->upload_px - a->upload_px) / 1024.0 / n,
            (double)(b->filters - a->filters) / n, (double)(b->sd_bytes - a->sd_bytes) / 1024.0 / n,
            (double)(b->baca_balik - a->baca_balik) / n,
            (double)(b->pipelines - a->pipelines) / n, ms(b->pipeline_ns - a->pipeline_ns) / n, (unsigned long long)flip);
}

void ukur_ulang(void) {
    g_frame = g_period = psp_ukur;
    g_frame_at = g_period_at = psp_ukur_ns();
    g_present_frame = g_present_period = g_present;
    g_flip_frame = g_flip_period = psp_display_flips();
    g_fresh = 0;
}

void ukur_frame(uint32_t fb, uint64_t present_ns) {
    g_present += present_ns;
    if (!g_frame_at) { ukur_ulang(); g_fb = fb; return; }
    if (fb == g_fb) return;
    g_fb = fb;
    g_fresh++;
    const uint64_t now = psp_ukur_ns();
    /* Paling banyak satu baris per detik: tiap baris adalah tulisan ke SD, dan di battle
     * berat hampir semua gambar lambat. */
    if ((now - g_frame_at) / 1000000u >= AMBANG_MS && g_lines < BATAS_BARIS && now - g_line_at >= 1000000000ull) {
        g_lines++;
        g_line_at = now;
        tulis("lambat:", &g_frame, now - g_frame_at, g_present - g_present_frame, 1, psp_display_flips() - g_flip_frame);
    }
    if (now - g_period_at >= 5000000000ull) {
        tulis("ukur: per gambar", &g_period, now - g_period_at, g_present - g_present_period, g_fresh, psp_display_flips() - g_flip_period);
        g_period = psp_ukur;
        g_period_at = now;
        g_present_period = g_present;
        g_flip_period = psp_display_flips();
        g_fresh = 0;
    }
    g_frame = psp_ukur;
    g_frame_at = now;
    g_present_frame = g_present;
    g_flip_frame = psp_display_flips();
}
