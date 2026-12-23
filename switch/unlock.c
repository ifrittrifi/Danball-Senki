/* Tata letak (dari rekompilasi Danball Senki W 1.02):
 *   state = *(0x08C38DE8)
 *   part LBX  : 5 jenis, tiap jenis 0x2A00 byte mulai state+0x3D5C; 255 rekaman
 *               inventaris 32 byte (+81 rekaman yang terpasang di LBX).
 *               master 44 byte: *(0x08C38CD8), jumlah *(0x08C38CDC);
 *               u16 id (digit terakhir = jenis), u16 id dasar, +8 u16 nama.
 *   part inti : state+478,  {jumlah, penanda} x *(0x08C38CFC)
 *   senjata   : state+1278, {jumlah, penanda} x *(0x08C38CEC) */
#include <stdint.h>
#include <string.h>
#include "psprecomp/mem.h"
#include "unlock.h"

#define SLOTS 255

static int ram_ptr(uint32_t a) { return a >= 0x08800000u && a < 0x09FE0000u; }

static int give_counts(uint32_t at, uint32_t n, uint32_t max) {
    if (n > max) return 0;
    int added = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (psp_read8(at + 2 * i + 1) & 1) continue;
        if (!psp_read8(at + 2 * i)) psp_write8(at + 2 * i, 1);
        psp_write8(at + 2 * i + 1, psp_read8(at + 2 * i + 1) | 1);
        added++;
    }
    return added;
}

int dsw_unlock_parts(void) {
    const uint32_t state = psp_read32(0x08C38DE8u);
    const uint32_t tab = psp_read32(0x08C38CD8u), n = psp_read32(0x08C38CDCu);
    if (!ram_ptr(state) || !ram_ptr(tab) || n == 0 || n > 20000) return 0;

    int added = give_counts(state + 478, psp_read32(0x08C38CFCu), 400) +
                give_counts(state + 1278, psp_read32(0x08C38CECu), 1575);

    static uint32_t pick[65536];            /* nama -> id yang diberikan */
    static uint8_t have[65536];
    static uint16_t name_of[65536];         /* id -> nama */
    memset(name_of, 0, sizeof name_of);
    for (uint32_t i = 0; i < n; i++)
        name_of[psp_read16(tab + 44 * i)] = psp_read16(tab + 44 * i + 8);

    for (uint32_t slot = 0; slot < 5; slot++) {
        const uint32_t block = state + 0x3D5Cu + slot * 0x2A00u;
        memset(pick, 0, sizeof pick);
        memset(have, 0, sizeof have);
        for (uint32_t i = 0; i < n; i++) {  /* satu varian dasar per nama */
            const uint32_t r = tab + 44 * i;
            const uint16_t id = psp_read16(r), name = psp_read16(r + 8);
            if (name && id % 10 == slot && psp_read16(r + 2) == id) pick[name] = id;
        }
        uint32_t uid = 0;
        for (uint32_t i = 0; i < SLOTS; i++) {
            const uint32_t at = block + 32 * i, id = psp_read32(at + 4);
            if (!id) continue;
            if (id < 65536) have[name_of[id]] = 1;
            if (psp_read32(at) > uid) uid = psp_read32(at);
        }
        uint32_t next = 0;
        for (uint32_t name = 1; name < 65536; name++) {
            if (!pick[name] || have[name]) continue;
            while (next < SLOTS && psp_read32(block + 32 * next + 4)) next++;
            if (next == SLOTS) break;       /* inventaris penuh */
            const uint32_t at = block + 32 * next;
            psp_write32(at, ++uid);
            psp_write32(at + 4, pick[name]);
            psp_write32(at + 8, 0);
            psp_write32(at + 12, 1);
            psp_write32(at + 16, 0x01000000u);
            psp_write32(at + 20, 0xFFFFFFFFu);
            psp_write32(at + 24, 0x00000FFFu);
            psp_write32(at + 28, 0x00000FFFu);
            added++;
        }
    }
    return added;
}
