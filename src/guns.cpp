#include "guns.h"
#include "pads.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
struct Gun { std::wstring guid, path; int ax = -1, ay = -1; float left = 0, right = 0, top = 0, bottom = 0; int button[4] = { -1, -1, -1, -1 }; unsigned id = 0; float x = .5f, y = .5f; bool fresh = true; bool set() const { return ax >= 0; } };     // button: shoot, reload, start, coin
static Gun guns[GUNS];
static const Stick *stick(unsigned id) { if (id) for (auto &s : sticks_get()) if (s.id == id) return &s; return nullptr; }
static bool down(const Stick &s, int b) { return b >= 0 && b < (int)s.buttons.size() && s.buttons[b]; }

// ---- cryptkiller.ini: Gun1Device=id|path  Gun1Axes=x,y,left,right,top,bottom  Gun1Buttons=shoot,reload,start,coin (from 1; 0 = none) ----
void guns_load(const std::wstring &ini) {
    for (int i = 0; i < GUNS; i++) { Gun g; const std::wstring k = L"Gun" + std::to_wstring(i + 1); wchar_t v[1024]; auto read = [&](const wchar_t *n) { GetPrivateProfileStringW(L"CryptKiller", (k + n).c_str(), L"", v, 1024, ini.c_str()); return v; };
        auto numbers = [&](int *to, int n) { const wchar_t *p = v; for (int j = 0; j < n; j++) { wchar_t *e; to[j] = (int)wcstol(p, &e, 10); if (e == p) return false; p = e; while (*p == L',' || *p == L' ') p++; } return true; };
        int a[6], b[4]; std::wstring d = read(L"Device"); auto bar = d.find(L'|'); if (bar == d.npos) { guns[i] = g; continue; } g.guid = d.substr(0, bar); g.path = d.substr(bar + 1);
        read(L"Axes"); if (!numbers(a, 6) || a[0] < 1 || a[1] < 1 || a[0] == a[1] || a[2] == a[3] || a[4] == a[5]) { guns[i] = {}; continue; } g.ax = a[0] - 1; g.ay = a[1] - 1; g.left = a[2]; g.right = a[3]; g.top = a[4]; g.bottom = a[5];
        read(L"Buttons"); if (numbers(b, 4)) for (int j = 0; j < 4; j++) g.button[j] = b[j] - 1; guns[i] = g; }
}
bool guns_save(const std::wstring &ini) {
    bool ok = true; for (int i = 0; i < GUNS; i++) { const Gun &g = guns[i]; const std::wstring k = L"Gun" + std::to_wstring(i + 1); auto put = [&](const wchar_t *n, const std::wstring &v) { ok &= WritePrivateProfileStringW(L"CryptKiller", (k + n).c_str(), g.set() ? v.c_str() : nullptr, ini.c_str()) || !g.set(); };
        auto list = [](std::initializer_list<float> l) { std::wstring s; for (float f : l) s += (s.empty() ? L"" : L",") + std::to_wstring((int)std::lround(f)); return s; };
        put(L"Device", g.guid + L"|" + g.path); put(L"Axes", list({ g.ax + 1.f, g.ay + 1.f, g.left, g.right, g.top, g.bottom })); put(L"Buttons", list({ g.button[0] + 1.f, g.button[1] + 1.f, g.button[2] + 1.f, g.button[3] + 1.f })); }
    return ok;
}

// ---- playing ----
static int setup = -1, step;
static void find() {                                      // which connected device belongs to which player. The one it had, then the same USB port, then the same kind of device
    const auto &all = sticks_get(); for (auto &g : guns) { if (!g.set() || !stick(g.id)) g.id = 0; if (g.set() && !g.id) for (auto &s : all) if (!g.path.empty() && s.path == g.path && s.guid == g.guid) g.id = s.id; }
    for (auto &g : guns) if (g.set() && !g.id) { for (auto &o : guns) if (&o != &g && o.id && !g.path.empty() && o.path == g.path && o.guid == g.guid) g.id = o.id;      // two guns on one board
        for (auto &s : all) if (!g.id && s.guid == g.guid && std::none_of(guns, guns + GUNS, [&](const Gun &o) { return o.id == s.id; })) g.id = s.id; }
}
void guns_poll() {
    bool any = setup >= 0; for (auto &g : guns) any |= g.set(); sticks_poll(any); find(); std::vector<unsigned> mine;
    for (auto &g : guns) { const Stick *s = stick(g.id); if (!s) { g.fresh = true; continue; } mine.push_back(g.id);
        auto at = [&](int a, float lo, float hi) { return a < (int)s->axes.size() ? std::clamp((s->axes[a] - lo) / (hi - lo), -1.f, 2.f) : .5f; }; const float x = at(g.ax, g.left, g.right), y = at(g.ay, g.top, g.bottom);
        const float k = g.fresh ? 1 : std::clamp(std::hypot(x - g.x, y - g.y) / .012f, .3f, 1.f); g.x += (x - g.x) * k; g.y += (y - g.y) * k; g.fresh = false; }      // potentiometers tremble: calm the small movements only
    pads_hide(mine);
}
GunState gun_get(int p) { const Gun &g = guns[p]; const Stick *s = g.set() ? stick(g.id) : nullptr; if (!s) return {}; auto end = [&](int a) { return a < (int)s->axes.size() && std::abs(s->axes[a]) >= 32700; };
    return { true, down(*s, g.button[0]), down(*s, g.button[1]), down(*s, g.button[2]), down(*s, g.button[3]), g.x, g.y, g.button[1] >= 0, end(g.ax) || end(g.ay) }; }
