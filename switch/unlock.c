/* Tata letak (dari rekompilasi Danball Senki W 1.02):
 *   state = *(0x08C38DE8)
 *   part LBX  : 5 jenis, tiap jenis 0x2A00 byte mulai state+0x3D5C; 255 rekaman
 *               inventaris 32 byte (+81 rekaman yang terpasang di LBX).
 *               master 44 byte: *(0x08C38CD8), jumlah *(0x08C38CDC);
 *               u16 id (digit terakhir = jenis), u16 id dasar, +8 u16 nama.
 *   part inti : state+478,  {jumlah, penanda} x *(0x08C38CFC)
 *   senjata   : state+1278, {jumlah, penanda} x *(0x08C38CEC)
 *   toko      : 0x170A x {0, penanda} mulai state+0x19E32
 *   jurus     : medan bit di +236 rekaman karakter
 *   karakter  : 43 rekaman 260 byte mulai state+4516; +234 bit 2 = di daftar party,
 *               +235 = nomor LBX-nya. 0..24 adalah partner.
 *   LBX       : 81 rekaman 200 byte mulai state+0x10F5C; +1 bit 5 = dimiliki. */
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

/* Jurus yang sudah dipelajari tiap karakter = medan bit di +236 rekamannya (diatur
 * game di 0882FE08). Topengnya: semua jurus yang dimiliki tokoh utama di save lengkap. */
int dsw_unlock_skills(void) {
    static const uint8_t all[18] = {
        0xFF, 0xFF, 0xFF, 0xFF, 0xFE, 0xFE, 0xFF, 0xFF, 0xFB,
        0xFF, 0xFF, 0xFE, 0xFF, 0xBF, 0xFF, 0x9F, 0xFF, 0x07};
    const uint32_t state = psp_read32(0x08C38DE8u);
    if (!ram_ptr(state) || !ram_ptr(psp_read32(0x08C38CD8u))) return 0;
    if (!(psp_read8(state + 4516 + 234) & 4)) return 0;
    int added = 0;
    for (uint32_t i = 0; i < 25; i++) {
        const uint32_t mask = state + 4516 + 260 * i + 236;
        int changed = 0;
        for (uint32_t j = 0; j < sizeof all; j++) {
            const uint8_t have = psp_read8(mask + j);
            if ((have & all[j]) == all[j]) continue;
            psp_write8(mask + j, have | all[j]);
            changed = 1;
        }
        added += changed;
    }
    return added;
}

int dsw_unlock_partners(void) {
    const uint32_t state = psp_read32(0x08C38DE8u);
    if (!ram_ptr(state) || !ram_ptr(psp_read32(0x08C38CD8u))) return 0;
    /* Tunggu sampai data pemain terisi: tokoh utama sudah ada di daftar party. */
    if (!(psp_read8(state + 4516 + 234) & 4)) return 0;
    int added = 0;
    for (uint32_t i = 1; i < 25; i++) {
        const uint32_t chara = state + 4516 + 260 * i;
        const uint8_t flags = psp_read8(chara + 234);
        if (flags & 4) continue;
        const uint32_t lbx = psp_read8(chara + 235);
        if (lbx >= 81) continue;
        const uint32_t at = state + 0x10F5Cu + 200 * lbx + 1;
        psp_write8(at, psp_read8(at) | 0x20);
        psp_write8(chara + 234, flags | 4);
        added++;
    }
    return added;
}

/* Daftar toko: 0x170A pasangan {0, penanda} mulai state+0x19E32 (sama dengan kode
 * CWCheat "Catalog All" v1.00). Inventaris pemain tidak disentuh. */
int dsw_unlock_shop(void) {
    const uint32_t state = psp_read32(0x08C38DE8u);
    if (!ram_ptr(state) || !ram_ptr(psp_read32(0x08C38CD8u))) return 0;
    if (!(psp_read8(state + 4516 + 234) & 4)) return 0;
    int added = 0;
    for (uint32_t i = 0; i < 0x170Au; i++) {
        const uint32_t at = state + 0x19E32u + 2u * i + 1u;
        if (psp_read8(at) & 1) continue;
        psp_write8(at, psp_read8(at) | 1);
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
