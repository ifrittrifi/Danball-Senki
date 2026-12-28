/* Program uji Switch: menjalankan kode hasil terjemahan dan mencatat ke Danball-Senki.log. */
#include <math.h>
#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include <psprecomp/hle.h>
#include <psprecomp/render_vk.h>
#include <psprecomp/dispatch.h>
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "vk_present.h"
#include "audio.h"
#include "video.h"
#include "ukur.h"
#include "crash.h"
#include "prof.h"
#include "unlock.h"
#include "rpool.h"
#include <psprecomp/overlay.h>
#include <psprecomp/render.h>

#define DIR "sdmc:/switch/Danball-Senki/"

void psp_recomp_register(void);
void psp_threadman_run(void);
void psp_ctrl_set(uint32_t buttons, uint8_t ax, uint8_t ay);
void psp_set_vblank_hook(void (*fn)(void));
uint32_t psp_display_framebuffer(void);
uint32_t psp_display_stride(void);
int      psp_display_format(void);
void psp_threadman_set_realtime(int on);

static void wait_exit(const char *msg) {
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    printf("%s\nTekan + untuk keluar.\n", msg);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
}

static int g_vk;          /* Vulkan aktif (konsol teks sudah ditutup) */
static PadState g_pad;

/* config.ini di folder game; dibuat dengan nilai bawaan bila belum ada. */
static int g_want_video = 1, g_want_vsync = 0, g_want_sharpen = 1;

static int g_want_profile, g_want_paralel = 1;
extern int psp_ge_cek;                       /* hle/ge_cek.c */

static void load_config(void) {
    int scale = 3, texscale = 2, profil = 1, cek = 1;
    FILE *f = fopen(DIR "config.ini", "r");
    if (f) {
        char line[128];
        int v;
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, " resolusi = %d", &v) == 1) scale = v;
            if (sscanf(line, " filter_tekstur = %d", &v) == 1) texscale = v;
            if (sscanf(line, " video = %d", &v) == 1) g_want_video = v;
            if (sscanf(line, " vsync = %d", &v) == 1) g_want_vsync = v != 0;
            if (sscanf(line, " profil = %d", &v) == 1) profil = v != 0;
            if (sscanf(line, " cek_paralel = %d", &v) == 1) cek = v != 0;
            if (sscanf(line, " paralel = %d", &v) == 1) g_want_paralel = v != 0;
            if (sscanf(line, " penajaman_video = %d", &v) == 1) g_want_sharpen = v != 0;
        }
        fclose(f);
    } else if ((f = fopen(DIR "config.ini", "w")) != NULL) {
        fputs("# Resolusi gambar, kelipatan 480x272 PSP: 1, 2, 3 atau 4.\n"
              "# Berlaku sama di handheld dan dock.\n"
              "# Makin besar makin berat (2x = 4 kali lebih banyak piksel).\n"
              "resolusi=3\n"
              "# Filter tekstur supaya gambar tidak buram: 1 = mati, 2 atau 4 (lebih halus, lebih berat).\n"
              "filter_tekstur=2\n"
              "# video=1: cutscene diputar (A, B atau + untuk melewati). 0: semua dilewati.\n"
              "video=1\n"
              "# penajaman_video=1: garis tepi video dipertegas. 0: apa adanya.\n"
              "penajaman_video=1\n"
              "# vsync=0: tempo diatur jam game saja. 1: tampilan menunggu layar.\n"
              "vsync=0\n"
              "# profil=1: catat fungsi mana yang memakan waktu CPU ke profil.txt. 0: mati.\n"
              "profil=1\n"
              "# paralel=1: menggambar di core lain (lebih lancar). 0: cara lama, satu core (bila ada crash/glitch).\n"
              "paralel=1\n"
              "# cek_paralel=1: hanya saat paralel=0, perkirakan di log hemat bila paralel dinyalakan. 0: mati.\n"
              "cek_paralel=1\n", f);
        fclose(f);
    }
    psp_render_set_scale(scale);
    psp_vk_set_texture_scale(texscale);
    fprintf(stderr, "config: filter_tekstur %d\n", texscale);
    fprintf(stderr, "config: resolusi %d, vsync %d\n", psp_render_scale(), g_want_vsync);
    g_want_profile = profil;
    psp_ge_cek = cek && !g_want_paralel;
    if (psp_ge_cek) fprintf(stderr, "paralel: pengecek aktif\n");
}

