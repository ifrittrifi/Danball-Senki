/* psprecomp - GE vertex pipeline: decode, skinning, world/view/projection,
 * lighting, near-plane clipping, viewport and face culling. */

#include "ge_xform.h"
#include "psprecomp/mem.h"
#include "psprecomp/ukur.h"

#include <math.h>
#include <string.h>

static float f24(uint32_t arg) {
    uint32_t b = arg << 8; float f; memcpy(&f, &b, 4); return f;
}
#define F(c) f24(g->reg[c])

typedef struct {
    int stride, w_off, t_off, c_off, n_off, p_off;
    int wt, tt, ct, nt, pt, idx, nw, through;
} layout;

static int align_to(int off, int a) { return (off + a - 1) & ~(a - 1); }

static int make_layout(uint32_t vt, layout *l) {
    static const int sz[4] = { 0, 1, 2, 4 };
    l->tt = vt & 3; l->ct = (vt >> 2) & 7; l->nt = (vt >> 5) & 3; l->pt = (vt >> 7) & 3;
    l->wt = (vt >> 9) & 3; l->idx = (vt >> 11) & 3; l->nw = ((vt >> 14) & 7) + 1;
    l->through = (vt >> 23) & 1;
    int morph = ((vt >> 18) & 7) + 1;
    int off = 0, al = 1;
#define PART(field, size, n) do { int s_ = (size); if (s_) { off = align_to(off, s_); l->field = off; \
        off += s_ * (n); if (s_ > al) al = s_; } else l->field = -1; } while (0)
    PART(w_off, sz[l->wt], l->nw);
    PART(t_off, sz[l->tt], 2);
    PART(c_off, l->ct >= 4 ? (l->ct == 7 ? 4 : 2) : 0, 1);
    PART(n_off, sz[l->nt], 3);
    PART(p_off, sz[l->pt], 3);
#undef PART
    if (l->p_off < 0) return 0;
    l->stride = align_to(off, al) * morph;    /* morph targets: first one used */
    return 1;
}

/* Signed fixed-point or float component. */
static float comp(uint32_t a, int type, int i, float s8, float s16) {
    if (type == 1) return (float)(int8_t)psp_read8(a + (uint32_t)i) * s8;
    if (type == 2) return (float)(int16_t)psp_read16(a + (uint32_t)i * 2) * s16;
    return psp_read_f32(a + (uint32_t)i * 4);
}

static void mul34(const float *m, const float v[3], float w, float out[3]) {
    for (int k = 0; k < 3; k++)
        out[k] = m[k] * v[0] + m[3 + k] * v[1] + m[6 + k] * v[2] + m[9 + k] * w;
}

static void normalize(float v[3]) {
    float d = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (d > 1e-12f) { v[0] /= d; v[1] /= d; v[2] /= d; }
}
static float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static float unit[256];                 /* i / 255, diisi sekali */
static void rgbf(uint32_t c, float o[3]) {
    o[0] = unit[c & 255]; o[1] = unit[(c >> 8) & 255]; o[2] = unit[(c >> 16) & 255];
}

/* Semua yang tetap selama satu perintah gambar dihitung sekali di sini, bukan per titik. */
typedef struct {
    int type;
    float pos[3], dir[3], la[3], ld[3];
    float k0, k1, k2, cutoff, spot;
    int power;                          /* cahaya difus berpangkat */
} lamp;

typedef struct {
    int lit, nlamp, mode, from, need_n, flip_n;
    uint32_t upd, col;
    float ma[3], md[3], base[3], amb[3], alpha_m, alpha_a, shine;
    lamp lamps[4];
    float tw, th, su, sv, ou, ov, env0[3], env1[3];
    int fog;
    float fog_end, fog_slope;
    float sx, sy, sz, cx, cy, cz, offx, offy;   /* viewport */
} draw_ctx;

