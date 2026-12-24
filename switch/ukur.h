/* Alat ukur beban: mencatat ke log ke mana waktu habis. */
#ifndef DSW_UKUR_H
#define DSW_UKUR_H
#include <stdint.h>

/* Panggil sekali tiap frame ditampilkan. present_ns = lama vkp_present frame ini,
 * fb = framebuffer yang sedang tampil. */
void ukur_frame(uint32_t fb, uint64_t present_ns);
/* Buang waktu yang sudah berjalan (misalnya setelah video). */
void ukur_ulang(void);
#endif