extern void (*dsw_play_movie)(void);
extern int dsw_cam_mode;
extern int dsw_cheat_lp, dsw_cheat_bp, dsw_cheat_tension, dsw_cheat_ammo, dsw_cheat_skill, dsw_cheat_regen_ammo, dsw_cheat_cooldown, dsw_cheat_exp;

/* "true" (huruf besar/kecil bebas) menyalakan; "1" dari berkas lama juga diterima. */
static int is_true(const char *w) { return !strcasecmp(w, "true") || !strcmp(w, "1"); }

/* money: uang pemain ada di *(0x08C38DE8) + 0x4C (dibaca fungsi GetMoney game);
 * batas game 99999999. Ditahan tiap frame selama cheat aktif. */
static int cheat_money;
static void apply_money(void) {
    if (cheat_money <= 0) return;
    const uint32_t state = psp_read32(0x08C38DE8u);
    if (state >= 0x08800000u && state < 0x09FE0000u)
        psp_write32(state + 0x4C, (uint32_t)(cheat_money > 99999999 ? 99999999 : cheat_money));
}

/* all_parts_in_inventory: diperiksa sekitar sekali sedetik, agar berlaku juga setelah
 * memuat save. Hasilnya ikut tersimpan bila game disimpan. */
static int cheat_unlock, cheat_shop, cheat_skills, cheat_partners, cheat_mastery, cheat_core;
static void apply_unlock(void) {
    static unsigned tick;
    if (++tick % 60) return;
    int n;
    if (cheat_unlock && (n = dsw_unlock_parts())) fprintf(stderr, "cheat: all_parts_in_inventory menambah %d\n", n);
    if (cheat_shop && (n = dsw_unlock_shop())) fprintf(stderr, "cheat: unlock_all_in_shop membuka %d\n", n);
    if (cheat_skills && (n = dsw_unlock_skills())) fprintf(stderr, "cheat: unlock_all_skills menambah %d\n", n);
    if (cheat_partners && (n = dsw_unlock_partners())) fprintf(stderr, "cheat: unlock_all_partners menambah %d\n", n);
    if (cheat_mastery && (n = dsw_max_mastery())) fprintf(stderr, "cheat: max_all_weapon_mastery menaikkan %d\n", n);
    if (cheat_core && (n = dsw_unlock_core_slots())) fprintf(stderr, "cheat: unlock_all_slot_core mengubah %d LBX\n", n);
}