static void setup(const ge_state *g, const layout *l, draw_ctx *x) {
    const uint32_t *r = g->reg;
    if (unit[255] == 0)
        for (int i = 0; i < 256; i++) unit[i] = (float)i / 255.0f;
    x->col = (r[0x55] & 0xFFFFFF) | ((r[0x58] & 255) << 24);
    if (l->through) { x->need_n = 0; return; }
    x->sx = F(0x42); x->sy = F(0x43); x->sz = F(0x44);
    x->cx = F(0x45); x->cy = F(0x46); x->cz = F(0x47);
    x->offx = (float)(r[0x4C] & 0xFFFF) / 16.0f;
    x->offy = (float)(r[0x4D] & 0xFFFF) / 16.0f;
    x->lit = r[0x17] & 1;
    x->mode = r[0xC0] & 3;
    x->from = (r[0xC0] >> 8) & 3;
    x->need_n = x->lit || x->mode == 2 || (x->mode == 1 && x->from >= 2);
    x->flip_n = r[0x51] & 1;
    x->tw = (float)(1 << (r[0xB8] & 15)); x->th = (float)(1 << ((r[0xB8] >> 8) & 15));
    x->su = F(0x48); x->sv = F(0x49); x->ou = F(0x4A); x->ov = F(0x4B);
    if (x->mode == 2) {
        int lu = r[0xC1] & 3, lv = (r[0xC1] >> 8) & 3;
        for (int k = 0; k < 3; k++) { x->env0[k] = F(0x63 + lu * 3 + k); x->env1[k] = F(0x63 + lv * 3 + k); }
        normalize(x->env0); normalize(x->env1);
    }
    x->fog = r[0x1F] & 1;
    x->fog_end = F(0xCD); x->fog_slope = F(0xCE);
    if (!x->lit) return;
    x->upd = l->c_off >= 0 ? (r[0x53] & 7) : 0;
    rgbf(r[0x55], x->ma);
    rgbf(r[0x56], x->md);
    rgbf(r[0x54], x->base);
    rgbf(r[0x5C], x->amb);
    x->alpha_a = (float)(r[0x58] & 255);
    x->alpha_m = (float)(r[0x5D] & 255);
    x->shine = F(0x5B);
    x->nlamp = 0;
    for (int i = 0; i < 4; i++) {
        if (!(r[0x18 + i] & 1)) continue;
        lamp *m = &x->lamps[x->nlamp++];
        m->type = (r[0x5F + i] >> 8) & 3;
        for (int k = 0; k < 3; k++) m->pos[k] = F(0x63 + i * 3 + k);
        if (m->type == 0) normalize(m->pos);        /* arah tetap */
        m->k0 = F(0x7B + i * 3); m->k1 = F(0x7C + i * 3); m->k2 = F(0x7D + i * 3);
        for (int k = 0; k < 3; k++) m->dir[k] = F(0x6F + i * 3 + k);
        normalize(m->dir);
        m->cutoff = F(0x8B + i); m->spot = F(0x87 + i);
        m->power = (r[0x5F + i] & 3) == 2;
        rgbf(r[0x8F + i * 3], m->la);
        rgbf(r[0x90 + i * 3], m->ld);
    }
}

static uint32_t light(const draw_ctx *x, const float wp[3], const float wn[3], uint32_t vcol) {
    float vc[3];
    const float *ma = x->ma, *md = x->md;
    if (x->upd & 3) {
        rgbf(vcol, vc);
        if (x->upd & 1) ma = vc;
        if (x->upd & 2) md = vc;
    }
    float alpha = (x->upd & 1) ? (float)(vcol >> 24) : x->alpha_a;
    float out[3];
    for (int k = 0; k < 3; k++) out[k] = x->base[k] + ma[k] * x->amb[k];
    alpha = alpha * x->alpha_m / 255.0f;

    for (int i = 0; i < x->nlamp; i++) {
        const lamp *m = &x->lamps[i];
        float l[3] = { m->pos[0], m->pos[1], m->pos[2] }, att = 1.0f;
        if (m->type != 0) {
            for (int k = 0; k < 3; k++) l[k] -= wp[k];
            float d = sqrtf(dot(l, l));
            float den = m->k0 + m->k1 * d + m->k2 * d * d;
            att = den > 1e-6f ? 1.0f / den : 1.0f;
            if (att > 1.0f) att = 1.0f;
            normalize(l);
        }
        if (m->type >= 2) {
            float c = -dot(l, m->dir);
            att *= c >= m->cutoff ? powf(c > 0 ? c : 0, m->spot) : 0.0f;
        }
        float nl = dot(wn, l);
        if (nl < 0) nl = 0;
        if (m->power) nl = powf(nl, x->shine);
        for (int k = 0; k < 3; k++) out[k] += att * (m->la[k] * ma[k] + nl * m->ld[k] * md[k]);
    }
    uint32_t c = 0;
    for (int k = 0; k < 3; k++) {
        float v = out[k] < 0 ? 0 : out[k] > 1 ? 1 : out[k];
        c |= (uint32_t)(v * 255.0f + 0.5f) << (8 * k);
    }
    return c | ((uint32_t)(alpha + 0.5f) << 24);
}

