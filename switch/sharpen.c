/* Semua hitungan per byte (R, G, B, A sama perlakuannya) supaya bisa divektorkan NEON.
 * Alfa selalu 255 dan tetap 255: bobot tiap rumus berjumlah satu. */
#include "sharpen.h"

#include <string.h>

#define SRC_W (SHARP_W / 2)
#define SRC_H (SHARP_H / 2)
#define KUAT 3                      /* kekuatan penajaman, per 16 */

static inline uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* Bikubik (Catmull-Rom) di posisi seperempat: bobot -9, 111, 29, -3 per 128. */
static inline uint8_t cubic(int far_, int near_, int other, int last) {
    return clamp8((-9 * far_ + 111 * near_ + 29 * other - 3 * last + 64) >> 7);
}

static void upscale(const uint32_t *restrict src, uint32_t *restrict dst) {
    for (int y = 0; y < SHARP_H; y++) {
        const int i = y / 2, step = y & 1 ? 1 : -1;       /* baris terdekat i, lalu ke arah step */
        const uint8_t *r[4];
        for (int k = 0; k < 4; k++) {
            int j = i + (k - 1) * step;
            j = j < 0 ? 0 : j >= SRC_H ? SRC_H - 1 : j;
            r[k] = (const uint8_t *)(src + j * SRC_W);
        }
        uint8_t row[(SRC_W + 4) * 4];                     /* hasil arah tegak, tepi diulang 2 piksel */
        uint8_t *restrict m = row + 8;
        for (int x = 0; x < SRC_W * 4; x++) m[x] = cubic(r[0][x], r[1][x], r[2][x], r[3][x]);
        for (int k = 0; k < 8; k++) {
            row[k] = m[k & 3];
            m[SRC_W * 4 + k] = m[(SRC_W - 1) * 4 + (k & 3)];
        }
        uint8_t *restrict out = (uint8_t *)(dst + y * SHARP_W);
        for (int x = 0; x < SRC_W; x++) {
            for (int c = 0; c < 4; c++) {
                const uint8_t *p = m + x * 4 + c;
                out[x * 8 + c] = cubic(p[4], p[0], p[-4], p[-8]);
                out[x * 8 + 4 + c] = cubic(p[-4], p[0], p[4], p[8]);
            }
        }
    }
}

static void unsharp(const uint32_t *restrict src, uint32_t *restrict dst) {
    const int stride = SHARP_W * 4;
    memcpy(dst, src, (size_t)stride);
    memcpy(dst + (SHARP_H - 1) * SHARP_W, src + (SHARP_H - 1) * SHARP_W, (size_t)stride);
    for (int y = 1; y < SHARP_H - 1; y++) {
        const uint8_t *restrict c = (const uint8_t *)(src + y * SHARP_W);
        uint8_t *restrict o = (uint8_t *)(dst + y * SHARP_W);
        memcpy(o, c, 4);
        memcpy(o + stride - 4, c + stride - 4, 4);
        for (int x = 4; x < stride - 4; x++) {
            const int edge = 4 * c[x] - c[x - 4] - c[x + 4] - c[x - stride] - c[x + stride];
            o[x] = clamp8(c[x] + ((edge * KUAT) >> 4));
        }
    }
}

void sharpen_2x(const uint32_t *src, uint32_t *tmp, uint32_t *dst) {
    upscale(src, tmp);
    unsharp(tmp, dst);
}