static int persen(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

/* cheat.ini di folder game; dibuat (semua mati) bila belum ada. */
static void load_cheats(void) {
    FILE *f = fopen(DIR "cheat.ini", "r");
    if (f) {
        char line[128];
        int v;
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, " regen_health = %d", &v) == 1) dsw_cheat_lp = persen(v);
            if (sscanf(line, " regen_battery = %d", &v) == 1) dsw_cheat_bp = persen(v);
            if (sscanf(line, " regen_skill = %d", &v) == 1) dsw_cheat_skill = persen(v);
            if (sscanf(line, " regen_ammo = %d", &v) == 1) dsw_cheat_regen_ammo = persen(v);
            if (sscanf(line, " regen_cooldown = %d", &v) == 1) dsw_cheat_cooldown = persen(v);
            char word[8];
            if (sscanf(line, " money = %d", &v) == 1) cheat_money = v;
            if (sscanf(line, " exp_multiplier = %d", &v) == 1) dsw_cheat_exp = v < 0 ? 0 : v > 1000 ? 1000 : v;
            if (sscanf(line, " max_all_weapon_mastery = %7s", word) == 1) cheat_mastery = is_true(word);
            if (sscanf(line, " unlock_all_slot_core = %7s", word) == 1) cheat_core = is_true(word);
            if (sscanf(line, " all_parts_in_inventory = %7s", word) == 1) cheat_unlock = is_true(word);
            if (sscanf(line, " unlock_all_in_shop = %7s", word) == 1) cheat_shop = is_true(word);
            if (sscanf(line, " unlock_all_skills = %7s", word) == 1) cheat_skills = is_true(word);
            if (sscanf(line, " unlock_all_partners = %7s", word) == 1) cheat_partners = is_true(word);
            if (sscanf(line, " unlimited_tension = %7s", word) == 1) dsw_cheat_tension = is_true(word);
            if (sscanf(line, " unlimited_ammo = %7s", word) == 1) dsw_cheat_ammo = is_true(word);
        }
        fclose(f);
    } else if ((f = fopen(DIR "cheat.ini", "w")) != NULL) {
        fputs("# Cheat. Dibaca saat game dibuka.\n"
              "# money: uang dibuat tetap sebesar angka ini, misalnya money=99999999. false = mati.\n"
              "money=false\n"
              "# exp_multiplier: EXP karakter dan EXP senjata yang didapat dikali angka ini (2-1000). false = mati.\n"
              "exp_multiplier=false\n"
              "# max_all_weapon_mastery: true = penguasaan semua jenis senjata 25 partner jadi maksimum (ikut tersimpan).\n"
              "max_all_weapon_mastery=false\n"
              "# unlock_all_slot_core: true = core box semua LBX yang dimiliki jadi ukuran L (ikut tersimpan).\n"
              "unlock_all_slot_core=false\n"
              "# all_parts_in_inventory: true = senjata, part inti, dan part LBX (sampai inventaris penuh) diberikan (ikut tersimpan).\n"
              "all_parts_in_inventory=false\n"
              "# unlock_all_in_shop: true = semua part dan item dibuka di toko, tetap harus dibeli (ikut tersimpan).\n"
              "unlock_all_in_shop=false\n"
              "# unlock_all_skills: semua partner menguasai semua jurus. unlock_all_partners: 25 partner beserta LBX-nya.\n"
              "unlock_all_skills=false\n"
              "unlock_all_partners=false\n"
              "# regen_health, regen_battery, regen_skill (C Gauge untuk jurus): persen dari nilai maksimum yang pulih tiap detik (pemain), 0-100.\n"
              "# Misalnya regen_health=2 = 2% dari health maksimum per detik. 0 = mati.\n"
              "regen_health=0\n"
              "regen_battery=0\n"
              "regen_skill=0\n"
              "# regen_ammo: persen dari isi magasin yang kembali tiap detik (senjata pemain), 0-100, minimal 1 peluru.\n"
              "regen_ammo=0\n"
              "# regen_cooldown: persen bar isi ulang jurus yang pulih tambahan tiap detik (pemain), 0-100.\n"
              "regen_cooldown=0\n"
              "# unlimited_tension, unlimited_ammo: true = tidak berkurang (berlaku juga untuk musuh), false = mati.\n"
              "unlimited_tension=false\n"
              "unlimited_ammo=false\n", f);
        fclose(f);
    }
    fprintf(stderr, "cheat: money %d, all_parts_in_inventory %s, unlock_all_skills %s, unlock_all_partners %s\n", cheat_money,
            cheat_unlock ? "true" : "false", cheat_skills ? "true" : "false", cheat_partners ? "true" : "false");
    fprintf(stderr, "cheat: unlock_all_in_shop %s\n", cheat_shop ? "true" : "false");
    fprintf(stderr, "cheat: exp_multiplier %d, max_all_weapon_mastery %s, unlock_all_slot_core %s\n", dsw_cheat_exp,
            cheat_mastery ? "true" : "false", cheat_core ? "true" : "false");
    fprintf(stderr, "cheat: regen_health %d%%/detik, regen_battery %d%%/detik, unlimited_tension %s, unlimited_ammo %s, regen_skill %d%%/detik, regen_ammo %d%%/detik, regen_cooldown %d%%/detik\n", dsw_cheat_lp, dsw_cheat_bp,
            dsw_cheat_tension ? "true" : "false", dsw_cheat_ammo ? "true" : "false", dsw_cheat_skill, dsw_cheat_regen_ammo, dsw_cheat_cooldown);
}

/* L + R + Minus: simpan memori PSP ke dump<n>.bin untuk mencari bug gambar. Isinya
 * data game, jadi jangan dibagikan ke umum. */
static void dump_memory(void) {
    static int n;                 /* dump1.bin, dump2.bin, ... supaya bisa dibandingkan */
    psp_ge_selesaikan();
    char path[256];
    snprintf(path, sizeof path, DIR "dump%d.bin", ++n);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(psp_mem.vram, 1, PSP_VRAM_SIZE, f);
    fwrite(psp_mem.ram, 1, PSP_RAM_SIZE, f);
    fclose(f);
    fprintf(stderr, "dump: dump%d.bin, fb %08X stride %u fmt %d\n", n,
            (unsigned)psp_display_framebuffer(), (unsigned)psp_display_stride(), psp_display_format());
}