/* A vertex in clip space (screen space already in through mode). */
typedef struct { float x, y, z, w, u, v, fog; uint32_t rgba;     psp_vertex p;           /* hasil proyeksi, hanya bila inside */
    int inside;             /* di dalam kedua bidang potong: tidak perlu dipotong */
} cvert;

static void fetch(const ge_state *g, const layout *l, const draw_ctx *x, uint32_t a, cvert *o) {
    float p[3], n[3] = { 0, 0, 1 }, uv[2] = { 0, 0 };
    uint32_t col = x->col;
    int has_col = l->c_off >= 0;
    if (has_col) {
        uint32_t c = l->ct == 7 ? psp_read32(a + (uint32_t)l->c_off) : psp_read16(a + (uint32_t)l->c_off);
        int cr, cg, cb, ca = 255;
        if (l->ct == 4)      { cr = (c & 31) << 3; cg = ((c >> 5) & 63) << 2; cb = ((c >> 11) & 31) << 3; }
        else if (l->ct == 5) { cr = (c & 31) << 3; cg = ((c >> 5) & 31) << 3; cb = ((c >> 10) & 31) << 3; ca = (c & 0x8000) ? 255 : 0; }
        else if (l->ct == 6) { cr = (c & 15) * 17; cg = ((c >> 4) & 15) * 17; cb = ((c >> 8) & 15) * 17; ca = ((c >> 12) & 15) * 17; }
        else                 { cr = c & 255; cg = (c >> 8) & 255; cb = (c >> 16) & 255; ca = c >> 24; }
        col = (uint32_t)cr | ((uint32_t)cg << 8) | ((uint32_t)cb << 16) | ((uint32_t)ca << 24);
    }

    if (l->through) {
        uint32_t pa = a + (uint32_t)l->p_off;
        o->x = comp(pa, l->pt, 0, 1, 1);
        o->y = comp(pa, l->pt, 1, 1, 1);
        if (l->pt == 2)      o->z = (float)psp_read16(pa + 4);
        else if (l->pt == 3) o->z = psp_read_f32(pa + 8);
        else                 o->z = 0;
        if (l->t_off >= 0) {
            uint32_t ta = a + (uint32_t)l->t_off;
            if (l->tt == 1)      { uv[0] = psp_read8(ta); uv[1] = psp_read8(ta + 1); }
            else if (l->tt == 2) { uv[0] = psp_read16(ta); uv[1] = psp_read16(ta + 2); }
            else                 { uv[0] = psp_read_f32(ta); uv[1] = psp_read_f32(ta + 4); }
        }
        o->w = 1; o->u = uv[0]; o->v = uv[1]; o->fog = 1; o->rgba = col;
        return;
    }

    for (int i = 0; i < 3; i++) p[i] = comp(a + (uint32_t)l->p_off, l->pt, i, 1.0f / 128, 1.0f / 32768);
    const int need_n = x->need_n;
    if (need_n && l->n_off >= 0)
        for (int i = 0; i < 3; i++) n[i] = comp(a + (uint32_t)l->n_off, l->nt, i, 1.0f / 127, 1.0f / 32767);
    if (l->t_off >= 0) {
        uint32_t ta = a + (uint32_t)l->t_off;
        if (l->tt == 1)      { uv[0] = psp_read8(ta) / 128.0f; uv[1] = psp_read8(ta + 1) / 128.0f; }
        else if (l->tt == 2) { uv[0] = psp_read16(ta) / 32768.0f; uv[1] = psp_read16(ta + 2) / 32768.0f; }
        else                 { uv[0] = psp_read_f32(ta); uv[1] = psp_read_f32(ta + 4); }
    }

    if (l->w_off >= 0) {
        float sp[3] = { 0, 0, 0 }, sn[3] = { 0, 0, 0 };
        for (int i = 0; i < l->nw; i++) {
            uint32_t wa = a + (uint32_t)l->w_off;
            float w = l->wt == 1 ? psp_read8(wa + (uint32_t)i) / 128.0f
                    : l->wt == 2 ? psp_read16(wa + (uint32_t)i * 2) / 32768.0f
                                 : psp_read_f32(wa + (uint32_t)i * 4);
            if (w == 0) continue;
            float tp[3], tn[3];
            mul34(g->bone + i * 12, p, 1, tp);
            for (int k = 0; k < 3; k++) sp[k] += w * tp[k];
            if (need_n) {
                mul34(g->bone + i * 12, n, 0, tn);
                for (int k = 0; k < 3; k++) sn[k] += w * tn[k];
            }
        }
        memcpy(p, sp, sizeof p); memcpy(n, sn, sizeof n);
    }
    float wp[3], wn[3] = { 0, 0, 0 }, vp[3];
    mul34(g->world, p, 1, wp);
    if (need_n) {
        if (x->flip_n) for (int k = 0; k < 3; k++) n[k] = -n[k];
        mul34(g->world, n, 0, wn);
        normalize(wn);
    }
    mul34(g->view, wp, 1, vp);
    const float *m = g->proj;
    o->x = m[0] * vp[0] + m[4] * vp[1] + m[8]  * vp[2] + m[12];
    o->y = m[1] * vp[0] + m[5] * vp[1] + m[9]  * vp[2] + m[13];
    o->z = m[2] * vp[0] + m[6] * vp[1] + m[10] * vp[2] + m[14];
    o->w = m[3] * vp[0] + m[7] * vp[1] + m[11] * vp[2] + m[15];

    o->rgba = x->lit ? light(x, wp, wn, col) : col;

    if (x->mode == 1) {                                /* texture matrix */
        float src[3] = { 0, 0, 0 }, t[3];
        if (x->from == 0) memcpy(src, p, sizeof src);
        else if (x->from == 1) { src[0] = uv[0]; src[1] = uv[1]; }
        else { memcpy(src, n, sizeof src); if (x->from == 2) normalize(src); }
        mul34(g->tgen, src, 1, t);
        float q = t[2] != 0 ? 1.0f / t[2] : 1.0f;
        o->u = t[0] * q * x->tw; o->v = t[1] * q * x->th;
    } else if (x->mode == 2) {                         /* environment map */
        o->u = (dot(x->env0, wn) + 1) * 0.5f * x->tw; o->v = (dot(x->env1, wn) + 1) * 0.5f * x->th;
    } else {
        o->u = (uv[0] * x->su + x->ou) * x->tw;
        o->v = (uv[1] * x->sv + x->ov) * x->th;
    }
    o->fog = x->fog ? (x->fog_end + vp[2]) * x->fog_slope : 1.0f;
}

