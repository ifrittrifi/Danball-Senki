#ifndef VK_PRESENT_H
#define VK_PRESENT_H

/* Tampilkan framebuffer PSP lewat Vulkan (MesaBO2). Panggil dari satu alur saja. */
int  vkp_init(void);              /* 0 = berhasil */
void vkp_present(int stopped);    /* stopped != 0: layar merah gelap (game berhenti) */
void vkp_shutdown(void);

#endif