/* Sekali per sesi: memori PSP saat macet, untuk mencari data yang rusak. */
static void dump_hang(void) {
    static int done;
    if (done++) return;
    FILE *f = fopen(DIR "macet.bin", "wb");
    if (!f) return;
    fwrite(psp_mem.vram, 1, PSP_VRAM_SIZE, f);
    fwrite(psp_mem.ram, 1, PSP_RAM_SIZE, f);
    fclose(f);
    fprintf(stderr, "MACET: memori disimpan ke macet.bin\n");
}

/* ---- pencatat macet ---------------------------------------------------------- */

static volatile unsigned g_beat;          /* naik tiap frame */
static volatile int g_in_present, g_in_video, g_watch_run;
static int g_video_di_jendela;    /* untuk alat ukur */
static Thread g_watch;

/* Bila 5 detik tidak ada frame baru, catat di mana program berada. Dua contoh
 * berjarak satu detik: ra yang sama = putaran tanpa henti di kode yang sama. */
static void watchdog(void *arg) {
    (void)arg;
    unsigned last = 0, still = 0;
    while (g_watch_run) {
        svcSleepThread(1000000000ll);
        if (g_beat != last || g_in_video || !appletMainLoop()) { last = g_beat; still = 0; continue; }
        ++still;
        if (still == 5 || still == 6) {
            const uint32_t *r = psp_cpu.r;
            fprintf(stderr, "MACET %us: %s%s, ra %08X sp %08X a0 %08X a1 %08X v0 %08X s0 %08X\n", still,
                    g_in_present ? "saat menampilkan" : psp_ge_menunggu ? "menunggu penggambar" : "di kode game", psp_vk_waiting ? " (menunggu GPU)" : "",
                    r[PSP_REG_RA], r[PSP_REG_SP], r[PSP_REG_A0], r[PSP_REG_A1], r[PSP_REG_V0], r[PSP_REG_S0]);
            if (still == 6) {
                psp_hle_dump_recent(stderr);
                for (int i = 0; i < 32; i += 8)
                    fprintf(stderr, "MACET r%02d: %08X %08X %08X %08X %08X %08X %08X %08X\n", i, r[i], r[i + 1],
                            r[i + 2], r[i + 3], r[i + 4], r[i + 5], r[i + 6], r[i + 7]);
                if (!g_in_present) dump_hang();
            }
        }
    }
}

static void watchdog_stop(void) {
    if (!g_watch_run) return;
    g_watch_run = 0;
    threadWaitForExit(&g_watch);
    threadClose(&g_watch);
}

static void watchdog_start(void) {
    g_watch_run = 1;
    if (R_FAILED(threadCreate(&g_watch, watchdog, NULL, NULL, 0x8000, 0x2A, -2)) || R_FAILED(threadStart(&g_watch)))
        g_watch_run = 0;
    else atexit(watchdog_stop);
}

unsigned psp_ge_list_ms(void);
static u64 present_ns;             /* waktu di vkp_present */

/* Satu baris tiap ~5 detik: berapa frame per detik yang benar-benar tampil. */
/* Sisa heap utama game (penunjuknya di 08C3AE4C: +12 awal, +16 ukuran; tiap blok terpakai
 * bertanda AA55 di +26, +25 = 1, +20 = heapnya). Kalau habis, game macet. */
static void log_game_heap(void) {
    const uint32_t heap = psp_read32(0x08C3AE4Cu);
    const uint32_t end_ram = PSP_RAM_BASE + PSP_RAM_SIZE;
    if (heap < 0x08800000u || heap >= end_ram - 32 || (heap & 3u)) return;
    const uint32_t start = psp_read32(heap + 12), size = psp_read32(heap + 16);
    if (start < 0x08800000u || size > end_ram - start) return;
    uint32_t used = 0;
    for (uint32_t h = start & ~15u; h + 32 <= start + size; h += 16)
        if (psp_read16(h + 26) == 0xAA55u && psp_read32(h + 20) == heap && psp_read8(h + 25) == 1)
            used += psp_read32(h);
    if (used <= size)
        fprintf(stderr, "memori game: terpakai %u KB, sisa %u KB dari %u KB\n", used >> 10, (size - used) >> 10,
                size >> 10);
}