static void project(const draw_ctx *x, const cvert *c, int through, psp_vertex *o) {
    if (through) {
        o->x = c->x; o->y = c->y; o->z = c->z; o->rhw = 1;
    } else {
        float iw = 1.0f / c->w;
        o->x = c->x * iw * x->sx + x->cx - x->offx;
        o->y = c->y * iw * x->sy + x->cy - x->offy;
        o->z = c->z * iw * x->sz + x->cz;
        o->rhw = iw;
    }
    o->u = c->u; o->v = c->v; o->fog = c->fog; o->rgba = c->rgba;
}

#define BATCH 192
typedef struct {
    const ge_state *g;
    psp_draw_state st;
    int prim, n;
    draw_ctx x;
    psp_vertex v[BATCH];
} batch;

uint64_t ge_ns_gpu;

static void flush(batch *b) {
    if (b->n && psp_ge_cek) {
        const uint64_t t0 = psp_ukur_ns();
        psp_render_current()->draw(&b->st, b->prim, b->v, b->n);
        ge_ns_gpu += psp_ukur_ns() - t0;
    } else if (b->n) psp_render_current()->draw(&b->st, b->prim, b->v, b->n);
    b->n = 0;
}

static float plane(const cvert *v, int which) { return which ? v->z + v->w : v->w - 1e-5f; }

