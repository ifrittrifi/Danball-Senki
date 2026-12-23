#include "psmf.h"
#include <string.h>

static uint32_t be32(const uint8_t *b) { return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]; }

static int get(psmf *p, uint8_t *out, int n) {
    if (p->pos + n > p->end) return 0;
    while (n > 0) {
        if (p->pos < p->bpos || p->pos >= p->bpos + p->blen) {
            long long left = p->end - p->pos;
            const size_t want = left < PSMF_BUF ? (size_t)left : PSMF_BUF;
            if (fseek(p->f, (long)p->pos, SEEK_SET)) return 0;
            p->blen = (int)fread(p->buf, 1, want, p->f);
            p->bpos = p->pos;
            p->reads++;
            if (p->blen <= 0) return 0;
        }
        const int at = (int)(p->pos - p->bpos);
        const int k = p->blen - at < n ? p->blen - at : n;
        memcpy(out, p->buf + at, (size_t)k);
        out += k;
        p->pos += k;
        n -= k;
    }
    return 1;
}

int psmf_open(psmf *p, FILE *f, long long at) {
    uint8_t h[16];
    p->f = f; p->pos = at; p->end = at + 16; p->alen = 0; p->bpos = 0; p->blen = 0; p->reads = 0;
    setvbuf(f, NULL, _IONBF, 0);                  /* sudah dibuffer sendiri */
    if (!get(p, h, 16) || memcmp(h, "PSMF", 4)) return -1;
    const uint32_t off = be32(h + 8), size = be32(h + 12);
    if (off < 16 || off > 0x10000u || !size) return -1;
    p->pos = at + off;
    p->end = at + off + size;
    return 0;
}

int psmf_next(psmf *p, const uint8_t **data, int *len) {
    uint8_t h[14];
    for (;;) {
        if (!get(p, h, 4)) return PSMF_END;
        if (h[0] || h[1] || h[2] != 1) { p->pos -= 3; continue; }
        const int id = h[3];
        if (id == 0xB9) return PSMF_END;
        if (id == 0xBA) {                          /* kepala pack MPEG-2 */
            if (!get(p, h + 4, 10)) return PSMF_END;
            p->pos += h[13] & 7;
            continue;
        }
        if (id < 0xBB || !get(p, h + 4, 2)) continue;
        const int n = h[4] << 8 | h[5];
        if (id != 0xBD && (id < 0xE0 || id > 0xEF)) { p->pos += n; continue; }
        if (n < 3 || !get(p, p->pkt, n)) return PSMF_END;
        int skip = 3 + p->pkt[2];                  /* bendera + kepala PES */
        if (id == 0xBD) skip += 4;                 /* nomor sub-aliran audio */
        if (skip >= n) continue;
        *data = p->pkt + skip;
        *len = n - skip;
        return id == 0xBD ? PSMF_AUDIO : PSMF_VIDEO;
    }
}

void psmf_audio_push(psmf *p, const uint8_t *data, int len) {
    if (len > (int)sizeof p->audio - p->alen) p->alen = 0;     /* data rusak: mulai lagi */
    if (len > (int)sizeof p->audio) return;
    memcpy(p->audio + p->alen, data, (size_t)len);
    p->alen += len;
}

int psmf_audio_frame(psmf *p, uint8_t *out, int cap) {
    int at = 0;
    while (at + 8 <= p->alen && !(p->audio[at] == 0x0F && p->audio[at + 1] == 0xD0)) at++;
    int size = 0;
    if (at + 8 <= p->alen) {
        size = (((p->audio[at + 2] & 3) << 8 | p->audio[at + 3]) + 1) * 8;
        if (at + 8 + size > p->alen || size > cap) size = 0;
        else { memcpy(out, p->audio + at + 8, (size_t)size); at += 8 + size; }
    }
    memmove(p->audio, p->audio + at, (size_t)(p->alen - at));
    p->alen -= at;
    return size;
}