static void log_speed(void) {
    static u64 since;
    static unsigned frames, fresh, gap_ms;
    static uint32_t last_fb;
    static u64 flipped;
    const u64 now = armGetSystemTick();
    /* Layar ditampilkan tiap vblank walau game belum selesai menggambar; yang terasa
     * adalah seberapa sering game berganti framebuffer. */
    const uint32_t fb = psp_display_framebuffer();
    if (fb != last_fb) {
        const unsigned g = flipped ? (unsigned)(armTicksToNs(now - flipped) / 1000000u) : 0;
        if (g > gap_ms) gap_ms = g;
        last_fb = fb;
        flipped = now;
        fresh++;
    }
    if (!since) since = now;
    frames++;
    const u64 ms = armTicksToNs(now - since) / 1000000u;
    if (ms >= 5000) {
        unsigned count = 0, filter_ms = 0;
        if (vkp_gpu()) psp_vk_filter_stats(&count, &filter_ms);
        fprintf(stderr, "perf: %.1f fps tampil, %.1f gambar baru/detik, jeda terlama %u ms, filter tekstur %u kali %u ms\n",
                frames * 1000.0 / (double)ms, fresh * 1000.0 / (double)ms, gap_ms, count, filter_ms);
        /* Ke mana waktunya habis. Daftar gambar sudah termasuk filter dan sebagian tunggu GPU. */
        if (g_want_paralel)
            fprintf(stderr, "beban: game menunggu penggambar %u ms (daftar gambar dikerjakan di core lain)\n",
                    psp_ge_tunggu_ms());
        fprintf(stderr, "beban: dari %u ms, daftar gambar %u ms, tunggu GPU %u ms, tampilkan %u ms\n",
                (unsigned)ms, psp_ge_list_ms(), vkp_gpu() ? psp_vk_wait_ms() : 0u,
                (unsigned)(present_ns / 1000000u));
        if (vkp_gpu()) fprintf(stderr, "beban: filter dari simpanan %u kali, gambar digabung %u\n", psp_vk_filter_hits(),
                               psp_vk_merged());
        log_game_heap();
        unsigned read_ms, read_kb;
        psp_io_read_stats(&read_ms, &read_kb);
        fprintf(stderr, "beban: baca SD %u KB dalam %u ms, detik ke-%u\n", read_kb, read_ms,
                (unsigned)(armTicksToNs(now) / 1000000000u));
        /* "berat" = di bawah ~29 gambar/detik; jendela berisi video tidak dihitung. */
        prof_window(!g_video_di_jendela && fresh * 1000u < ms * 29u);
        g_video_di_jendela = 0;
        present_ns = 0;
        since = now;
        frames = fresh = gap_ms = 0;
    }
}

/* ---- cutscene ---------------------------------------------------------------- */

static uint64_t video_usec(void) { return armTicksToNs(armGetSystemTick()) / 1000u; }
static void video_sleep(uint64_t us) { svcSleepThread((s64)us * 1000); }

#define VIDEO_SKIP (HidNpadButton_A | HidNpadButton_B | HidNpadButton_Plus)

static int video_stop(void) {
    if (!appletMainLoop()) return 1;
    padUpdate(&g_pad);
    return (padGetButtonsDown(&g_pad) & VIDEO_SKIP) != 0;
}

/* Dipanggil pengganti pemutar video game. Video yang dimaksud = kepala PSMF yang
 * terakhir dibaca game dari disc; tiap pembacaan diputar paling banyak sekali.
 * Game diam selama video berjalan, lalu jamnya dilanjutkan tanpa melompat. */
static void play_movie(void) {
    static unsigned done;
    int64_t at;
    const unsigned reads = psp_io_psmf_read(&at);
    if (!g_want_video || reads == done) return;
    done = reads;
    static const video_io io = { vkp_video, audio_video_write, audio_video_queued,
                                 video_usec, video_sleep, video_stop };
    psp_ge_selesaikan();      /* layar dipakai video */
    g_video_di_jendela = 1;
    fprintf(stderr, "video: putar, posisi disc %lld\n", (long long)at);
    g_in_video = 1;
    psp_threadman_set_realtime(0);
    padUpdate(&g_pad);
    video_stats st = { 0, 0, 0 };
    const int shown = video_play(DIR "Danball-Senki.iso", (long long)at, g_want_sharpen, &io, &st);
    audio_video_stop();
    fprintf(stderr, "video: selesai, %d frame, %d dilompati, jeda terlama %u ms, penajaman %u us/frame\n",
            shown, st.skipped, st.gap_ms, st.sharpen_us);
    /* Tombol untuk melewati jangan sampai terbaca game. */
    while (appletMainLoop() && (padGetButtons(&g_pad) & VIDEO_SKIP)) {
        svcSleepThread(10000000);
        padUpdate(&g_pad);
    }
    psp_threadman_set_realtime(1);
    ukur_ulang();             /* video bukan bagian dari beban game */
    g_in_video = 0;
}