static void mix(const cvert *a, const cvert *b, float t, cvert *o) {
    o->x = a->x + (b->x - a->x) * t; o->y = a->y + (b->y - a->y) * t;
    o->z = a->z + (b->z - a->z) * t; o->w = a->w + (b->w - a->w) * t;
    o->u = a->u + (b->u - a->u) * t; o->v = a->v + (b->v - a->v) * t;
    o->fog = a->fog + (b->fog - a->fog) * t;
    uint32_t c = 0;
    for (int k = 0; k < 32; k += 8) {
        float x = (float)((a->rgba >> k) & 255), y = (float)((b->rgba >> k) & 255);
        c |= (uint32_t)(x + (y - x) * t + 0.5f) << k;
    }
    o->rgba = c;
}

/* Proyeksikan sekali per titik: di strip satu titik dipakai sampai tiga segitiga. */
static void prepare(const draw_ctx *x, cvert *c, int through) {
    c->inside = through || (plane(c, 0) >= 0 && plane(c, 1) >= 0);
    if (c->inside) project(x, c, through, &c->p);
}

static int culled(const ge_state *g, const psp_vertex *const *s, int n, int flip) {
    float area = 0;
    for (int i = 0; i < n; i++) {
        const psp_vertex *a = s[i], *c = s[(i + 1) % n];
        area += a->x * c->y - c->x * a->y;
    }
    if (flip) area = -area;
    int cw = area > 0;                        /* clockwise on screen (y down) */
    return (g->reg[0x9B] & 1) ? !cw : cw;
}

/* `flip` marks the odd triangles of a strip, whose winding is reversed. */
static void triangle(batch *b, const cvert *a, const cvert *c1, const cvert *c2, int through, int flip) {
    const ge_state *g = b->g;
    const uint32_t flat = c2->rgba;
    const int cull = !through && (g->reg[0x1D] & 1) && !(g->reg[0xD3] & 1);
    const int smooth = g->reg[0x50] & 1;
    if (a->inside && c1->inside && c2->inside) {
        /* Jalur umum: buang segitiga belakang sebelum menyalin apa pun. */
        const psp_vertex *s[3] = { &a->p, &c1->p, &c2->p };
        if (cull && culled(g, s, 3, flip)) return;
        if (b->n + 3 > BATCH) flush(b);
        psp_vertex *o = &b->v[b->n];
        o[0] = a->p; o[1] = c1->p; o[2] = c2->p;
        if (!smooth) o[0].rgba = o[1].rgba = o[2].rgba = flat;
        b->n += 3;
        return;
    }
    psp_vertex s[8];
    const psp_vertex *sp[8];
    int n = 3;
    cvert poly[8], tmp[8];
    poly[0] = *a; poly[1] = *c1; poly[2] = *c2;
    for (int which = 0; which < 2; which++) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            const cvert *p = &poly[i], *q = &poly[(i + 1) % n];
            float dp = plane(p, which), dq = plane(q, which);
            if (dp >= 0) tmp[m++] = *p;
            if ((dp >= 0) != (dq >= 0)) mix(p, q, dp / (dp - dq), &tmp[m++]);
        }
        n = m;
        if (n < 3) return;
        memcpy(poly, tmp, (size_t)n * sizeof *poly);
    }
    for (int i = 0; i < n; i++) {
        project(&b->x, &poly[i], through, &s[i]);
        if (!smooth) s[i].rgba = flat;
        sp[i] = &s[i];
    }
    if (cull && culled(g, sp, n, flip)) return;
    for (int i = 1; i + 1 < n; i++) {
        if (b->n + 3 > BATCH) flush(b);
        b->v[b->n++] = s[0]; b->v[b->n++] = s[i]; b->v[b->n++] = s[i + 1];
    }
}

