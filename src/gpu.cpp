// CXD8538Q video chip ("type 1" GPU with 2 MB VRAM and interleaved textures): command decoding and a 1x software rasteriser.
#include "gq.h"
#include "scene.h"
#include <algorithm>
#include <cmath>
#include <cstring>
u16 vram[1024 * 1024]; u64 gpu_prims; GpuSink *gpu_sink; u32 gpu_at; Extra hi_extra;
static u32 fifo[16]; static int fn, need; static u32 stat_, info;
static int ax1, ay1, ax2, ay2, ox, oy, twx, twy, tww = 255, twh = 255, tpx, tpy, abr, tpm; static bool dith, setm, chkm;
static int dx, dy, hx1, hx2, vy1, vy2;
static int up_x, up_y, up_w, up_h, up_i, dn_i; static bool up, dn, poly_line; static u32 lcol; static int lx, ly; static bool lhas;
void gpu_reset() { fn = need = 0; stat_ = 0x14802000; info = 0; up = dn = poly_line = false; ax1 = ay1 = ax2 = ay2 = ox = oy = 0; twx = twy = 0; tww = twh = 255; dx = dy = 0; hx1 = 0x260; hx2 = 0xc60; vy1 = 0x10; vy2 = 0x100; }
static bool ti;                                            // interleaved texture layout
static void tpage(u32 v) {
    tpx = (v & 15) * 64; tpy = (v & 0x60) << 3; abr = v >> 7 & 3; tpm = v >> 9 & 3; dith = v >> 11 & 1; ti = v >> 13 & 1;
    stat_ = (stat_ & ~0x1fff) | (v & 0x1fff);
}
static inline u16 &V(int x, int y) { return vram[(y & 1023) << 10 | (x & 1023)]; }
static inline u16 texel(int u, int v, int clx, int cly) {
    u = (u & tww) | twx; v = (v & twh) | twy; u &= 255; v &= 255;
    if (ti && tpm == 0) { u16 w = V(tpx + ((u >> 2) & ~0x3c) + (v << 2 & 0x3c), tpy + (v & ~15) + (u >> 4 & 15)); return V(clx + (w >> (u & 3) * 4 & 15), cly); }
    if (ti && tpm == 1) { u16 w = V(tpx + ((u >> 1) & ~0x78) + (u << 2 & 0x40) + (v << 3 & 0x38), tpy + (v & ~7) + (u >> 5 & 7)); return V(clx + (w >> (u & 1) * 8 & 255), cly); }
    switch (tpm) { case 0: return V(clx + (V(tpx + (u >> 2), tpy + v) >> (u & 3) * 4 & 15), cly);
        case 1: return V(clx + (V(tpx + (u >> 1), tpy + v) >> (u & 1) * 8 & 255), cly);
        default: return V(tpx + u, tpy + v); }
}
// ---- widescreen strips ----
bool gpu_wide; float gpu_side_level; u16 wide_side[2][240][2 * WIDE_M];
static u8 side_seen[2][240][2 * WIDE_M], mid_seen[240][640]; bool gpu_side_mend; static int mend_wait; static int side_page = -1; static bool side_flat; static float side_target;     // side_page >= 0: put() goes to the strips
bool gpu_side_on() { return gpu_wide && side_target > 0; }
static void side_fill(int page, int y0, int y1, u16 v) {
    y1 = std::min(y1, 240); if (y0 >= y1) return; for (int y = y0; y < y1; y++) for (int x = 0; x < 2 * WIDE_M; x++) { wide_side[page][y][x] = v; side_seen[page][y][x] = 0; }
    for (int y = y0; y < y1; y++) memset(mid_seen[y] + page * 320, 0, 320);
    if (gpu_sink) gpu_sink->side_fill(page, y0, y1, (v & 31) << 3 | (v >> 5 & 31) << 11 | (v >> 10 & 31) << 19);
}
void gpu_set_wide(bool on) { gpu_wide = on; gpu_side_level = side_target = 0; for (int p = 0; p < 2; p++) side_fill(p, 0, 240, 0); }
static bool side_clip() { return gpu_wide && ax1 % 320 == 0 && ax1 < 640 && ax2 >= ax1 + 318 && ax2 < ax1 + 320 && ay2 < 256; }
template <class F> static void sides(F draw) {              // repeat a drawing step for both strips
    if (!side_clip()) return; int a = ax1, b = ax2; side_page = a / 320; int t = ay1; if (ay1 == 40) ay1 = 0;                  // the status bar only covers the original picture
    ax1 = a - WIDE_M; ax2 = a - 1; draw(); ax1 = a + 320; ax2 = a + 319 + WIDE_M; draw(); ax1 = a; ax2 = b; ay1 = t; side_page = -1;
}
static bool strips;                                         // polygons for the strips only
static int side_quiet;
static void side_judge(int page) {                         // is there scenery in the strips, or is this a flat screen?
    int n = 0; for (int y = 40; y < 240; y++) for (int x = 0; x < 2 * WIDE_M; x++) n += side_seen[page][y][x];
    float c = n / (200.f * 2 * WIDE_M); side_target = c > (side_target ? .5f : .8f) ? 1 : 0; side_quiet = 0;
}
// Where the scenery stops just inside a strip, continue it mirrored. (The Direct3D canvas does the same in its shader.)
// Not if the background colour also shows in the picture itself, as between the trees in the forest: then it belongs there.
static void side_mend(int page) {
    int n = 0; for (int y = 40; y < 240; y++) for (int x = 0; x < 320; x++) n += !mid_seen[y][page * 320 + x];
    if (n > 300) mend_wait = 600; else if (mend_wait) mend_wait--; gpu_side_mend = !mend_wait; if (!gpu_side_mend) return;
    for (int y = 0; y < 240; y++) for (int k = 0; k < 2; k++) { u8 *s = side_seen[page][y]; u16 *p = wide_side[page][y]; auto at = [&](int i) { return k ? WIDE_M + i : WIDE_M - 1 - i; };   // i = distance from the picture
        for (int i = 0; i < WIDE_M; i++) if (!s[at(i)]) { int e = i - 1; while (e >= 0 && !s[at(e)]) e--; if (e < 0) continue; int q = std::max(0, 2 * e - i); if (!s[at(q)]) q = e; p[at(i)] = p[at(q)]; } }
}
static void side_shown(int page) { if (gpu_wide) { side_judge(page); side_mend(page); side_fill(page ^ 1, 0, 240, 0); } }   // a finished picture goes on screen
static const int DM[4][4] = { { -4, 0, -3, 1 }, { 2, -2, 3, -1 }, { -3, 1, -4, 0 }, { 3, -1, 2, -2 } };
static inline int c5(int v) { return v < 0 ? 0 : v > 255 ? 31 : v >> 3; }
static inline u16 blend(u16 p, int r, int g, int b) {      // 5-bit colour over what is there
    int R = p & 31, G = p >> 5 & 31, B = p >> 10 & 31;
    switch (abr) { case 0: r = (R + r) >> 1; g = (G + g) >> 1; b = (B + b) >> 1; break;
        case 1: r = std::min(31, R + r); g = std::min(31, G + g); b = std::min(31, B + b); break;
        case 2: r = std::max(0, R - r); g = std::max(0, G - g); b = std::max(0, B - b); break;
        default: r = std::min(31, R + r / 4); g = std::min(31, G + g / 4); b = std::min(31, B + b / 4); }
    return r | g << 5 | b << 10;
}
static inline void put(int x, int y, int r, int g, int b, bool semi, bool stp, bool d) {   // 8-bit colour in
    if (side_page >= 0) { x -= side_page * 320; x = x < 0 ? x + WIDE_M : x - 320 + WIDE_M; if (x < 0 || x >= 2 * WIDE_M || y > 239) return; if (!semi) side_seen[side_page][y][x] = !side_flat; }
    else if (gpu_wide && !semi && x < 640 && y < 240) mid_seen[y][x] = !side_flat;
    u16 &p = side_page >= 0 ? wide_side[side_page][y][x] : V(x, y); if (chkm && (p & 0x8000)) return;
    if (d) { int k = DM[y & 3][x & 3]; r += k; g += k; b += k; }
    r = c5(r); g = c5(g); b = c5(b);
    p = (semi ? blend(p, r, g, b) : r | g << 5 | b << 10) | (stp || setm ? 0x8000 : 0);
}
struct Vx { int x, y, r, g, b, u, v; };
static inline void shade(int x, int y, int r, int g, int b, int u, int v, bool tex, bool raw, bool semi, bool d, int cx, int cy) {
    if (!tex) { put(x, y, r, g, b, semi, false, d); return; }
    u16 t = texel(u, v, cx, cy); if (!t) return;
    int R = (t & 31) << 3, G = (t >> 5 & 31) << 3, B = (t >> 10 & 31) << 3;
    if (!raw) { R = R * r >> 7; G = G * g >> 7; B = B * b >> 7; }
    put(x, y, R, G, B, semi && (t & 0x8000), t & 0x8000, d && !raw);
}
// Exact floor(N / area) along a row by adding, without a division per pixel. 0 <= remainder < area.
struct Walk { int q, r, dq, dr;
    void start(s64 n, s64 dn, int ar) { q = (int)(n / ar); r = (int)(n % ar); if (r < 0) { r += ar; q--; } dq = (int)(dn / ar); dr = (int)(dn % ar); if (dr < 0) { dr += ar; dq--; } }
    void next(int ar) { q += dq; r += dr; if (r >= ar) { r -= ar; q++; } } };
