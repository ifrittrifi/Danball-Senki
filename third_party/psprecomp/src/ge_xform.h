/* Vertex pipeline shared by ge.c and ge_xform.c. */
#ifndef PSPRECOMP_GE_XFORM_H
#define PSPRECOMP_GE_XFORM_H
#include "psprecomp/render.h"

typedef struct {
    uint32_t reg[256];
    float world[12], view[12], proj[16], tgen[12], bone[96];
    uint32_t vaddr, iaddr;
    uint8_t clut[1024];
    uint32_t serial;
    uint32_t        clut_serial;
    uint64_t unsupported;
} ge_state;

/* Waktu yang dipakai penggambar (backend), dijumlah terus; hanya diukur bila psp_ge_cek. */
extern uint64_t ge_ns_gpu;
extern int psp_ge_cek;

/* Decode, transform and draw `count` vertices; advances vaddr/iaddr. */
void ge_draw_prim(ge_state *g, int type, int count);

#endif