static void quit_game(void) {
    exit(0);                  /* vkp_shutdown lewat atexit */
}

/* Tombol Switch -> bit sceCtrl. Posisi tombol sama dengan PSP: A=lingkaran (OK di game
 * Jepang), B=silang, X=segitiga, Y=kotak. Stik kiri = analog. ZL/ZR dan stik kanan
 * kiri/kanan = tombol arah kiri/kanan; di battle mode d-pad dipilih otomatis (ZL/ZR ganti
 * target, stik kanan putar kamera). Tekan stik kanan = SELECT (ganti sudut kamera). */

/* Arah gerak di game halus 360 derajat, tetapi tiap sumbu analog punya zona mati
 * sendiri (64 satuan dari tengah) yang dibuang dulu. Kalau nilai stik diteruskan apa
 * adanya, arah jadi membelok ke sumbu dan lingkaran tersendat. Jadi zona mati itu
 * ditambahkan per sumbu (64 + komponen arah * 63), sehingga sisa yang dibaca game
 * tepat searah stik. Kuat dorongan hanya dua: jalan atau lari, dengan batas masuk dan
 * keluar yang berbeda supaya tidak bergetar. */
static void map_stick(int32_t sx, int32_t sy, uint8_t *ax, uint8_t *ay) {
    static int on, run;
    const float x = (float)sx / 32767.0f, y = -(float)sy / 32767.0f;   /* PSP: bawah = + */
    const float r = sqrtf(x * x + y * y);
    *ax = *ay = 128;
    on = r >= (on ? 0.28f : 0.35f);
    if (!on) { run = 0; return; }
    run = r >= (run ? 0.55f : 0.65f);
    const float m = run ? 63.0f : 39.0f;                              /* 39 = jalan */
    const float c[2] = { x / r, y / r };
    uint8_t *const out[2] = { ax, ay };
    for (int i = 0; i < 2; i++) {
        const float e = fabsf(c[i]) * m;
        if (e < 0.5f) continue;
        const int off = (int)lrintf(64.0f + e);
        *out[i] = (uint8_t)(c[i] < 0 ? 128 - off : 128 + off);
    }
}

static void feed_pad(void) {
    static const struct { u64 nx; uint32_t psp; } map[] = {
        { HidNpadButton_Minus, 0x0001 }, { HidNpadButton_Plus,  0x0008 },
        { HidNpadButton_Up,    0x0010 }, { HidNpadButton_Right, 0x0020 },
        { HidNpadButton_Down,  0x0040 }, { HidNpadButton_Left,  0x0080 },
        { HidNpadButton_L,     0x0100 }, { HidNpadButton_R,     0x0200 },
        { HidNpadButton_X,     0x1000 }, { HidNpadButton_A,     0x2000 },
        { HidNpadButton_B,     0x4000 }, { HidNpadButton_Y,     0x8000 },
    };
    const u64 held = padGetButtons(&g_pad);
    uint32_t bits = 0;
    for (unsigned i = 0; i < sizeof map / sizeof map[0]; i++)
        if (held & map[i].nx) bits |= map[i].psp;
    /* Battle: stik kanan selalu memutar kamera, ZL/ZR selalu mengganti target. */
    if (held & HidNpadButton_ZL) bits |= 0x0080;
    if (held & HidNpadButton_ZR) bits |= 0x0020;
    const HidAnalogStickState cam = padGetStickPos(&g_pad, 1);
    dsw_cam_mode = 1;
    if (cam.x < -16000 || cam.x > 16000) {
        dsw_cam_mode = 2;
        bits &= ~0x00A0u;
        bits |= cam.x < 0 ? 0x0080 : 0x0020;
    }
    if (held & HidNpadButton_StickR) bits |= 0x0001;

    const HidAnalogStickState s = padGetStickPos(&g_pad, 0);
    uint8_t ax, ay;
    map_stick(s.x, s.y, &ax, &ay);
    psp_ctrl_set(bits, ax, ay);
}