static void sprite(batch *b, const cvert *a, const cvert *c, int through) {
    if (!through && (a->w <= 1e-5f || c->w <= 1e-5f || c->z < -c->w)) return;
    if (b->n + 2 > BATCH) flush(b);
    project(&b->x, a, through, &b->v[b->n]);
    project(&b->x, c, through, &b->v[b->n + 1]);
    b->n += 2;
}

void ge_draw_prim(ge_state *g, int type, int count) {
    layout l;
    if (!g->vaddr || !make_layout(g->reg[0x12], &l)) { g->unsupported += (uint64_t)count; return; }
    static const int isz[4] = { 0, 1, 2, 4 };
    uint32_t vbase = g->vaddr, ibase = g->iaddr;

    batch b;
    b.g = g; b.n = 0;
    b.st.reg = g->reg; b.st.clut = g->clut; b.st.serial = g->serial; b.st.clut_serial = g->clut_serial;
    b.prim = type == PSP_PRIM_SPRITES ? PSP_PRIM_SPRITES : PSP_PRIM_TRIANGLES;

    setup(g, &l, &b.x);
    cvert q[3];
    uint32_t top = 0;
    /* Titik berindeks dipakai berulang: simpan hasil olahannya selama perintah ini. */
    enum { KEEP = 32 };
    cvert kept[KEEP];
    uint32_t tag[KEEP];
    if (l.idx) memset(tag, 0xFF, sizeof tag);
    for (int i = 0; i < count; i++) {
        uint32_t k = (uint32_t)i;
        if (l.idx == 1)      k = psp_read8(ibase + (uint32_t)i);
        else if (l.idx == 2) k = psp_read16(ibase + (uint32_t)i * 2);
        else if (l.idx == 3) k = psp_read32(ibase + (uint32_t)i * 4);
        if (k + 1 > top) top = k + 1;
        cvert c;
        if (l.idx && tag[k % KEEP] == k) c = kept[k % KEEP];
        else {
            fetch(g, &l, &b.x, vbase + k * (uint32_t)l.stride, &c);
            if (type != PSP_PRIM_SPRITES) prepare(&b.x, &c, l.through);
            if (l.idx) { kept[k % KEEP] = c; tag[k % KEEP] = k; }
        }
        switch (type) {
        case PSP_PRIM_TRIANGLES:
            q[i % 3] = c;
            if (i % 3 == 2) triangle(&b, &q[0], &q[1], &q[2], l.through, 0);
            break;
        case PSP_PRIM_TRIANGLE_STRIP:
            q[i % 3] = c;
            if (i >= 2) triangle(&b, &q[(i - 2) % 3], &q[(i - 1) % 3], &q[i % 3], l.through, i & 1);
            break;
        case PSP_PRIM_TRIANGLE_FAN:
            if (i == 0) q[0] = c;
            else {
                if (i >= 2) triangle(&b, &q[0], &q[1], &c, l.through, 0);
                q[1] = c;
            }
            break;
        case PSP_PRIM_SPRITES:
            q[i & 1] = c;
            if (i & 1) sprite(&b, &q[0], &q[1], l.through);
            break;
        default:                                /* points and lines: not yet */
            break;
        }
    }
    flush(&b);
    if (l.idx) g->iaddr = ibase + (uint32_t)count * (uint32_t)isz[l.idx];
    else       g->vaddr = vbase + top * (uint32_t)l.stride;
}
