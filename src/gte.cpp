// Adapter around MAME's GTE core (third_party/mame, BSD-3-Clause).
#include "gq.h"
#include "scene.h"
#include "../third_party/mame/emu.h"
#include "../third_party/mame/gte.h"
static gte g;
void gte_reset() { for (int i = 0; i < 32; i++) { g.setcp2dr(0, i, 0); g.setcp2cr(0, i, 0); } }
u32 gte_read_data(int r) { return g.getcp2dr(0, r); }
void gte_write_data(int r, u32 v) { g.setcp2dr(0, r, v); }
u32 gte_read_ctrl(int r) { return g.getcp2cr(0, r); }
void gte_write_ctrl(int r, u32 v) { g.setcp2cr(0, r, v); }
struct Side { Exact pos[3]; bool ok[3]; Exact col; bool cok; }; static Side side;
GraphicsConfig graphics; Exact exact[RAM_SIZE / 4]; u8 exact_kind[RAM_SIZE / 4];
static s16 lo(u32 v) { return (s16)v; } static s16 hi(u32 v) { return (s16)(v >> 16); }
static void project(int n, bool sf) {                      // the same sum as RTPS, without rounding to whole pixels
    u32 xy[3], z[3]; for (int i = 0; i < n; i++) { xy[i] = g.getcp2dr(0, i * 2); z[i] = g.getcp2dr(0, i * 2 + 1); }
    u32 c[8]; for (int i = 0; i < 8; i++) c[i] = g.getcp2cr(0, i); double R[9] = { (double)lo(c[0]), (double)hi(c[0]), (double)lo(c[1]), (double)hi(c[1]), (double)lo(c[2]), (double)hi(c[2]), (double)lo(c[3]), (double)hi(c[3]), (double)lo(c[4]) };
    double ofx = (s32)g.getcp2cr(0, 24) / 65536., ofy = (s32)g.getcp2cr(0, 25) / 65536., H = (u16)g.getcp2cr(0, 26); gte_centre[0] = (float)ofx; gte_centre[1] = (float)ofy; gte_centre[2] = (float)H;
    for (int i = 0; i < n; i++) { double v[3] = { (double)lo(xy[i]), (double)hi(xy[i]), (double)lo(z[i]) }, m[3]; for (int k = 0; k < 3; k++) m[k] = (s32)c[5 + k] + (R[k * 3] * v[0] + R[k * 3 + 1] * v[1] + R[k * 3 + 2] * v[2]) / 4096;
        side.pos[0] = side.pos[1]; side.pos[1] = side.pos[2]; side.ok[0] = side.ok[1]; side.ok[1] = side.ok[2]; bool ok = sf && m[2] > 0 && H < 2 * m[2]; side.ok[2] = ok;
        if (ok) { side.pos[2].x = (float)(ofx + m[0] * H / m[2]); side.pos[2].y = (float)(ofy + m[1] * H / m[2]); side.pos[2].z = (float)m[2]; } }
}
void gte_command(u32 op) {
    int f = op & 63; op &= 0x1ffffff; if (!gpu_sink || !graphics.enhanced) { side = {}; g.docop2(0, op); return; }
    if (f == 1 || f == 0x30) { project(f == 1 ? 1 : 3, op & 0x80000); g.docop2(0, op); for (int i = 0; i < 3; i++) side.pos[i].word = g.getcp2dr(0, 12 + i); return; }
    if (f == 0x13) {                                       // light a face and fade it to black by distance: also work out the colour without the fade
        gte k = g; int ir0 = lo(g.getcp2dr(0, 8)); float fa = (s32)g.getcp2cr(0, 28) / 16777216.f, fb = lo(g.getcp2cr(0, 27)) * (float)(u16)g.getcp2cr(0, 26) / 256; bool match = false;
        for (int i = 17; i < 20; i++) { int z = g.getcp2dr(0, i) & 0xffff; if (z && std::abs(std::min(1.f, std::max(0.f, fa + fb / z)) * 4096 - ir0) < 24) match = true; }
        bool black = !g.getcp2cr(0, 21) && !g.getcp2cr(0, 22) && !g.getcp2cr(0, 23); side.cok = match && black;
        if (side.cok) { g.setcp2dr(0, 8, 0); g.docop2(0, op); side.col.rgb = g.getcp2dr(0, 22); side.col.fa = fa; side.col.fb = fb; g = k; }
        g.docop2(0, op); side.col.word = g.getcp2dr(0, 22); return; }
    g.docop2(0, op);
}
u8 gte_exact(int reg, Exact &e) {
    if (reg >= 12 && reg <= 14 && side.ok[reg - 12]) { e = side.pos[reg - 12]; if (e.word != g.getcp2dr(0, reg)) return 0; if (std::abs(e.x - lo(e.word)) > 3 || std::abs(e.y - hi(e.word)) > 3) return 0; return 1; }   // clamped at the edge of the GTE's range
    if (reg == 22 && side.cok && side.col.word == g.getcp2dr(0, 22)) { e = side.col; return 2; }
    return 0;
}
void gte_keep(bool save) { static gte k; static Side s; if (save) { k = g; s = side; } else { g = k; side = s; } }