/* Satu frame: tampilkan, lalu cek tombol keluar (+ dan - bersamaan). */
static void frame(int stopped) {
    if (!appletMainLoop()) quit_game();
    padUpdate(&g_pad);
    const u64 held = padGetButtons(&g_pad);
    if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) quit_game();
    const u64 combo = HidNpadButton_L | HidNpadButton_R | HidNpadButton_Minus;
    if ((held & combo) == combo && (padGetButtonsDown(&g_pad) & combo)) dump_memory();
    feed_pad();
    g_beat++;
    /* Tampilkan hanya bila game berganti framebuffer, atau tiap 100 ms sebagai penjaga.
     * vkp_present yang dipanggil tiap vblank menunggu layar ~16 ms; begitu game tertinggal,
     * vblank berikutnya sudah jatuh tempo lagi sehingga game hampir tidak kebagian CPU
     * (terukur: tampil 4,9 dari 5 detik, transisi menu molor beberapa detik). */
    static uint32_t shown_fb;
    static u64 shown_at;
    const uint32_t fb = psp_display_framebuffer();
    const u64 t0 = armGetSystemTick();
    u64 d = 0;
    if (stopped || fb != shown_fb || armTicksToNs(t0 - shown_at) >= 100000000ull) {
        psp_ge_selesaikan();   /* penggambar hanya dipakai satu thread */
        g_in_present = 1;
        vkp_present(stopped);
        d = armTicksToNs(armGetSystemTick() - t0);
        present_ns += d;
        g_in_present = 0;
        shown_fb = fb;
        shown_at = t0;
    }
    if (!stopped) {
        log_speed();
        ukur_frame(psp_display_framebuffer(), d);
    }
}

static void on_vblank(void) { apply_money(); apply_unlock(); frame(0); }

void psp_unimplemented(uint32_t addr, const char *what) {
    fprintf(stderr, "UNIMPLEMENTED at 0x%08X: %s\n", addr, what);
    if (g_vk) for (;;) frame(1);      /* layar merah sampai pemain keluar */
    exit(3);
}

/* Catat keadaan CPU dan simpan memori, supaya penyebab panggilan salah bisa dilacak. */
static void crash_report(uint32_t addr) {
    const uint32_t *r = psp_cpu.r;
    const uint32_t sp = r[PSP_REG_SP];
    fprintf(stderr, "panggilan salah ke 0x%08X: ra %08X a0 %08X a1 %08X a2 %08X a3 %08X v0 %08X\n",
            addr, r[PSP_REG_RA], r[PSP_REG_A0], r[PSP_REG_A1], r[PSP_REG_A2], r[PSP_REG_A3], r[PSP_REG_V0]);
    fprintf(stderr, "  s0 %08X s1 %08X s2 %08X s3 %08X sp %08X\n  tumpukan:",
            r[PSP_REG_S0], r[PSP_REG_S1], r[PSP_REG_S2], r[PSP_REG_S3], sp);
    for (uint32_t i = 0, n = 0; i < 256 && n < 24 && sp + i * 4 < PSP_RAM_BASE + PSP_RAM_SIZE; i++) {
        const uint32_t w = psp_read32(sp + i * 4);
        if (w >= 0x08804000u && w < 0x08E00000u && !(w & 3)) { fprintf(stderr, " %08X", w); n++; }
    }
    fputc('\n', stderr);
}

/* Panggilan ke alamat 0 (penunjuk fungsi kosong): beberapa kali pertama dilewati dengan
 * hasil 0 supaya permainan bisa lanjut; isinya dicatat untuk mencari akar masalahnya.
 * Ini penambal sementara, bukan perbaikan. */
static void unknown_call(uint32_t addr) {
    static int skipped;
    crash_report(addr);
    if (!skipped) dump_memory();
    if (addr == 0 && ++skipped <= 16) { psp_cpu.r[PSP_REG_V0] = 0; return; }
    psp_unimplemented(addr, "panggilan ke alamat tak dikenal");
}

static int load_elf(const char *path, uint32_t *end) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    unsigned char *b = malloc(8u << 20);
    size_t n = b ? fread(b, 1, 8u << 20, f) : 0;
    fclose(f);
    if (n < 52 || memcmp(b, "\x7f" "ELF", 4)) { free(b); return -1; }
    uint32_t phoff;
    memcpy(&phoff, b + 28, 4);
    for (int i = 0; i < b[44]; i++) {
        uint32_t p[8];
        if ((size_t)phoff + 32u * (i + 1) > n) break;
        memcpy(p, b + phoff + 32 * i, 32);
        if (p[0] != 1) continue;
        if ((size_t)p[1] + p[4] > n || psp_mem_write_block(p[2], b + p[1], p[4])) {
            free(b);
            return -1;
        }
        if (p[2] + p[5] > *end) *end = p[2] + p[5];
    }
    free(b);
    return 0;
}