enum { T_NONE = -1, T_4, T_8, T_15, T_4I, T_8I };           // texture kind
static int tex_kind(bool tex) { return !tex ? T_NONE : tpm == 0 ? (ti ? T_4I : T_4) : tpm == 1 ? (ti ? T_8I : T_8) : T_15; }
template <int K> static inline u16 texel_k(int u, int v, const u16 *pal, int clx) {   // texel() with the kind known
    u = ((u & tww) | twx) & 255; v = ((v & twh) | twy) & 255; u16 w;
    if (K == T_4I) { w = V(tpx + ((u >> 2) & ~0x3c) + (v << 2 & 0x3c), tpy + (v & ~15) + (u >> 4 & 15)); return pal[(clx + (w >> (u & 3) * 4 & 15)) & 1023]; }
    if (K == T_8I) { w = V(tpx + ((u >> 1) & ~0x78) + (u << 2 & 0x40) + (v << 3 & 0x38), tpy + (v & ~7) + (u >> 5 & 7)); return pal[(clx + (w >> (u & 1) * 8 & 255)) & 1023]; }
    if (K == T_4) return pal[(clx + (V(tpx + (u >> 2), tpy + v) >> (u & 3) * 4 & 15)) & 1023];
    if (K == T_8) return pal[(clx + (V(tpx + (u >> 1), tpy + v) >> (u & 1) * 8 & 255)) & 1023];
    return V(tpx + u, tpy + v);
}
// One row of an evenly lit surface, by far the most common case. The rest goes through shade(). DI: dithered, SE: semi-transparent.
template <int K, bool DI, bool SE> static void row_fast(int x, int n, int y, int r, int g, int b, bool raw, Walk u, Walk v, int ar, int cx, int cy) {
    u16 *p; u8 *seen = nullptr;
    if (side_page >= 0) { if (y > 239) return; int o = x - side_page * 320; o = o < 0 ? o + WIDE_M : o - 320 + WIDE_M; p = wide_side[side_page][y] + o; seen = side_seen[side_page][y] + o; }
    else { p = &V(x, y); if (gpu_wide && y < 240) seen = mid_seen[y] + x; }
    const u8 mark = !side_flat; const u16 sm = setm ? 0x8000 : 0;
    if (K == T_NONE) { r >>= 3; g >>= 3; b >>= 3;
        if (SE) { for (int i = 0; i < n; i++) p[i] = blend(p[i], r, g, b) | sm; return; }
        u16 c = r | g << 5 | b << 10 | sm; for (int i = 0; i < n; i++) p[i] = c; if (seen) memset(seen, mark, n); return; }
    const u16 *pal = vram + ((cy & 1023) << 10); if (raw) r = g = b = 128; const int *dm = DM[y & 3];
    for (int i = 0; i < n; i++, u.next(ar), v.next(ar)) { u16 t = texel_k<K>(u.q, v.q, pal, cx); if (!t) continue;
        int R, G, B;
        if (DI) { int k = dm[(x + i) & 3]; auto c = [k](int e) { return std::clamp(e + k, 0, 255) >> 3; }; R = c((t & 31) * r >> 4); G = c((t >> 5 & 31) * g >> 4); B = c((t >> 10 & 31) * b >> 4); }
        else { R = std::min((t & 31) * r >> 7, 31); G = std::min((t >> 5 & 31) * g >> 7, 31); B = std::min((t >> 10 & 31) * b >> 7, 31); }
        if (SE && (t & 0x8000)) { p[i] = blend(p[i], R, G, B) | 0x8000; continue; }
        if (seen) seen[i] = mark; p[i] = R | G << 5 | B << 10 | (t & 0x8000) | sm; }
}
using RowFn = void (*)(int, int, int, int, int, int, bool, Walk, Walk, int, int, int);
template <int K> static RowFn row_kind(bool semi, bool d) { return semi ? d ? row_fast<K, true, true> : row_fast<K, false, true> : d ? row_fast<K, true, false> : row_fast<K, false, false>; }
static RowFn row_fn(int k, bool semi, bool d) { switch (k) { case T_NONE: return row_kind<T_NONE>(semi, false); case T_4: return row_kind<T_4>(semi, d); case T_8: return row_kind<T_8>(semi, d); case T_4I: return row_kind<T_4I>(semi, d); case T_8I: return row_kind<T_8I>(semi, d); default: return row_kind<T_15>(semi, d); } }
static bool plain(int x1) { return !chkm && x1 < 1024 && (side_page >= 0 || !gpu_wide || x1 < 640); }
static void tri(Vx a, Vx b, Vx c, bool tex, bool raw, bool semi, bool gour, int cx, int cy) {
    int mnx = std::min({ a.x, b.x, c.x }), mxx = std::max({ a.x, b.x, c.x }), mny = std::min({ a.y, b.y, c.y }), mxy = std::max({ a.y, b.y, c.y });
    if (mxx - mnx > 1023 || mxy - mny > 511) return;
    s64 ar = (s64)(b.x - a.x) * (c.y - a.y) - (s64)(b.y - a.y) * (c.x - a.x); if (!ar) return;
    if (ar < 0) { std::swap(b, c); ar = -ar; }
    int x0 = std::max(mnx, ax1), x1 = std::min(mxx, ax2), y0 = std::max(mny, ay1), y1 = std::min(mxy, ay2); if (x0 > x1 || y0 > y1) return;
    auto tl = [](const Vx &p, const Vx &q) { return (p.y == q.y && q.x > p.x) || q.y < p.y; };
    int ba = tl(b, c) ? 0 : -1, bb = tl(c, a) ? 0 : -1, bc = tl(a, b) ? 0 : -1;
    bool d = dith && (gour || (tex && !raw)); const int da = -(c.y - b.y), db = -(a.y - c.y), dc = -da - db, A = (int)ar;
    const bool fast = !gour && plain(x1); const RowFn fn = row_fn(tex_kind(tex), semi, d);
    auto fdiv = [](s64 n, s64 m) { return n >= 0 ? n / m : -((-n + m - 1) / m); };   // m > 0, rounds down
    for (int y = y0; y <= y1; y++) {
        s64 wa = (s64)(c.x - b.x) * (y - b.y) - (s64)(c.y - b.y) * (x0 - b.x), wb = (s64)(a.x - c.x) * (y - c.y) - (s64)(a.y - c.y) * (x0 - c.x), wc = ar - wa - wb;
        s64 lo = 0, hi = x1 - x0; auto edge = [&](s64 w, int k) { if (k > 0) lo = std::max(lo, -fdiv(w, k)); else if (k < 0) hi = std::min(hi, fdiv(w, -k)); else if (w < 0) hi = -1; };
        edge(wa + ba, da); edge(wb + bb, db); edge(wc + bc, dc); if (lo > hi) continue;
        wa += lo * da; wb += lo * db; wc += lo * dc; int x = x0 + (int)lo, n = (int)(hi - lo) + 1;
        Walk u{}, v{}, r{ a.r }, g{ a.g }, bl{ a.b };
        #define WALK(w, f) w.start(a.f * wa + b.f * wb + c.f * wc, (s64)a.f * da + (s64)b.f * db + (s64)c.f * dc, A)
        if (tex) { WALK(u, u); WALK(v, v); } if (gour) { WALK(r, r); WALK(g, g); WALK(bl, b); }
        #undef WALK
        if (fast) { fn(x, n, y, a.r, a.g, a.b, raw, u, v, A, cx, cy); continue; }
        for (; n--; x++, u.next(A), v.next(A), r.next(A), g.next(A), bl.next(A)) shade(x, y, r.q, g.q, bl.q, u.q, v.q, tex, raw, semi, d, cx, cy);
    }
}
// ---- mirror primitives to the high-resolution renderer ----
static u32 hi_m0(bool tex, bool raw, bool semi) { return tpx | tpy << 10 | (tex ? tpm << 20 | (ti ? (u32)HI_TI : 0u) | HI_TEX : 0u) | (raw ? (u32)HI_RAW : 0u) | (semi ? (u32)HI_SEMI : side_flat ? (u32)HI_BLANK : 0u) | (u32)abr << HI_ABR; }
static u32 hi_m2() { return tww | twh << 8 | twx << 16 | (u32)twy << 24; }
static const Exact *fifo_e[16]; static u8 fifo_k[16];
// i0..i2: places of the corners in the command. Uses the GTE's exact positions if all three are known.
static void enhance(HiVx *v, int i0, int i1, int i2, bool raw, bool gour) {
    const int at[3] = { i0, i1, i2 }; if (!graphics.enhanced) return; for (int i : at) if (fifo_k[i] != 1 || fifo_e[i]->word != fifo[i]) return;
    for (int i = 0; i < 3; i++) { const Exact &e = *fifo_e[at[i]]; if (graphics.subpixel) { v[i].x = e.x + ox - .5f; v[i].y = e.y + oy - .5f; } if (graphics.perspective) v[i].w = e.z / 1024; v[i].iz = 1 / e.z; v[i].sx = e.x - 160; v[i].sy = e.y - 120; }
    if (graphics.fog && !raw && !gour && fifo_k[0] == 2 && (fifo_e[0]->word & 0xffffff) == (fifo[0] & 0xffffff)) for (int i = 0; i < 3; i++) { const Exact &e = *fifo_e[0]; v[i].r = e.rgb & 255; v[i].g = e.rgb >> 8 & 255; v[i].b = e.rgb >> 16 & 255; v[i].fa = e.fa; v[i].fb = e.fb; }
}
static bool figure;                                        // the polygon is a flat figure at a known distance
static void hi_tri(const Vx &a, const Vx &b, const Vx &c, bool tex, bool raw, bool semi, int cx, int cy, int i0, int i1, int i2, bool gour) {
    int mnx = std::min({ a.x, b.x, c.x }), mxx = std::max({ a.x, b.x, c.x }), mny = std::min({ a.y, b.y, c.y }), mxy = std::max({ a.y, b.y, c.y });
    if (mxx - mnx > 1023 || mxy - mny > 511) return;
    HiVx v[3]; const Vx *p[3] = { &a, &b, &c }; for (int i = 0; i < 3; i++) v[i] = { (float)p[i]->x, (float)p[i]->y, (float)p[i]->r, (float)p[i]->g, (float)p[i]->b, (float)p[i]->u, (float)p[i]->v };
    if (figure) for (int i = 0; i < 3; i++) { v[i].iz = 1 / hi_extra.z; v[i].sx = p[i]->x - ox - 160; v[i].sy = p[i]->y - oy - 120; v[i].fa = scene.fa; v[i].fb = scene.fb; } else enhance(v, i0, i1, i2, raw, gour); gpu_sink->tris(v, 3, hi_m0(tex, raw, semi), cx | cy << 10, hi_m2());
}
static void hi_quad(float x, float y, float w, float h, u32 c, float u, float v, u32 m0, u32 m1) {
    float r = c & 255, g = c >> 8 & 255, b = c >> 16 & 255;
    HiVx q[4] = { { x, y, r, g, b, u, v }, { x + w, y, r, g, b, u + w, v }, { x, y + h, r, g, b, u, v + h }, { x + w, y + h, r, g, b, u + w, v + h } };
    HiVx t[6] = { q[0], q[1], q[2], q[1], q[3], q[2] }; gpu_sink->tris(t, 6, m0, m1, hi_m2());
}
static void hi_line(int xa, int ya, u32 ca, int xb, int yb, u32 cb, bool semi) {
    bool flat = std::abs(xb - xa) >= std::abs(yb - ya); if (flat ? xa > xb : ya > yb) { std::swap(xa, xb); std::swap(ya, yb); std::swap(ca, cb); }
    float ex = flat ? 1 : 0, ey = flat ? 0 : 1; auto mk = [](float x, float y, u32 c) { return HiVx{ x, y, (float)(c & 255), (float)(c >> 8 & 255), (float)(c >> 16 & 255), 0, 0 }; };
    HiVx a = mk(xa, ya, ca), b = mk(xa + ey, ya + ex, ca), c = mk(xb + ex, yb + ey, cb), d = mk(xb + 1, yb + 1, cb);
    HiVx t[6] = { a, b, c, b, d, c }; gpu_sink->tris(t, 6, hi_m0(false, false, semi), 0, hi_m2());
}
static void line(int xa, int ya, u32 ca, int xb, int yb, u32 cb, bool semi) {
    int n = std::max(std::abs(xb - xa), std::abs(yb - ya)); if (n > 1023) return;
    if (gpu_sink) hi_line(xa, ya, ca, xb, yb, cb, semi);
    for (int i = 0; i <= n; i++) { int k = n ? n : 1; int x = xa + (xb - xa) * i / k, y = ya + (yb - ya) * i / k;
        if (x < ax1 || x > ax2 || y < ay1 || y > ay2) continue;
        auto ch = [&](int s) { int p = ca >> s & 255, q = cb >> s & 255; return p + (q - p) * i / k; };
        put(x, y, ch(0), ch(8), ch(16), semi, false, dith); }
}
static int sx(u32 v) { return ((s32)(v << 21) >> 21); } static int sy(u32 v) { return ((s32)(v << 5) >> 21); }
static int length(u32 c) {
    c >>= 24;
    if (c >= 0x20 && c < 0x40) { int n = c & 8 ? 4 : 3; return 1 + n + (c & 4 ? n : 0) + (c & 16 ? n - 1 : 0); }
    if (c >= 0x40 && c < 0x60) return c & 16 ? 4 : 3;
    if (c >= 0x60 && c < 0x80) return 2 + (c & 4 ? 1 : 0) + ((c & 0x18) == 0 ? 1 : 0);
    if (c == 2) return 3; if (c >= 0x80 && c < 0xa0) return 4; if (c >= 0xa0 && c < 0xe0) return 3; return 1;
}
static void run() {
    u32 c = fifo[0] >> 24; const u32 *f = fifo; bool semi = c & 2, raw = c & 1; gpu_prims++;
    if (f[0] == 0x62ffffff && !f[1] && f[2] == 0x00f00140) { scene_shot(); if (!shot_flash) return; }      // the white flash of a shot
    if (f[0] == 0x600000ff && !(f[1] >> 16) && f[2] >> 16 == 40) scene_hurt();
    if (c == 2) { int x = f[1] & 0x3f0, y = f[1] >> 16 & 1023, w = ((f[2] & 1023) + 15) & ~15, h = f[2] >> 16 & 1023; if (gpu_sink) gpu_sink->before_write(); u16 v = (f[0] >> 3 & 31) | (f[0] >> 11 & 31) << 5 | (f[0] >> 19 & 31) << 10;
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) V(x + i, y + j) = v; if (gpu_sink) gpu_sink->after_write(x, y, w, h);
        if (gpu_wide && w >= 320 && y < 240) for (int p = 0; p < 2; p++) if (x <= p * 320 && x + w >= p * 320 + 320) side_fill(p, y, y + h, v); }
    else if (c >= 0x20 && c < 0x40) { int n = c & 8 ? 4 : 3; bool tex = c & 4, g = c & 16; Vx v[4]; int cx = 0, cy = 0; const u32 *p = f; u32 col = *p++;
        for (int i = 0; i < n; i++) { if (i && g) col = *p++; v[i].r = col & 255; v[i].g = col >> 8 & 255; v[i].b = col >> 16 & 255;
            v[i].x = sx(*p) + ox; v[i].y = sy(*p) + oy; p++;
            if (tex) { v[i].u = *p & 255; v[i].v = *p >> 8 & 255; if (i == 0) { cx = (*p >> 16 & 63) * 16; cy = *p >> 22 & 1023; } if (i == 1) tpage((*p >> 16 & ~0x1800u) | (stat_ & 0x1800)); p++; } else v[i].u = v[i].v = 0; }
        if (n == 4 && !tex && side_clip()) { auto [lo, hi] = std::minmax({ v[0].x, v[1].x, v[2].x, v[3].x });   // a flash or fade over the whole picture
            if (lo <= ax1 && hi >= ax2 && std::all_of(v, v + 4, [&](const Vx &q) { return q.x == lo || q.x == hi; })) {
                side_flat = true; auto [top, end] = std::minmax({ v[0].y, v[1].y, v[2].y, v[3].y }); if (end - top >= 150) for (auto &q : v) { q.x += q.x == lo ? -WIDE_M : WIDE_M; if (ay1 == 40 && q.y == top && top < 44) q.y = 0; } } }
        if (gpu_sink && n == 4 && tex && !g && fifo_k[1] != 1 && effects.draw()) { hi_extra = scene_figure(f, gpu_at, oy); if (hi_extra.flags & X_DEPTH) figure = true; }
        if (gpu_sink) { int st = 1 + tex + g; hi_tri(v[0], v[1], v[2], tex, raw, semi, cx, cy, 1, 1 + st, 1 + 2 * st, g); if (n == 4) hi_tri(v[1], v[3], v[2], tex, raw, semi, cx, cy, 1 + st, 1 + 3 * st, 1 + 2 * st, g); hi_extra = {}; figure = false; }
        if (!strips) { tri(v[0], v[1], v[2], tex, raw, semi, g, cx, cy); if (n == 4) tri(v[1], v[3], v[2], tex, raw, semi, g, cx, cy); }
        sides([&] { tri(v[0], v[1], v[2], tex, raw, semi, g, cx, cy); if (n == 4) tri(v[1], v[3], v[2], tex, raw, semi, g, cx, cy); }); side_flat = false; }
    else if (c >= 0x40 && c < 0x60) { bool g = c & 16; int xa = sx(f[1]), ya = sy(f[1]); u32 cb = g ? f[2] : f[0]; u32 e = f[g ? 3 : 2]; int xb = sx(e), yb = sy(e);
        line(xa + ox, ya + oy, f[0], xb + ox, yb + oy, cb, semi); if (c & 8) { poly_line = true; lx = xb; ly = yb; lcol = cb; lhas = false; return; } }
    else if (c >= 0x60 && c < 0x80) { int k = c >> 3 & 3, x = sx(f[1]) + ox, y = sy(f[1]) + oy, u = 0, v = 0, cx = 0, cy = 0, i = 2; bool tex = c & 4;
        if (tex) { u = f[2] & 255; v = f[2] >> 8 & 255; cx = (f[2] >> 16 & 63) * 16; cy = f[2] >> 22 & 1023; i++; }
        int w = k == 1 ? 1 : k == 2 ? 8 : 16, h = w; if (!k) { w = f[i] & 1023; h = f[i] >> 16 & 1023; }
        if (!tex && h >= 150 && side_clip() && x <= ax1 && x + w >= ax1 + 319) { side_flat = true; x -= WIDE_M; w += 2 * WIDE_M; if (ay1 == 40 && y > 0 && y < 44) { h += y; y = 0; } }
        if (gpu_sink && w && h) { if (!side_flat) hi_extra.flags = X_HUD; hi_quad(x, y, w, h, f[0], u, v, hi_m0(tex, raw, semi), cx | cy << 10); hi_extra = {}; }
        auto draw = [&] { int a = std::max(x, ax1), e = std::min(x + w - 1, ax2); if (a > e) return;
            if (plain(e)) { const RowFn fn = row_fn(tex_kind(tex), semi, false); for (int j = std::max(0, ay1 - y); j < h && y + j <= ay2; j++) fn(a, e - a + 1, y + j, f[0] & 255, f[0] >> 8 & 255, f[0] >> 16 & 255, raw, Walk{ u + a - x, 0, 1, 0 }, Walk{ v + j, 0, 0, 0 }, 1, cx, cy); return; }
            for (int j = std::max(0, ay1 - y); j < h && y + j <= ay2; j++) for (int q = std::max(0, ax1 - x); q < w && x + q <= ax2; q++)
            shade(x + q, y + j, f[0] & 255, f[0] >> 8 & 255, f[0] >> 16 & 255, u + q, v + j, tex, raw, semi, false, cx, cy); }; draw(); sides(draw); side_flat = false; }
    else if (c >= 0x80 && c < 0xa0) { int w = ((f[3] - 1) & 1023) + 1, h = (((f[3] >> 16) - 1) & 1023) + 1; if (gpu_sink) gpu_sink->before_write();
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { u16 s = V(f[1] + i, (f[1] >> 16) + j); u16 &d = V(f[2] + i, (f[2] >> 16) + j); if (!(chkm && d & 0x8000)) d = s | (setm ? 0x8000 : 0); } if (gpu_sink) gpu_sink->after_write(f[2] & 1023, f[2] >> 16 & 1023, w, h); }
    else if (c >= 0xa0 && c < 0xe0) { up_x = f[1] & 1023; up_y = f[1] >> 16 & 1023; up_w = ((f[2] - 1) & 1023) + 1; up_h = (((f[2] >> 16) - 1) & 1023) + 1; up_i = dn_i = 0; if (trace_io) fprintf(stderr, "gpu: image %02x %d,%d %dx%d\n", c, up_x, up_y, up_w, up_h); if (c < 0xc0) { up = true; if (gpu_sink) gpu_sink->before_write(); } else dn = true; }
    else switch (c) { case 0xe1: tpage(f[0]); break;
        case 0xe2: tww = 255 & ~((f[0] & 31) << 3); twh = 255 & ~((f[0] >> 5 & 31) << 3); twx = (f[0] >> 10 & 31) << 3; twy = (f[0] >> 15 & 31) << 3; break;
        case 0xe3: ax1 = f[0] & 1023; ay1 = f[0] >> 12 & 1023; if (gpu_sink) gpu_sink->clip(ax1, ay1, ax2, ay2); break; case 0xe4: ax2 = f[0] & 1023; ay2 = f[0] >> 12 & 1023; if (gpu_sink) gpu_sink->clip(ax1, ay1, ax2, ay2); break;
        case 0xe5: ox = (s32)(f[0] << 21) >> 21; oy = (s32)(f[0] << 9) >> 21; break;
        case 0xe6: if (trace_io && (f[0] & 3)) fprintf(stderr, "gpu: mask %x\n", f[0] & 3); setm = f[0] & 1; chkm = f[0] & 2; break; }
}
void gpu_strips_only(bool on) {
    static int x, y, a, m; static bool d, t; static u32 s; if (on == strips) return; strips = on;
    if (on) { x = tpx; y = tpy; a = abr; m = tpm; d = dith; t = ti; s = stat_ & 0x1fff; } else { tpx = x; tpy = y; abr = a; tpm = m; dith = d; ti = t; stat_ = (stat_ & ~0x1fff) | s; }
    if (gpu_sink) gpu_sink->strips_only(on);
}
void gpu_gp0(u32 v, const Exact *e, u8 kind) {
    if (up) { for (int k = 0; k < 2; k++, v >>= 16) { u16 &d = V(up_x + up_i % up_w, up_y + up_i / up_w); if (!(chkm && d & 0x8000)) d = (u16)v | (setm ? 0x8000 : 0); if (++up_i >= up_w * up_h) { up = false; if (gpu_sink) gpu_sink->after_write(up_x, up_y, up_w, up_h); break; } } return; }
    if (poly_line) { bool g = fifo[0] >> 28 & 1; if ((v & 0xf000f000) == 0x50005000) { poly_line = false; return; }
        if (g && !lhas) { fifo[1] = v; lhas = true; return; } u32 col = g ? fifo[1] : lcol; lhas = false;
        line(lx + ox, ly + oy, lcol, sx(v) + ox, sy(v) + oy, col, fifo[0] >> 25 & 1); lx = sx(v); ly = sy(v); lcol = col; return; }
    if (!fn) need = length(v);
    fifo_e[fn] = e; fifo_k[fn] = kind; fifo[fn++] = v; if (fn >= need) { fn = 0; run(); }
}
u32 gpu_read() {
    if (!dn) return info; u32 r = 0;
    for (int k = 0; k < 2 && dn; k++) { r |= (u32)V(up_x + dn_i % up_w, up_y + dn_i / up_w) << 16 * k; if (++dn_i >= up_w * up_h) dn = false; }
    return r;
}
u32 gpu_status() { u32 s = (stat_ & ~0x08000000) | 0x14000000 | (dn ? 0x08000000 : 0); int d = s >> 29 & 3; s &= ~0x02000000; if (d == 1 || d == 2 || (d == 3 && dn)) s |= 0x02000000; return s; }
void gpu_vblank() {
    stat_ ^= 0x80000000; scene_vblank(); if (!gpu_wide) return; Display s = gpu_display();
    if (s.w != 320 || s.y || s.x % 320 || s.x >= 640) side_target = 0; else if (++side_quiet >= 8) side_judge(s.x / 320);   // no page flips: one-buffer screen
    float d = side_target - gpu_side_level; gpu_side_level += std::clamp(d, -.1f, .1f); }
