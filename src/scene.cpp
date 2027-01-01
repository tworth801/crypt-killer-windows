#include "scene.h"
#include <algorithm>
#include <cmath>
Effects effects; bool shot_flash = true; Scene scene; float gte_centre[3] = { 160, 120, 512 };
static u32 base; static int slot; static bool listed;      // the ordering table runs from far to near; its last entry (base) is the layer on top of everything
static u32 rw(u32 a) { u32 v; memcpy(&v, ram + (a & (RAM_SIZE - 4)), 4); return v; }
static int px(u32 v) { return (s32)(v << 21) >> 21; } static int py(u32 v) { return (s32)(v << 5) >> 21; }
constexpr int LAYER = 32, SKY = 480;                       // depth per entry of the table; anything further is background
struct Fig { u32 at, col, tp, clut; int x0, y0, x1, y1, u0, v0, u1, v1, slot, group; float glow, rgb[3]; bool shadow, blood; };
struct Group { int x0, y0, x1, y1, slot; };
struct Hit { float x, y; int slot, left; }; static std::vector<Hit> hits; static std::vector<std::pair<u32, int>> hit_at;
static int shot, muzzle, held[3], hurt;

static u16 texel(u32 tp, u32 clut, int u, int v) {         // the same lookup as the video chip, without texture windows
    auto V = [](int x, int y) { return vram[(y & 1023) << 10 | (x & 1023)]; }; const int x = (tp & 15) * 64, y = (tp & 0x60) << 3, m = tp >> 9 & 3, cx = (clut & 63) * 16, cy = clut >> 6 & 1023; const bool ti = tp >> 13 & 1; u &= 255; v &= 255;
    if (m == 0) { u16 w = ti ? V(x + ((u >> 2) & ~0x3c) + (v << 2 & 0x3c), y + (v & ~15) + (u >> 4 & 15)) : V(x + (u >> 2), y + v); return V(cx + (w >> (u & 3) * 4 & 15), cy); }
    if (m == 1) { u16 w = ti ? V(x + ((u >> 1) & ~0x78) + (u << 2 & 0x40) + (v << 3 & 0x38), y + (v & ~7) + (u >> 5 & 7)) : V(x + (u >> 1), y + v); return V(cx + (w >> (u & 1) * 8 & 255), cy); }
    return V(x + u, y + v);
}
// How much of a figure is fire, sparks or another light: full, strongly coloured texels. Also gives their average colour.
static float glow(u32 tp, u32 clut, int u0, int v0, int u1, int v1, float *rgb, bool flat, bool *blood = nullptr) {   // flat: the layer with texts, where only sparks give light
    int n = 0, hot = 0, all[3] = {}; float sum[3] = {};
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) { u16 t = texel(tp, clut, u0 + (u1 - u0) * (2 * i + 1) / 16, v0 + (v1 - v0) * (2 * j + 1) / 16); if (!t) continue; n++;
        int c[3] = { t & 31, t >> 5 & 31, t >> 10 & 31 }, hi = std::max({ c[0], c[1], c[2] }), lo = std::min({ c[0], c[1], c[2] }); for (int k = 0; k < 3; k++) all[k] += c[k]; if (hi >= 29 && hi - lo >= 12) hot++; if (hi >= 24) for (int k = 0; k < 3; k++) sum[k] += c[k]; }
    float m = std::max({ sum[0], sum[1], sum[2], 1.f }); for (int k = 0; k < 3; k++) rgb[k] = sum[k] / m;
    if (blood) *blood = all[0] > 0 && (all[1] + all[2]) * 3 < all[0];      // only red: blood, or a wound of the player
    const bool known = clut == 0x3c40 || clut == 0x3c45 || clut == 0x3d40;      // palettes of the sparks and flames that every level shares
    return n < 3 ? 0 : known ? 1 : flat ? 0 : hot > n * .4f ? std::min(1.f, hot * 1.5f / n) : 0;
}
static void bounds(const u32 *f, Fig &q) {
    q.x0 = q.y0 = 9999; q.x1 = q.y1 = -9999; for (int i = 1; i < 9; i += 2) { int x = px(f[i]), y = py(f[i]); q.x0 = std::min(q.x0, x); q.x1 = std::max(q.x1, x); q.y0 = std::min(q.y0, y); q.y1 = std::max(q.y1, y); }
    int a = f[2] & 255, b = f[8] & 255, c = f[2] >> 8 & 255, d = f[8] >> 8 & 255; q.u0 = std::min(a, b); q.u1 = std::max(a, b); q.v0 = std::min(c, d); q.v1 = std::max(c, d);
}
static bool solid(const Fig &q, const u32 *f, int x, int y) {   // is there something of the figure at this place on the screen?
    if (x < q.x0 || x >= q.x1 || y < q.y0 || y >= q.y1) return false; float s = (x + .5f - px(f[1])) / (px(f[3]) - px(f[1])), t = (y + .5f - py(f[1])) / (py(f[5]) - py(f[1]));
    int u = f[2] & 255, v = f[2] >> 8 & 255; return texel(q.tp, q.clut, (int)(u + s * ((int)(f[4] & 255) - u)), (int)(v + t * ((int)(f[6] >> 8 & 255) - v))) != 0;
}
void scene_slot(u32 at) { slot = listed && at <= base + 0 ? 0 : listed ? (int)(at - base) / 4 : -1; if (slot > 0x3ff) slot = -1; }
void scene_shot() { shot = 1; if (shot_flash) scene.flash = 3; }
void scene_hurt() { if (!hurt) scene.shake = 1; hurt = 12; }    // the panel blinks for half a second: one shake
void scene_vblank() {
    for (int p = 0; p < 3; p++) held[p] = inputs.trigger[p] ? 10 : std::max(0, held[p] - 1); if (hurt) hurt--; if (scene.flash) scene.flash--;
    scene.shake = std::max(0.f, scene.shake - 1 / 16.f); scene.mix = std::clamp(scene.mix + (scene.on ? .05f : -.05f), 0.f, 1.f);
}
void scene_scan(u32 list) {
    listed = false; if (!effects.draw() || !gpu_sink) { scene.on = false; scene.lights = scene.blobs = 0; hits.clear(); hit_at.clear(); shot = muzzle = 0; return; }
    static std::vector<u32> cells; static std::vector<Fig> figs; static std::vector<int> root; cells.clear(); figs.clear(); int empty = 0, solid3d = 0; u32 a = list; base = 0;
    for (int guard = 0; guard < 0x40000; guard++) { u32 h = rw(a); if (h >> 24) { if (!extra_flag[(a & (RAM_SIZE - 1)) >> 2]) cells.push_back(a & 0xffffff); } else { base = a & 0xffffff; cells.push_back(base | 0x80000000); empty++; } a = h & 0xffffff; if (a & 0x800000) break; }
    if (empty < 256) return;                               // not a picture, for example only the white flash
    gpu_sink->before_write(); listed = true; hit_at.clear(); scene.lights = scene.blobs = 0; int at_slot = 0, fogs = 0; float fa = 0, fb = 0; struct Face { int x0, y0, x1, y1; float z; int x[3], y[3]; float d[3]; }; static std::vector<Face> faces; faces.clear();
    for (u32 c : cells) {
        if (c >> 31) { at_slot = (int)((c & 0xffffff) - base) / 4; continue; }
        int k = rw(c) >> 24; if (k > 15) continue; u32 f[16]; for (int i = 0; i < k; i++) f[i] = rw(c + 4 + i * 4); const u32 op = f[0] >> 24, q = ((c + 4) & (RAM_SIZE - 1)) >> 2;
        if (op >= 0x20 && op < 0x28 && (op & 4) && k >= 7) { if (exact_kind[q + 1] != 1) continue; solid3d++; int X[3] = { px(f[1]), px(f[3]), px(f[5]) }, Y[3] = { py(f[1]), py(f[3]), py(f[5]) };
            faces.push_back({ std::min({ X[0], X[1], X[2] }), std::min({ Y[0], Y[1], Y[2] }), std::max({ X[0], X[1], X[2] }), std::max({ Y[0], Y[1], Y[2] }), exact[q + 1].z, { X[0], X[1], X[2] }, { Y[0], Y[1], Y[2] }, {} }); { Face &t = faces.back(); int st = (k - 1) / 3; for (int j = 0; j < 3; j++) { const u32 w = q + 1 + j * st; t.d[j] = exact_kind[w] == 1 ? exact[w].z : 0; } }
            if (exact_kind[q] == 2) { const Exact &e = exact[q]; if (!fogs) { fa = e.fa; fb = e.fb; } fogs += e.fa == fa && e.fb == fb ? 1 : -1; if (fogs < 0) fogs = 0; } }
        else if (op >= 0x2c && op < 0x30 && k >= 9 && at_slot < SKY) { Fig g{}; g.at = c; g.col = f[0]; g.tp = f[4] >> 16; g.clut = f[2] >> 16; bounds(f, g); g.slot = at_slot; g.shadow = f[0] == 0x2e101010; if (!g.shadow) g.glow = glow(g.tp, g.clut, g.u0, g.v0, g.u1, g.v1, g.rgb, g.slot < 1, &g.blood); if (g.x1 > g.x0 && g.y1 > g.y0) figs.push_back(g); }
    }
    scene.on = solid3d >= 20; if (!scene.on) { hits.clear(); shot = muzzle = 0; return; }
    scene.cam[0] = gte_centre[0]; scene.cam[1] = gte_centre[1]; scene.cam[2] = std::max(1.f, gte_centre[2]); scene.fa = fogs ? fa : 0; scene.fb = fogs ? fb : 0; const float H = scene.cam[2];
    // figures are put together from several pieces: find the pieces that belong together
    const int n = (int)figs.size(); root.resize(n); for (int i = 0; i < n; i++) root[i] = i; auto top = [&](int i) { while (root[i] != i) i = root[i] = root[root[i]]; return i; };
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) { const Fig &p = figs[i], &q = figs[j]; if (p.shadow || q.shadow || p.blood != q.blood || p.slot < 1 || q.slot < 1 || std::abs(p.slot - q.slot) > 2 || (p.glow > 0) != (q.glow > 0) || ((p.col ^ q.col) & 0xffffff)) continue;
        if (p.x0 - 2 <= q.x1 && q.x0 - 2 <= p.x1 && p.y0 - 2 <= q.y1 && q.y0 - 2 <= p.y1) root[top(i)] = top(j); }
    static std::vector<Group> gs; gs.assign(n, { 9999, 9999, -9999, -9999, 9999 }); for (int i = 0; i < n; i++) { Fig &q = figs[i]; q.group = top(i); Group &g = gs[q.group]; g.x0 = std::min(g.x0, q.x0); g.y0 = std::min(g.y0, q.y0); g.x1 = std::max(g.x1, q.x1); g.y1 = std::max(g.y1, q.y1); g.slot = std::min(g.slot, q.slot); }
    auto cmd = [&](const Fig &q, u32 *f) { for (int i = 0; i < 9; i++) f[i] = rw(q.at + 4 + i * 4); };
    // ---- who was hit? ----
    if (shot) { muzzle = 3; for (int p = 0; p < 3; p++) if (held[p]) { int x = inputs.gun_x[p] - GUN_X0, y = inputs.gun_y[p] - GUN_Y0 - 20, best = -1; u32 f[9];
            for (int i = 0; i < n; i++) { const Fig &q = figs[i]; if (q.shadow || q.blood || q.slot < 1 || q.glow > 0 || (best >= 0 && figs[best].slot <= q.slot)) continue; cmd(q, f); bool in = false; for (int dy = -3; dy <= 3 && !in; dy += 3) for (int dx = -3; dx <= 3 && !in; dx += 3) in = solid(q, f, x + dx, y + dy); if (in) best = i; }
            if (best >= 0) { const Group &g = gs[figs[best].group]; hits.push_back({ (g.x0 + g.x1) / 2.f, (g.y0 + g.y1) / 2.f, g.slot, 4 }); } } shot = 0; }
    for (auto &h : hits) { float near_ = 1e9f; int who = -1; for (int i = 0; i < n; i++) if (figs[i].group == i && !figs[i].shadow && !figs[i].blood && figs[i].slot > 0 && figs[i].glow == 0) { const Group &g = gs[i]; float d = std::hypot((g.x0 + g.x1) / 2.f - h.x, (g.y0 + g.y1) / 2.f - h.y) + 4 * std::abs(g.slot - h.slot); if (d < near_) { near_ = d; who = i; } }
        h.left--; if (who < 0 || near_ > 50) { h.left = 0; continue; } const Group &g = gs[who]; h.x = (g.x0 + g.x1) / 2.f; h.y = (g.y0 + g.y1) / 2.f; h.slot = g.slot; static const int A[4] = { 0, 90, 150, 215 }; for (auto &q : figs) if (q.group == who) hit_at.push_back({ q.at, A[h.left & 3] }); }
    hits.erase(std::remove_if(hits.begin(), hits.end(), [](const Hit &h) { return h.left <= 0; }), hits.end());
    // ---- lights ----
    struct L { float w, v[7]; }; static std::vector<L> ls; ls.clear(); const float power = effects.lights == 2 ? 1 : .6f;
    if (muzzle) { float s = muzzle / 3.f * (effects.muzzle == 2 ? 1 : .6f); if (effects.muzzle) ls.push_back({ 100, { 0, 0, 40, 3200, 1.0f * s, .82f * s, .55f * s } }); muzzle--; }
    for (auto &q : figs) if (q.glow > 0) { float w = q.x1 - q.x0, h = q.y1 - q.y0, size = std::sqrt(w * h); if (size < 7 || (q.slot < 1 && q.y1 <= 20)) continue; float cx = (q.x0 + q.x1) / 2.f, cy = (q.y0 + q.y1) / 2.f, z = (q.slot + .5f) * LAYER;
        if (q.slot < 1) { z = 900; for (auto &t : faces) if (cx >= t.x0 && cx <= t.x1 && cy >= t.y0 && cy <= t.y1) z = t.z; for (auto &o : figs) if (o.slot > 0 && !o.shadow && o.slot < z / LAYER && cx >= o.x0 && cx <= o.x1 && cy >= o.y0 && cy <= o.y1) z = (o.slot + .5f) * LAYER; }      // sparks are drawn on top: they belong to what is behind them
        z = std::max(60.f, z - 60); float s = std::min(1.3f, size / 26) * q.glow * power; L l{ size * z, { (cx - scene.cam[0]) * z / H, (cy - scene.cam[1]) * z / H, z, 350 + size * 3.5f * z / H + size * 6, q.rgb[0] * s, q.rgb[1] * s, q.rgb[2] * s } };
        if (size >= 75 && !hurt && scene.shake < .1f) { scene.shake = .6f; hurt = 30; }
        bool same = false; for (auto &o : ls) if (o.v[2] != 40) { float dx = o.v[0] - l.v[0], dy = o.v[1] - l.v[1], dz = o.v[2] - l.v[2]; if (dx * dx + dy * dy + dz * dz < 150 * 150) { for (int k = 4; k < 7; k++) o.v[k] = std::max(o.v[k], l.v[k]); o.v[3] = std::max(o.v[3], l.v[3]); o.w = std::max(o.w, l.w); same = true; break; } } if (!same) ls.push_back(l); }
    if (!effects.lights) ls.erase(std::remove_if(ls.begin(), ls.end(), [](const L &l) { return l.v[2] != 40; }), ls.end());
    { std::stable_sort(ls.begin(), ls.end(), [](const L &p, const L &q) { return (p.v[2] == 40) != (q.v[2] == 40) ? p.v[2] == 40 : p.w > q.w; }); for (auto &l : ls) if (scene.lights < MAX_LIGHTS) memcpy(scene.light[scene.lights++], l.v, sizeof l.v); }
    // ---- where figures stand ----
    if (effects.shadows) for (int i = 0; i < n && scene.blobs < MAX_BLOBS; i++) { if (figs[i].group != i || figs[i].shadow || figs[i].blood || figs[i].glow > 0 || figs[i].slot < 3) continue; const Group &g = gs[i]; float z = (g.slot + .5f) * LAYER; const float tall = (g.y1 - g.y0) * z / H; if (tall < 45 || g.y1 > 260) continue;
        int foot = -9999, l = 9999, r = -9999; u32 f[9]; const int from = g.y1 - std::max(4, (g.y1 - g.y0) / 5);      // the lowest row with something in it, and how wide the feet are
        for (auto &q : figs) if (q.group == i && q.y1 > from) { cmd(q, f); int sx = std::max(1, (q.x1 - q.x0) / 24), sy = std::max(1, (q.y1 - from) / 24); for (int y = std::max(q.y0, from); y < q.y1; y += sy) for (int x = q.x0; x < q.x1; x += sx) if (solid(q, f, x, y)) { foot = std::max(foot, y + 1); l = std::min(l, x); r = std::max(r, x + 1); } }
        if (foot < 0 || r <= l) continue;
        const float fx = (l + r) / 2.f, fy = foot - 1.f; float ground = 0;             // the floor under the feet: the scenery there must be at nearly the same distance
        for (auto &t : faces) { if (fx < t.x0 || fx > t.x1 || fy < t.y0 || fy > t.y1 || !t.d[0] || !t.d[1] || !t.d[2]) continue; float D = (float)(t.y[1] - t.y[2]) * (t.x[0] - t.x[2]) + (float)(t.x[2] - t.x[1]) * (t.y[0] - t.y[2]); if (!D) continue;
            float a = ((t.y[1] - t.y[2]) * (fx - t.x[2]) + (t.x[2] - t.x[1]) * (fy - t.y[2])) / D, b = ((t.y[2] - t.y[0]) * (fx - t.x[2]) + (t.x[0] - t.x[2]) * (fy - t.y[2])) / D, c = 1 - a - b; if (a < -.01f || b < -.01f || c < -.01f) continue;
            float d = 1 / (a / t.d[0] + b / t.d[1] + c / t.d[2]); if (std::fabs(d - z) < std::fabs(ground - z)) ground = d; }
        if (ground < z * .94f - 40 || ground > z * 1.1f + 40) continue; z = ground; float w = std::clamp((r - l) * .9f, (g.x1 - g.x0) * .45f, (g.x1 - g.x0) * .8f) * z / H; float *b = scene.blob[scene.blobs++]; b[0] = ((l + r) / 2.f - scene.cam[0]) * z / H; b[1] = (foot - scene.cam[1]) * z / H; b[2] = z; b[3] = std::clamp(w, 20.f, 260.f); }
}
Extra scene_figure(const u32 *f, u32 at, int oy) {
    Extra x; if (!listed || slot < 0) return x; Fig q{}; bounds(f, q); x.uv = q.u0 | q.v0 << 8 | q.u1 << 16 | (u32)q.v1 << 24;
    if (!scene.on) return x; if (slot == 0 && oy == 0) { x.flags = X_HUD; return x; }      // status bar
    x.flags = X_FILTER; if (slot >= SKY) return x; if (f[0] == 0x2e101010) { x.flags |= X_SHADOW; return x; }
    float rgb[3], g = glow(f[4] >> 16, f[2] >> 16, q.u0, q.v0, q.u1, q.v1, rgb, slot < 1); x.flags |= (u32)(g * 255) << X_GLOW; if (slot == 0 && g == 0) x.flags |= X_HUD;
    if (slot > 0 && g == 0) { x.flags |= X_DEPTH; x.z = (slot + .5f) * LAYER; } if (effects.hit) for (auto &h : hit_at) if (h.first == (at & 0xffffff)) x.flags |= (u32)h.second << X_HIT;
    return x;
}
