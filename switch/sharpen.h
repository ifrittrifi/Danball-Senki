/* Penajaman video: 480x272 RGBA -> 960x544 (bikubik), lalu tepinya dipertegas. */
#pragma once
#include <stdint.h>

#define SHARP_W 960
#define SHARP_H 544

/* tmp dan dst masing-masing SHARP_W x SHARP_H piksel. */
void sharpen_2x(const uint32_t *src, uint32_t *tmp, uint32_t *dst);
