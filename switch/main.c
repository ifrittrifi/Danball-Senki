/* Program uji Switch: menjalankan kode hasil terjemahan dan mencatat ke Danball-Senki.log. */
#include <psprecomp/cpu.h>
#include <psprecomp/mem.h>
#include <psprecomp/hle.h>
#include <psprecomp/dispatch.h>
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vk_present.h"
#include "audio.h"
#include "rpool.h"
#include <psprecomp/overlay.h>

#define DIR "sdmc:/switch/Danball-Senki/"

void psp_recomp_register(void);
void psp_threadman_run(void);
void psp_ctrl_set(uint32_t buttons, uint8_t ax, uint8_t ay);
void psp_set_vblank_hook(void (*fn)(void));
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

static void quit_game(void) {
    exit(0);                  /* vkp_shutdown lewat atexit */
}

/* Tombol Switch -> bit sceCtrl. Posisi tombol sama dengan PSP: A=lingkaran (OK di game
 * Jepang), B=silang, X=segitiga, Y=kotak. Stik kiri = analog. */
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
    const HidAnalogStickState s = padGetStickPos(&g_pad, 0);
    psp_ctrl_set(bits, (uint8_t)((s.x + 32768) >> 8), (uint8_t)((32767 - s.y) >> 8));
}

/* Satu frame: tampilkan, lalu cek tombol keluar (+ dan - bersamaan). */
static void frame(int stopped) {
    if (!appletMainLoop()) quit_game();
    padUpdate(&g_pad);
    const u64 held = padGetButtons(&g_pad);
    if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) quit_game();
    feed_pad();
    vkp_present(stopped);
}

static void on_vblank(void) { frame(0); }

void psp_unimplemented(uint32_t addr, const char *what) {
    fprintf(stderr, "UNIMPLEMENTED at 0x%08X: %s\n", addr, what);
    if (g_vk) for (;;) frame(1);      /* layar merah sampai pemain keluar */
    exit(3);
}

static void unknown_call(uint32_t addr) { psp_unimplemented(addr, "panggilan ke alamat tak dikenal"); }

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

int main(void) {
    consoleInit(NULL);
    if (freopen(DIR "Danball-Senki.log", "w", stderr)) setvbuf(stderr, NULL, _IONBF, 0);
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
        consoleExit(NULL);            /* jendela dipakai Vulkan */
        if (vkp_init() != 0) {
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
        psp_dispatch(0x08806480);
        psp_threadman_set_realtime(1);   /* jam game = jam nyata: suara tidak putus */
        psp_threadman_run();
        psp_hle_dump_recent(stderr);
        for (;;) frame(1);
    }
    consoleExit(NULL);
    return 0;
}