/* Log ditampung di memori dan ditulis ke SD oleh thread lain. Menulis langsung dari thread
 * game menahan permainan puluhan ms tiap laporan, dan dua thread yang menulis tanpa
 * penampung bisa merusak isi log. */
static FILE *g_log;
static Thread g_log_thread;
static volatile int g_log_jalan;

static void tulis_log(void *arg) {
    (void)arg;
    while (g_log_jalan) {
        svcSleepThread(500000000ll);
        fflush(g_log);
    }
}

static void log_henti(void) {
    if (!g_log_jalan) return;
    g_log_jalan = 0;
    threadWaitForExit(&g_log_thread);
    threadClose(&g_log_thread);
    fflush(g_log);
}

static void log_mulai(void) {
    static char tampung[64 * 1024];
    if (!freopen(DIR "Danball-Senki.log", "w", stderr)) return;
    g_log = stderr;
    g_log_jalan = 1;
    if (R_SUCCEEDED(threadCreate(&g_log_thread, tulis_log, NULL, NULL, 0x8000, 0x2D, 2))) {
        if (R_SUCCEEDED(threadStart(&g_log_thread))) {
            setvbuf(stderr, tampung, _IOFBF, sizeof tampung);
            atexit(log_henti);        /* didaftar paling awal, jadi jalan paling akhir */
            return;
        }
        threadClose(&g_log_thread);
    }
    g_log_jalan = 0;
    setvbuf(stderr, NULL, _IONBF, 0);
}

int main(void) {
    consoleInit(NULL);
    log_mulai();
    crash_init(DIR "crash.bin");
    printf("Danball Senki W - uji boot\n");
    consoleUpdate(NULL);

    uint32_t end = 0;
    if (psp_mem_init() != 0) {
        wait_exit("Memori kurang. Buka lewat game sambil menahan R.");
    } else if (load_elf(DIR "EBOOT.elf", &end) != 0) {
        wait_exit("Tidak bisa membaca " DIR "EBOOT.elf");
    } else {
        setenv("PES6_DISC_ISO", DIR "Danball-Senki.iso", 1);   /* dibaca psp_io_init */
        psp_hle_init();
        psp_io_set_root(DIR "disc_root");
        psp_sysmem_set_range((end + 0xFF) & ~0xFFu, 0);
        psp_cpu_reset();
        psp_recomp_register();
        psp_ovl_init(unknown_call);
        psp_cpu.r[26] = 0x087F0000;
        psp_cpu.r[27] = 0x087F1000;
        psp_cpu.r[28] = 0x08DDDA30;   /* gp, dari module info */
        psp_cpu.r[29] = 0x09FFF000;
        psp_cpu.r[31] = 0;
        load_config();
        load_cheats();
        consoleExit(NULL);            /* jendela dipakai Vulkan */
        if (vkp_init(1, g_want_vsync)   /* selalu GPU; CPU hanya bila GPU gagal */ != 0) {
            vkp_shutdown();
            consoleInit(NULL);
            wait_exit("Vulkan gagal. Lihat Danball-Senki.log.");
            consoleExit(NULL);
            return 1;
        }
        g_vk = 1;
        atexit(vkp_shutdown);
        audio_start();
        atexit(audio_stop);
        padConfigureInput(1, HidNpadStyleSet_NpadStandard);
        padInitializeDefault(&g_pad);
        psp_set_vblank_hook(on_vblank);
        rpool_start();
        if (g_want_paralel) {
            atexit(psp_ge_paralel_henti);      /* jalan lebih dulu daripada vkp_shutdown */
            g_want_paralel = psp_ge_paralel_mulai();
        }
        fprintf(stderr, "gambar: %s\n", g_want_paralel ? "di core lain (paralel=1)" : "di core game (paralel=0)");
        dsw_play_movie = play_movie;
        watchdog_start();
        if (g_want_profile) prof_start(DIR "profil.txt");
        psp_dispatch(0x08806480);
        psp_threadman_set_realtime(1);   /* jam game = jam nyata: suara tidak putus */
        psp_threadman_run();
        psp_hle_dump_recent(stderr);
        for (;;) frame(1);
    }
    consoleExit(NULL);
    return 0;
}