bool gun_is_set(int p) { return guns[p].set(); }
void gun_forget(int p) { guns[p] = {}; }
std::wstring gun_text(int p) { const Gun &g = guns[p]; if (!g.set()) return L"No gun"; const Stick *s = stick(g.id); return s ? s->name : L"Not connected"; }

// ---- setup ----
constexpr float EDGE = .08f;                              // the marks are this far inside the picture
static Gun fresh_gun; static std::wstring hint; static std::vector<std::pair<unsigned, std::vector<bool>>> before; static std::vector<std::vector<int>> lately; static std::vector<float> corner[3];
void gun_setup(int p) { setup = p; step = G_TRIGGER; fresh_gun = {}; hint.clear(); before.clear(); lately.clear(); }
void gun_setup_cancel() { setup = -1; }
int gun_setup_player() { return setup; }
int gun_setup_step() { return step; }
std::wstring gun_setup_hint() { return hint; }
bool gun_setup_target(float &x, float &y) { if (setup < 0 || step < G_TOP_LEFT || step > G_BOTTOM_RIGHT) return false; x = step == G_TOP_LEFT ? EDGE : 1 - EDGE; y = step == G_BOTTOM_RIGHT ? 1 - EDGE : EDGE; return true; }
static int widest(const std::vector<float> &a, const std::vector<float> &b, int not_this) { int w = -1; float most = 2500; for (int i = 0; i < (int)std::min(a.size(), b.size()); i++) if (i != not_this && std::fabs(a[i] - b[i]) > most) { most = std::fabs(a[i] - b[i]); w = i; } return w; }
static void pressed(const Stick &s, int b) {
    if (step == G_TRIGGER) { fresh_gun.id = s.id; fresh_gun.guid = s.guid; fresh_gun.path = s.path; fresh_gun.button[0] = b; step++; hint.clear(); lately.clear(); return; }
    if (s.id != fresh_gun.id) return;
    if (step <= G_BOTTOM_RIGHT) { if (b != fresh_gun.button[0] || lately.empty()) return; auto &c = corner[step - G_TOP_LEFT]; c.assign(s.axes.size(), 0); for (auto &l : lately) for (size_t i = 0; i < c.size(); i++) c[i] += (float)l[i] / lately.size(); hint.clear();
        if (step == G_TOP_RIGHT && (fresh_gun.ax = widest(corner[0], corner[1], -1)) < 0) { step = G_TOP_LEFT; hint = L"The gun hardly moved sideways. Once more, from the first corner."; return; }
        if (step == G_BOTTOM_RIGHT) { if ((fresh_gun.ay = widest(corner[1], corner[2], fresh_gun.ax)) < 0) { step = G_TOP_LEFT; hint = L"The gun hardly moved up and down. Once more, from the first corner."; return; }
            Gun &g = fresh_gun; const float l = corner[0][g.ax], r = (corner[1][g.ax] + corner[2][g.ax]) / 2, t = (corner[0][g.ay] + corner[1][g.ay]) / 2, d = corner[2][g.ay], m = EDGE / (1 - 2 * EDGE); g.left = l - (r - l) * m; g.right = r + (r - l) * m; g.top = t - (d - t) * m; g.bottom = d + (d - t) * m; }
        step++; return; }
    const int which = step - G_RELOAD + 1; hint.clear(); if (b != fresh_gun.button[0]) { for (int k = 1; k < which; k++) if (fresh_gun.button[k] == b) { hint = L"That button is in use already. Press another one, or pull the trigger to skip."; return; } fresh_gun.button[which] = b; }
    if (++step == G_STEPS) { guns[setup] = fresh_gun; setup = -1; }
}
bool gun_setup_poll() {
    if (setup < 0) return false; const int was = step; const std::wstring old = hint; const int who = setup;
    const auto all = sticks_get(); if (step > G_TRIGGER && !stick(fresh_gun.id)) { gun_setup(who); hint = L"The gun was disconnected. Start again."; return true; }
    for (auto &s : all) { auto b = std::find_if(before.begin(), before.end(), [&](auto &e) { return e.first == s.id; }); if (b == before.end()) { before.emplace_back(s.id, s.buttons); continue; }       // a button that is down already does not count
        for (int i = 0; i < (int)s.buttons.size() && setup >= 0; i++) if (s.buttons[i] && !(i < (int)b->second.size() && b->second[i])) { pressed(s, i); break; }
        b->second = s.buttons; if (step > G_TRIGGER && s.id == fresh_gun.id) { lately.push_back(s.axes); if (lately.size() > 6) lately.erase(lately.begin()); } }
    return setup < 0 || was != step || old != hint;
}
