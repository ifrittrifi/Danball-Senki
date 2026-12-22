// Uji renderer: Vulkan (NVK) lewat MesaBO2-Switch. Layar berubah warna + FPS, tombol + untuk keluar.
#include <switch.h>
#include <cmath>
#include <cstdio>
#include <mesabo2/mesabo2.h>

#define DIR "sdmc:/switch/Danball-Senki/"

int main() {
    if (std::freopen(DIR "vulkan.log", "w", stderr)) std::setvbuf(stderr, nullptr, _IONBF, 0);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    MesaBo2Config cfg{};
    cfg.app_name = "Danball Senki W";
    cfg.vsync = 1;
    cfg.fps_counter = 1;
    MesaBo2Context ctx{};
    const int rc = mesabo2_init(&cfg, &ctx);
    if (rc != 0) {
        std::fprintf(stderr, "mesabo2_init gagal: %d\n", rc);
        return 1;
    }
    std::fprintf(stderr, "GPU: %s, %ux%u\n", ctx.gpu_name, ctx.extent.width, ctx.extent.height);

    float t = 0.0f;
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        MesaBo2Frame f;
        if (mesabo2_begin_frame(&ctx, &f) != 0) continue;
        t += 0.016f;
        mesabo2_clear(&ctx, &f, 0.5f + 0.5f * std::sin(t), 0.2f, 0.5f + 0.5f * std::cos(t), 1.0f);
        if (mesabo2_end_frame(&ctx, &f) < 0) break;
    }
    mesabo2_shutdown(&ctx);
    std::fprintf(stderr, "selesai\n");
    return 0;
}