void gpu_gp1(u32 v) {
    switch (v >> 24 & 0x3f) {
    case 0: gpu_reset(); break; case 1: fn = 0; up = dn = poly_line = false; break; case 2: stat_ &= ~0x01000000; break;
    case 3: stat_ = (stat_ & ~0x800000) | (v & 1) << 23; break; case 4: stat_ = (stat_ & ~0x60000000) | (v & 3) << 29; break;
    case 5: { int ox_ = dx; dx = v & 1023; dy = v >> 12 & 1023; if (dx != ox_ && dy == 0 && (dx == 0 || dx == 320)) side_shown(dx / 320); break; } case 6: hx1 = v & 4095; hx2 = v >> 12 & 4095; break;
    case 7: vy1 = v & 1023; vy2 = v >> 10 & 1023; break;
    case 8: stat_ = (stat_ & ~0x7f0000) | (v & 63) << 17 | (v & 64) << 10; break;
    case 0x10: switch (v & 15) { case 3: info = ax1 | ay1 << 12; break; case 4: info = ax2 | ay2 << 12; break; case 5: info = (ox & 2047) | (oy & 2047) << 12; break; case 7: info = 1; break; case 8: info = 0; break; } break;
    }
}
Display gpu_display() {
    static const int W[4] = { 256, 320, 512, 640 }; int w = stat_ & 0x10000 ? 368 : W[stat_ >> 17 & 3];
    bool il = (stat_ & 0x80000) && (stat_ & 0x400000); int h = vy2 - vy1; if (h <= 0 || h > 256) h = 240;
    return { dx, dy, w, il ? h * 2 : h, !(stat_ & 0x800000), (stat_ & 0x200000) != 0 };
}
