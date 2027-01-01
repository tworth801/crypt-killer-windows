// Windows program: window, controllers, mouse, keyboard, sound and the F1 settings menu.
#include "render.h"
#include "scene.h"
#include "media.h"
#include "settings.h"
#include "sound.h"
#include "pads.h"
#include "keys.h"
#include "guns.h"
#include "outputs.h"
#include <windowsx.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
static HWND wnd; static bool quit, active = true, booting, menu, menu_dirty, full, want_restart; static std::wstring dir, data, ini;   // dir: the program and the game files; data: what the program writes
static bool launcher;                                      // started by RecompLauncher (or another launcher that reads recomplauncher.json)
static int boot_frames, note_ticks; static std::wstring note;
static int client_w, client_h; static WINDOWPLACEMENT place{ sizeof place };

// ---- program settings (cryptkiller.ini) ----
struct Opt { const wchar_t *key, *old; int value; };       // old: name used by the Dutch test versions
static struct { Opt res{ L"Resolution", L"Resolutie", 0 }, full{ L"Fullscreen", L"VolledigScherm", 0 }, smooth{ L"SmoothScaling", L"Zacht", 0 }, cross{ L"Crosshair", L"Richtkruis", 1 }, speed{ L"CrosshairSpeed", L"Snelheid", 5 }, mouse{ L"MousePlayer", L"MuisSpeler", 1 }, rumble{ L"Rumble", L"Trillen", 1 }, volume{ L"Volume", nullptr, 150 }, reverb{ L"Reverb", L"Galm", 1 }, dips{ L"DipSwitches", nullptr, 0xfd }, skip{ L"FastBoot", L"SnelStarten", 1 }, wide{ L"Widescreen", L"Breedbeeld", 0 }, enh{ L"Enhanced", L"VerbeterdBeeld", 0 }, persp{ L"SteadyTextures", L"RustigeTexturen", 1 }, sub{ L"Stable3D", L"Stabiel3D", 1 }, fog{ L"Fog", L"Mist", 2 }, sync{ L"ScreenSync", nullptr, 1 }, flash{ L"ShotFlash", nullptr, 1 }, scan{ L"Scanlines", nullptr, 0 }, recoil{ L"RecoilOutput", nullptr, 0 };
    Opt haze{ L"FigureFog", nullptr, 0 }, shadow{ L"ContactShadows", nullptr, 0 }, figures{ L"FigureFilter", nullptr, 0 }, muzzle{ L"MuzzleLight", nullptr, 0 }, glow{ L"GlowLights", nullptr, 0 }, hit{ L"HitFlash", nullptr, 0 }, bloom{ L"Bloom", nullptr, 0 }, film{ L"FilmColours", nullptr, 0 }, vign{ L"Vignette", nullptr, 0 }, shake{ L"ScreenShake", nullptr, 0 }, split{ L"ColourSplit", nullptr, 0 }; } opt;
static Opt *const all_opts[] = { &opt.res, &opt.full, &opt.smooth, &opt.cross, &opt.speed, &opt.mouse, &opt.rumble, &opt.volume, &opt.reverb, &opt.dips, &opt.skip, &opt.wide, &opt.enh, &opt.persp, &opt.sub, &opt.fog, &opt.sync, &opt.flash, &opt.scan, &opt.recoil,
    &opt.haze, &opt.shadow, &opt.figures, &opt.muzzle, &opt.glow, &opt.hit, &opt.bloom, &opt.film, &opt.vign, &opt.shake, &opt.split };
constexpr int EFFECTS = 11; static Opt *const fx[EFFECTS] = { &opt.haze, &opt.shadow, &opt.figures, &opt.muzzle, &opt.glow, &opt.hit, &opt.bloom, &opt.film, &opt.vign, &opt.shake, &opt.split };      // the visual effects, in the order of the menu
static const int PRESETS[3][EFFECTS] = { {}, { 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1 }, { 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2 } };
static int preset() { for (int k = 0; k < 3; k++) { bool same = true; for (int i = 0; i < EFFECTS; i++) same &= fx[i]->value == PRESETS[k][i]; if (same) return k; } return 3; }
static void opts_load() { for (auto *o : all_opts) { if (o->old) o->value = GetPrivateProfileIntW(L"CryptKiller", o->old, o->value, ini.c_str()); o->value = GetPrivateProfileIntW(L"CryptKiller", o->key, o->value, ini.c_str()); }
    for (auto &b : binds) { wchar_t v[512]; GetPrivateProfileStringW(L"CryptKiller", b.ini, b.def, v, 512, ini.c_str()); keys_parse(b, v); } guns_load(ini); }
static bool opts_save() { bool ok = true; for (auto *o : all_opts) { if (o->old) WritePrivateProfileStringW(L"CryptKiller", o->old, nullptr, ini.c_str()); ok &= WritePrivateProfileStringW(L"CryptKiller", o->key, std::to_wstring(o->value).c_str(), ini.c_str()) != 0; }
    for (auto &b : binds) ok &= WritePrivateProfileStringW(L"CryptKiller", b.ini, keys_text(b, L"|").c_str(), ini.c_str()) != 0; return guns_save(ini) && ok; }
static void apply_graphics() { graphics = { opt.enh.value != 0, opt.persp.value != 0, opt.sub.value != 0, opt.fog.value = std::clamp(opt.fog.value, 0, 2) };
    for (auto *o : fx) o->value = std::clamp(o->value, 0, 2); opt.scan.value = std::clamp(opt.scan.value, 0, 2); shot_flash = opt.flash.value != 0; effects = {};
    if (opt.enh.value && opt.res.value) effects = { opt.haze.value, opt.shadow.value, opt.muzzle.value, opt.glow.value, opt.hit.value, opt.figures.value, opt.bloom.value, opt.film.value, opt.vign.value, opt.shake.value, opt.split.value }; }
static const struct { int lines; const wchar_t *name; } RES[] = { { 240, L"original" }, { 480, L"" }, { 720, L"HD" }, { 1080, L"Full HD" }, { 1440, L"QHD" }, { 2160, L"4K" } };

// ---- sound: waveOut with a short queue ----
static struct { HWAVEOUT h; WAVEHDR hdr[16]; s16 buf[16][4096]; bool used[16]; } wo;
static void sound_open() { WAVEFORMATEX f{ WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0 }; if (waveOutOpen(&wo.h, WAVE_MAPPER, &f, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) wo.h = nullptr; }
static int sound_queued() { int n = 0; for (int i = 0; i < 16; i++) { if (wo.used[i] && (wo.hdr[i].dwFlags & WHDR_DONE)) { waveOutUnprepareHeader(wo.h, &wo.hdr[i], sizeof(WAVEHDR)); wo.used[i] = false; } n += wo.used[i]; } return n; }
static void sound_block(const s16 *d, int samples) {     // samples = values, both channels
    for (int i = 0; i < 16; i++) if (!wo.used[i]) { samples = std::min(samples, 4096); for (int k = 0; k < samples; k++) wo.buf[i][k] = d ? (s16)std::clamp(d[k] * opt.volume.value / 100, -32768, 32767) : 0;
        wo.hdr[i] = {}; wo.hdr[i].lpData = (LPSTR)wo.buf[i]; wo.hdr[i].dwBufferLength = samples * 2; if (waveOutPrepareHeader(wo.h, &wo.hdr[i], sizeof(WAVEHDR)) == MMSYSERR_NOERROR && waveOutWrite(wo.h, &wo.hdr[i], sizeof(WAVEHDR)) == MMSYSERR_NOERROR) wo.used[i] = true; return; } }
static int sound_frame() {                                // returns the queue length in frames
    int q = 3; if (wo.h) { q = sound_queued(); if (!q) for (int i = 0; i < 3; i++) sound_block(nullptr, 1604); if (q < 8 && !audio_out.empty()) sound_block(audio_out.data(), (int)audio_out.size()); } audio_out.clear(); return q; }

// Changes the length of the sound a little (cubic interpolation), so that it keeps up when the game follows the screen.
static void sound_stretch(double ratio) {
    static double pos = 1; static s16 h[3][2]; int n = (int)audio_out.size() / 2; if (!n) return; static std::vector<s16> in, out; in.assign(&h[0][0], &h[0][0] + 6); in.insert(in.end(), audio_out.begin(), audio_out.end()); out.clear();
    for (const double st = 1 / ratio; pos < n + 1; pos += st) { int i = (int)pos; float t = (float)(pos - i); for (int c = 0; c < 2; c++) { float a = in[(i - 1) * 2 + c], b = in[i * 2 + c], d = in[(i + 1) * 2 + c], e = in[(i + 2) * 2 + c];
        out.push_back((s16)std::clamp(std::lround(b + .5f * t * (d - a + t * (2 * a - 5 * b + 4 * d - e + t * (3 * (b - d) + e - a)))), -32768l, 32767l)); } }
    pos -= n; memcpy(h, &in[n * 2], sizeof h); audio_out.assign(out.begin(), out.end());
}

// ---- screen refresh ----
static const double GAME_HZ = 59.825; static int screen_hz, bad_hz;      // bad_hz: a rate that Windows reported but the screen did not reach
static double sync_rate(int &every) {                     // screen refreshes per game frame, and the game's speed then; 0 if they do not fit
    static int tick; if (!(tick++ & 63)) { MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; DEVMODEW dm{}; dm.dmSize = sizeof dm; screen_hz = 0; if (GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi) && EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) screen_hz = dm.dmDisplayFrequency; }
    every = (int)std::lround(screen_hz / GAME_HZ); double hz = screen_hz % 60 == 59 ? (screen_hz + 1) / 1.001 : screen_hz;     // "59" means 59.94
    if (every < 1 || every > 4 || screen_hz == bad_hz || std::fabs(hz / every / GAME_HZ - 1) > .006) return every = 0; return hz / every;
}

// ---- controllers ----
static struct Pad { bool on; int player = -1; XINPUT_GAMEPAD g, old; } pads[PADS];
static struct Aim { float x = .5f, y = .5f; bool seen; int idle; } aim[3];
static bool keys[256], hits[256];                         // keys and mouse buttons that are down, and those pressed since the last frame
static bool pressed(int a) {
    for (int k : binds[a].keys) { if (keys[k] || hits[k]) return true; if (k >= '0' && k <= '9') if (int n = VK_NUMPAD0 + k - '0'; (keys[n] || hits[n]) && !key_bound(n)) return true; } return false; }   // the numeric keypad counts as the normal digits
static void keys_clear() { memset(keys, 0, sizeof keys); memset(hits, 0, sizeof hits); }
static void pads_poll() {
    guns_poll(); static int had; int have = 0; for (int k = 0; k < 3; k++) have |= gun_get(k).on << k;
    if (have != had) { had = have; for (auto &p : pads) if (p.on && (p.player > 2 || (p.player >= 0 && have >> p.player & 1))) p.on = false, p.player = -1; }      // controllers make room for guns, and get their place back
    for (int i = 0; i < PADS; i++) { Pad &p = pads[i]; XINPUT_GAMEPAD g; bool on = pads_get(i, g); p.old = p.on ? p.g : g; p.g = g;
        if (on && !p.on) { bool used[3]; for (int k = 0; k < 3; k++) used[k] = gun_get(k).on; for (auto &o : pads) if (o.on && o.player >= 0 && o.player < 3) used[o.player] = true;
            if (p.player < 0 || p.player > 2 || used[p.player]) { p.player = 3; for (int k = 2; k >= 0; k--) if (!used[k]) p.player = k; }
            if (p.player < 3) { note = L"Controller connected: player " + std::to_wstring(p.player + 1); note_ticks = 180; } }
        if (!on && p.on) { note = L"Controller disconnected"; note_ticks = 180; }
        p.on = on; }
}
static void buzz(int player) { if (opt.rumble.value) for (int i = 0; i < PADS; i++) if (pads[i].on && pads[i].player == player) pads_rumble(i, 26000, 14000, 100); }
static void buzz_stop() { for (int i = 0; i < PADS; i++) if (pads[i].on) pads_rumble(i, 0, 0, 0); }
static float axis(SHORT v, SHORT w, float &y) { float x = v / 32767.f; y = w / 32767.f; float m = std::hypot(x, y); if (m < .16f) { x = y = 0; return 0; } float k = std::pow(std::min(1.f, (m - .16f) / .8f), 1.7f) / m; x *= k; y *= k; return x; }

static RECT game_rect() { int w = client_w, h = client_h; if (w * 3 > h * 4) w = h * 4 / 3; else h = w * 3 / 4; RECT r{ (client_w - w) / 2, (client_h - h) / 2, 0, 0 }; r.right = r.left + w; r.bottom = r.top + h; return r; }
// Widescreen: how much is visible beside the original picture on each side, in game pixels (16:9 needs 53, at most WIDE_M).
static float side_px() { RECT r = game_rect(); int h = r.bottom - r.top; return opt.wide.value && h > 0 ? std::clamp(r.left * 240.f / h, 0.f, (float)WIDE_M) : 0; }
static float side_aim() { return gpu_side_on() ? side_px() / 320 : 0; }
static void read_inputs() {
    Inputs n{}; static bool was[3]; const float sd = side_aim(), lo = -sd, hi = 1 + sd; for (auto &a : aim) a.x = std::clamp(a.x, lo, hi);
    for (auto &p : pads) if (p.on && p.player >= 0 && p.player < 3) { int k = p.player; Aim &a = aim[k]; float y1, y2, x = axis(p.g.sThumbLX, p.g.sThumbLY, y1), x2 = axis(p.g.sThumbRX, p.g.sThumbRY, y2); x += x2; float y = y1 + y2;
        if (p.g.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) x = -.35f; if (p.g.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) x = .35f; if (p.g.wButtons & XINPUT_GAMEPAD_DPAD_UP) y = .35f; if (p.g.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) y = -.35f;
        float v = .006f + .004f * opt.speed.value; a.x = std::clamp(a.x + x * v, lo, hi); a.y = std::clamp(a.y - y * v * 4 / 3, 0.f, 1.f); a.seen = true;
        n.trigger[k] |= p.g.bRightTrigger > 60 || (p.g.wButtons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_RIGHT_SHOULDER)); n.reload[k] |= p.g.bLeftTrigger > 60 || (p.g.wButtons & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_LEFT_SHOULDER));
        n.start[k] |= (p.g.wButtons & XINPUT_GAMEPAD_START) != 0; n.coin[k] |= (p.g.wButtons & XINPUT_GAMEPAD_BACK) != 0; }
    for (int k = 0; k < 3; k++) if (GunState g = gun_get(k); g.on) { Aim &a = aim[k]; a.x = std::clamp(g.x, lo, hi); a.y = std::clamp(g.y, 0.f, 1.f); a.seen = true; static bool out[3], held[3];
        if (g.shoot && !held[k]) out[k] = !g.has_reload && (g.at_end || g.x < lo - .03f || g.x > hi + .03f || g.y < -.03f || g.y > 1.03f); held[k] = g.shoot;      // no reload button: shooting beside the picture reloads
        n.trigger[k] |= g.shoot && !out[k]; n.reload[k] |= g.reload || (g.shoot && out[k]); n.start[k] |= g.start; n.coin[k] |= g.coin; }
    if (int m = opt.mouse.value; m >= 1 && m <= 3) { n.trigger[m - 1] |= pressed(A_SHOOT); n.reload[m - 1] |= pressed(A_RELOAD); }
    for (int i = 0; i < 3; i++) { n.start[i] |= pressed(A_START + i); n.coin[i] |= pressed(A_COIN + i); } n.test = keys[VK_F2]; n.service[0] = keys[VK_F3]; memset(hits, 0, sizeof hits);
    for (int i = 0; i < 3; i++) { int gx = (int)std::floor(aim[i].x * 319.99f); if (gx == -1) gx = -2; n.gun_x[i] = GUN_X0 + std::clamp(gx, -WIDE_M, 319 + WIDE_M);   // -1 means "no aim" to the game
         n.gun_y[i] = GUN_Y0 + (int)(aim[i].y * 239.99f); if (n.trigger[i] && !was[i]) buzz(i); was[i] = n.trigger[i]; }
    inputs = n;
}

// ---- F1 menu ----
enum Item { FREEPLAY, DIFF, LIVES, BLOOD, DEMO, STAGES, PLAYERS, TO_PICTURE, CROSS, MOUSE, BINDS, TO_GUNS, SPEED, RUMBLE, VOLUME, REVERB, FASTBOOT, FACTORY, RESTART, RESUME, QUIT,
    WIDE, RESOL, FULLSC, SYNC, FILTER, SCANLINES, FLASH, ENHANCED, PERSP, SUBPIX, FOG, TO_EFFECTS, BACK, PRESET, FX0, ITEMS = FX0 + EFFECTS };
enum Page { P_MAIN, P_PICTURE, P_EFFECTS, P_KEYS, P_GUNS }; static const struct { const wchar_t *title; int first, count; } PAGES[] = { { L"Settings", FREEPLAY, WIDE }, { L"Graphical settings", WIDE, BACK + 1 - WIDE }, { L"Graphical settings  ›  Visual effects", PRESET, EFFECTS + 2 } };
static int sel, page; static int catching = -1, catch_add; static DWORD catch_time; static std::wstring key_hint;    // sel: line on this page; catching = the action that waits for a key
enum { K_DEFAULTS = ACTIONS, K_BACK, K_ROWS }; enum { G_RECOIL = GUNS, G_BACK, G_ROWS }; static int rows() { return page == P_KEYS ? K_ROWS : page == P_GUNS ? G_ROWS : PAGES[page].count; }
static bool own_page() { return page == P_KEYS || page == P_GUNS; }      // pages whose lines are not items
static int item(int row) { return page == P_EFFECTS && row == EFFECTS + 1 ? BACK : PAGES[page].first + row; }
static RECT panel; static int row_h, row_top; static bool factory_sure; static std::vector<u32> panel_px;
static const wchar_t *const NAMES[ITEMS] = { L"Free Play (no credits needed)", L"Difficulty", L"Lives", L"Blood", L"Demo sound", L"Stages", L"Number of players", L"Graphical settings", L"Show crosshair", L"Mouse controls", L"Keys and mouse buttons", L"Arcade guns (joystick)", L"Crosshair speed (controller)", L"Controller rumble when shooting", L"Volume", L"Reverb (echo)", L"Fast start-up test", L"Cabinet factory settings", L"Restart game", L"Resume", L"Quit",
    L"Widescreen (see more to the sides)", L"Resolution", L"Full screen", L"Match screen refresh (smoother)", L"Picture at original resolution", L"Scanlines (old screen)", L"White screen flash when shooting", L"Enhanced picture", L"    • Steady textures (no warping)", L"    • Stable 3D (no jitter)", L"    • Fog", L"    • Visual effects", L"Back",
    L"All effects", L"    • Fog on enemies", L"    • Shadows under enemies", L"    • Enemy pictures", L"    • Light from your shots", L"    • Light from fire and explosions", L"    • Enemies light up when hit", L"    • Glow (bloom)", L"    • Film colours", L"    • Dark corners (vignette)", L"    • Screen shake", L"    • Colour split at the edges" };
static const wchar_t *const HELP[ITEMS - WIDE] = { L"Shows more of the world left and right, without stretching.", L"How sharp the 3D scenery is drawn.", L"F11 does the same.", L"Steadier motion on 60, 120 and 240 Hz screens.", L"Only matters when Resolution is set to original.", L"Fine dark lines, like the screen of an arcade cabinet.", L"The arcade game flashes the whole screen with every shot. Off: no flash.", L"Master switch for everything below. Off is the picture of the arcade cabinet.", L"Walls and floors no longer warp when the camera moves.", L"Edges of walls and trees no longer jitter.", L"Smooth has no hard steps. Atmospheric adds drifting haze.", L"Light, shadows, glow and more, each with its own switch.", L"",
    L"Sets all effects below at once. Off is the picture without effects.", L"The fog and haze also cover enemies and objects in the distance.", L"A soft dark spot on the ground where they stand.", L"Original pixels, Smooth, or Sharp (rounded edges, xBR).", L"Every shot lights up the walls and the floor for a moment.", L"Explosions, sparks and fire throw coloured light on what is near.", L"The enemy that you hit lights up for a moment.", L"Bright fire, sparks and explosions get a soft glow.", L"Softer highlights and deeper colours (ACES).", L"The corners of the picture are a little darker.", L"A short shake when a player is hit or something big explodes. Aiming stays the same.", L"Red and blue shift apart for a moment, together with the shake." };
static bool needs_enhanced(int i) { return (i >= PERSP && i <= TO_EFFECTS) || i >= PRESET; }
static bool cycles(int i) { return i != TO_PICTURE && i != BINDS && i != TO_GUNS && i != TO_EFFECTS && i != BACK && !(i >= FACTORY && i <= QUIT); }
static std::wstring value(int i) {
    static const wchar_t *const D[8] = { L"easiest", L"very easy", L"easy", L"medium", L"medium hard", L"hard", L"very hard", L"hardest" }; auto yn = [](bool b) { return std::wstring(b ? L"On" : L"Off"); };
    switch (i) { case FREEPLAY: return yn(setting_get(EE_FREE_PLAY)); case DIFF: { int d = setting_get(EE_DIFFICULTY) & 7; return std::to_wstring(d + 1) + L" – " + D[d]; } case LIVES: return std::to_wstring(setting_get(EE_LIVES)); case BLOOD: return yn(setting_get(EE_VIOLENT));
        case DEMO: { int v = setting_get(EE_DEMO_SOUND); return v == 0 ? L"Always" : v == 1 ? L"Once every 4 times" : L"Off"; } case STAGES: return dip_switches & 2 ? L"Endless" : L"End after 6 stages"; case PLAYERS: return dip_switches & 16 ? L"3" : L"2";
        case SYNC: { int e; double hz = sync_rate(e); return !opt.sync.value ? L"Off" : hz || !screen_hz ? L"On" : L"On, but does not fit " + std::to_wstring(screen_hz) + L" Hz"; }
        case WIDE: return yn(opt.wide.value); case ENHANCED: return !opt.enh.value ? L"Off (arcade)" : opt.res.value ? L"On" : L"On, but needs a higher resolution"; case PERSP: return yn(opt.persp.value); case SUBPIX: return yn(opt.sub.value);
        case FOG: return opt.fog.value == 0 ? L"Original" : opt.fog.value == 1 ? L"Smooth" : L"Atmospheric";
        case RESOL: { auto &q = RES[opt.res.value]; int w = (int)std::lround(q.lines * (4 / 3.f + 2 * side_px() / 240)); return std::to_wstring(w) + L" × " + std::to_wstring(q.lines) + (*q.name ? std::wstring(L" (") + q.name + L")" : L""); } case FULLSC: return yn(full); case FILTER: return opt.smooth.value ? L"Smooth" : L"Sharp"; case CROSS: return yn(opt.cross.value); case BINDS: case TO_GUNS: case TO_PICTURE: return L"Change…"; case TO_EFFECTS: case PRESET: { static const wchar_t *const P[] = { L"Off", L"Subtle", L"Full", L"Own choice" }; return P[preset()] + std::wstring(i == TO_EFFECTS ? L"   Change…" : L""); } case SCANLINES: return opt.scan.value == 0 ? L"Off" : opt.scan.value == 1 ? L"Light" : L"Strong"; case FLASH: return yn(opt.flash.value);
        default: if (i >= FX0) { int v = fx[i - FX0]->value; return fx[i - FX0] == &opt.figures ? (v == 0 ? L"Original" : v == 1 ? L"Smooth" : L"Sharp") : v == 0 ? L"Off" : v == 1 ? L"Low" : L"High"; } break; case MOUSE: return opt.mouse.value ? L"Player " + std::to_wstring(opt.mouse.value) : L"Nobody (off)"; case SPEED: return std::to_wstring(opt.speed.value);
        case RUMBLE: return yn(opt.rumble.value); case VOLUME: return std::to_wstring(opt.volume.value) + L"%"; case REVERB: { static const wchar_t *const G[] = { L"Off", L"Normal (like the cabinet)", L"Strong", L"Extra strong" }; return G[opt.reverb.value]; } case FASTBOOT: return yn(opt.skip.value); case FACTORY: return factory_sure ? L"Are you sure? Select again" : L""; } return L"";
}
static void set_full(bool on) {
    if (on == full) return; full = on; opt.full.value = on;
    if (on) { GetWindowPlacement(wnd, &place); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi); SetWindowLongW(wnd, GWL_STYLE, WS_POPUP | WS_VISIBLE); auto &r = mi.rcMonitor; SetWindowPos(wnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED); }
    else { SetWindowLongW(wnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE); SetWindowPlacement(wnd, &place); SetWindowPos(wnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); }
    menu_dirty = true;
}
static void set_res(int i) { int old = opt.res.value; opt.res.value = i; if (!render_set_height(RES[i].lines, opt.wide.value)) { opt.res.value = old; if (!render_set_height(RES[old].lines, opt.wide.value)) { opt.res.value = 0; render_set_height(240, opt.wide.value); } note = L"This graphics card cannot do that resolution"; note_ticks = 240; } apply_graphics(); }
static void fit_window() {                                // give a normal window the shape of the picture
    WINDOWPLACEMENT wp{ sizeof wp }; if (full || !GetWindowPlacement(wnd, &wp) || wp.showCmd != SW_SHOWNORMAL) return; MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi); RECT &wa = mi.rcWork, o; GetWindowRect(wnd, &o);
    int bw = o.right - o.left - client_w, bh = o.bottom - o.top - client_h, h = client_h, w = opt.wide.value ? h * 16 / 9 : h * 4 / 3; int room = wa.right - wa.left - bw; if (w > room) { h = h * room / w; w = room; }
    int x = std::clamp<int>((o.left + o.right - w - bw) / 2, wa.left, std::max<int>(wa.left, wa.right - w - bw)); SetWindowPos(wnd, nullptr, x, o.top, w + bw, h + bh, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void set_wide(bool on) { opt.wide.value = on; set_res(opt.res.value); gpu_set_wide(on); fit_window(); menu_dirty = true; }
static void close_menu() { menu = factory_sure = false; bad_hz = 0; page = P_MAIN; catching = -1; gun_setup_cancel(); if (!opts_save() || (eeprom_dirty && !eeprom_save((data + L"cryptkiller.eep").c_str()))) { note = L"Could not save the settings"; note_ticks = 300; } else eeprom_dirty = false; keys_clear(); }
static void show_page(int p) { catching = -1; factory_sure = false; key_hint.clear(); page = p; sel = 0; menu_dirty = true; }
static void go_back() { int from = page; show_page(from == P_EFFECTS ? P_PICTURE : P_MAIN); sel = from == P_EFFECTS ? TO_EFFECTS - WIDE : from == P_KEYS ? BINDS : from == P_GUNS ? TO_GUNS : TO_PICTURE; }
static void catch_key(int a, bool add) { catching = a; catch_add = add; catch_time = GetTickCount(); key_hint.clear(); menu_dirty = true; }
static void caught(int k) {                               // the key, mouse button or wheel that was pressed while the menu waited for one
    if (GetTickCount() - catch_time < 250) return; menu_dirty = true; if (k == VK_ESCAPE) { catching = -1; return; }
    if (!key_allowed(k)) { key_hint = key_name(k) + L" cannot be used here. Press another one, or Esc to cancel."; return; }
    auto &v = binds[catching].keys; if (!catch_add) v.clear(); v.erase(std::remove(v.begin(), v.end(), k), v.end()); if (v.size() >= MAX_KEYS) v.resize(MAX_KEYS - 1); v.push_back(k); catching = -1;
}
static void change_key(int i, int d, bool pressed) {      // the page with the keys
    if (i < ACTIONS) { if (pressed) catch_key(i, false); else if (d > 0) catch_key(i, !binds[i].keys.empty()); else if (!binds[i].keys.empty()) { binds[i].keys.pop_back(); menu_dirty = true; } }
    else if (pressed && i == K_DEFAULTS) { for (auto &b : binds) keys_parse(b, b.def); menu_dirty = true; } else if (pressed && i == K_BACK) go_back();
}
static void change_gun(int i, int d, bool pressed) {      // the page with the guns
    menu_dirty = true; if (i < GUNS) { if (pressed || d > 0) gun_setup(i); else gun_forget(i); } else if (i == G_RECOIL) { opt.recoil.value ^= 1; outputs_set(opt.recoil.value); } else if (pressed) go_back(); }
static std::wstring gun_help() {
    if (sel < GUNS) return gun_is_set(sel) ? L"Enter or click: set up again.  Left, Delete or right-click: remove this gun." : L"For guns that Windows sees as a joystick. Enter or click: set up.";
    if (sel == G_RECOIL) return !opt.recoil.value ? std::wstring(L"Tells MAMEHooker, Hook of the Reaper and the like when a gun fires (TCP port 8000).") : outputs_blocked() ? std::wstring(L"Another program is using port 8000. Close it, for example MAME.") : L"Port 8000, P1_CtmRecoil to P3_CtmRecoil.  Programs connected: " + std::to_wstring(outputs_clients()) + L"."; return L"Controller: left/right changes, A selects, B goes back."; }
static std::wstring setup_text() {
    static const wchar_t *const T[G_STEPS] = { L"Pull the trigger of the gun.", L"Shoot at the mark in the top left corner.", L"Shoot at the mark in the top right corner.", L"Shoot at the mark in the bottom right corner.", L"Press the reload button. No such button? Pull the trigger.", L"Press the start button. No such button? Pull the trigger.", L"Press the coin button. No such button? Pull the trigger." }; return T[gun_setup_step()]; }
static std::wstring key_help() {                          // the line under the keys
    if (catching >= 0) return key_hint.empty() ? L"Press a key, a mouse button or turn the wheel. Esc cancels (controller: B)." : key_hint;
    if (sel < ACTIONS) for (int a = 0; a < ACTIONS; a++) if (a != sel) for (int k : binds[sel].keys) if (std::find(binds[a].keys.begin(), binds[a].keys.end(), k) != binds[a].keys.end()) return L"Note: " + key_name(k) + L" is also used for \"" + binds[a].label + L"\".";
    return L"Enter or click: choose a key.  Right: add a second one.  Left or right-click: remove."; }
static struct Times { float v[256]; int n; void add(float ms) { v[n++ & 255] = ms; } float usual() const { int c = std::min(n, 256); if (!c) return 0; float s[256]; std::copy(v, v + c, s); std::nth_element(s, s + c * 19 / 20, s + c); return s[c * 19 / 20]; } } t_game, t_card;     // usual(): 95% of the frames are faster
static std::wstring speed_help() {                        // which graphics card draws, and how busy it was while playing
    if (!t_game.n) return render_card; wchar_t b[96]; swprintf(b, 96, L":  picture %.1f ms + game %.1f ms.  Each must stay below 16.", t_card.usual(), t_game.usual()); return render_card.substr(0, 48) + b; }
static std::wstring game_help() { auto one = [](int a) { return binds[a].keys.empty() ? std::wstring(L"none") : key_name(binds[a].keys[0]); }; auto three = [&](int a) { return one(a) + L" / " + one(a + 1) + L" / " + one(a + 2); };
    std::wstring s = L"In game: " + three(A_START) + L" = start, " + three(A_COIN) + L" = coin, " + one(A_SHOOT) + L" = shoot, " + one(A_RELOAD) + L" = reload"; return s + (s.size() < 88 ? L", F11 = full screen." : L"."); }
static void change(int i, int d, bool pressed) {          // d = -1 / +1; pressed = chosen with Enter, A or a click
    auto cyc = [&](int v, int lo, int hi) { v += d; return v > hi ? (pressed ? lo : hi) : v < lo ? (pressed ? hi : lo) : v; }; auto ee = [&](int b, int lo, int hi) { int v = cyc(std::clamp(setting_get(b), lo, hi), lo, hi); if (lo == 0 && hi == 1) v = !setting_get(b); setting_apply_live(b, v); };
    if (page == P_KEYS) return change_key(i, d, pressed); if (page == P_GUNS) return change_gun(i, d, pressed); i = item(i); if (i != FACTORY) factory_sure = false;
    switch (i) { case FREEPLAY: ee(EE_FREE_PLAY, 0, 1); break; case DIFF: ee(EE_DIFFICULTY, 0, 7); break; case LIVES: ee(EE_LIVES, 1, 5); break; case BLOOD: ee(EE_VIOLENT, 0, 1); break; case DEMO: ee(EE_DEMO_SOUND, 0, 2); break;
        case STAGES: dip_switches ^= 2; opt.dips.value = dip_switches; break; case PLAYERS: dip_switches ^= 16; opt.dips.value = dip_switches; break;
        case ENHANCED: opt.enh.value ^= 1; apply_graphics(); break; case PERSP: opt.persp.value ^= 1; apply_graphics(); break; case SUBPIX: opt.sub.value ^= 1; apply_graphics(); break; case FOG: opt.fog.value = cyc(opt.fog.value, 0, 2); apply_graphics(); break;
        case WIDE: set_wide(!opt.wide.value); break; case RESOL: set_res(cyc(opt.res.value, 0, (int)std::size(RES) - 1)); break; case FULLSC: set_full(!full); break; case SYNC: opt.sync.value ^= 1; bad_hz = 0; break; case FILTER: opt.smooth.value ^= 1; break; case CROSS: opt.cross.value ^= 1; break; case MOUSE: opt.mouse.value = cyc(opt.mouse.value, 0, 3); break; case BINDS: if (pressed) show_page(P_KEYS); return; case TO_GUNS: if (pressed) show_page(P_GUNS); return; case TO_PICTURE: if (pressed) show_page(P_PICTURE); return; case TO_EFFECTS: if (pressed) show_page(P_EFFECTS); return; case BACK: if (pressed) go_back(); return;
        case SCANLINES: opt.scan.value = cyc(opt.scan.value, 0, 2); break; case FLASH: opt.flash.value ^= 1; apply_graphics(); break; case PRESET: { int v = preset(), k = cyc(v == 3 ? (d > 0 ? -1 : 3) : v, 0, 2); for (int n = 0; n < EFFECTS; n++) fx[n]->value = PRESETS[k][n]; if (k) opt.enh.value = 1; apply_graphics(); break; }
        default: if (i >= FX0 && i < ITEMS) { int &v = fx[i - FX0]->value; v = cyc(v, 0, 2); apply_graphics(); } break; case SPEED: opt.speed.value = cyc(opt.speed.value, 1, 10); break;
        case RUMBLE: opt.rumble.value ^= 1; break; case VOLUME: opt.volume.value = cyc(opt.volume.value / 25, 0, 12) * 25; break; case REVERB: opt.reverb.value = cyc(opt.reverb.value, 0, 3); snd_reverb = opt.reverb.value; break; case FASTBOOT: opt.skip.value ^= 1; break;
        case FACTORY: if (!pressed) break; if (!factory_sure) factory_sure = true; else { eeprom_defaults(); dip_switches = 0xfd; opt.dips.value = 0xfd; factory_sure = false; want_restart = true; close_menu(); } break;
        case RESTART: if (pressed) { want_restart = true; close_menu(); } break; case RESUME: if (pressed) close_menu(); break; case QUIT: if (pressed) { close_menu(); quit = true; } break; }
    menu_dirty = true;
}
static void draw_panel(bool is_menu, const std::wstring &text) {
    float k = std::max(.6f, std::min(client_w / 960.f, client_h / 720.f)); int W = (int)((is_menu ? 760 : 520) * k), H; row_h = (int)(25 * k); row_top = (int)(62 * k); const bool aiming = is_menu && gun_setup_player() >= 0; H = aiming ? row_top + (int)(92 * k) : is_menu ? row_top + row_h * rows() + (int)((page == P_PICTURE || page == P_EFFECTS ? 80 : 58) * k) : (int)(44 * k);
    panel = { (client_w - W) / 2, is_menu ? std::max(0, (client_h - H) / 2) : client_h - H - (int)(40 * k), 0, 0 }; panel.right = panel.left + W; panel.bottom = panel.top + H;
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB }; void *bits; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0); if (!bm) { DeleteDC(dc); return; } HGDIOBJ ob = SelectObject(dc, bm);
    auto box = [&](RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }; auto font = [&](float px, int w) { return CreateFontW(-(int)(px * k), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); };
    HFONT big = font(26, 700), mid = font(16, 400), bold = font(16, 700), small_ = font(14, 400); HGDIOBJ of = SelectObject(dc, mid); SetBkMode(dc, TRANSPARENT); box({ 0, 0, W, H }, RGB(18, 20, 28)); int m = (int)(26 * k);
    auto put = [&](RECT r, const std::wstring &s, HFONT f, COLORREF c, UINT a) { SelectObject(dc, f); SetTextColor(dc, c); DrawTextW(dc, s.c_str(), -1, &r, a | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX); };
    if (!is_menu) put({ m, 0, W - m, H }, text, mid, RGB(240, 240, 240), DT_CENTER);
    else if (aiming) { box({ 0, 0, W, (int)(4 * k) }, RGB(200, 40, 32)); const int l = (int)(28 * k); put({ m, (int)(8 * k), W - m, row_top }, L"Gun of player " + std::to_wstring(gun_setup_player() + 1) + L"  ›  step " + std::to_wstring(gun_setup_step() + 1) + L" of " + std::to_wstring((int)G_STEPS), big, RGB(255, 255, 255), DT_LEFT);
        put({ m, row_top, W - m, row_top + l }, setup_text(), bold, RGB(255, 200, 90), DT_LEFT); const std::wstring h = gun_setup_hint(); put({ m, row_top + l, W - m, row_top + 2 * l }, h.empty() ? std::wstring(L"Esc cancels (controller: B).") : h + L"  Esc cancels.", small_, h.empty() ? RGB(150, 155, 168) : RGB(255, 200, 90), DT_LEFT); }
    else { box({ 0, 0, W, (int)(4 * k) }, RGB(200, 40, 32)); put({ m, (int)(8 * k), W - m, row_top }, page == P_KEYS ? L"Keys and mouse buttons" : page == P_GUNS ? L"Arcade guns (joystick)" : PAGES[page].title, big, RGB(255, 255, 255), DT_LEFT);
        const bool gun_page = page == P_GUNS, key_page = own_page(); const int now_ = key_page ? 0 : item(sel);
        for (int i = 0; i < rows(); i++) { const int it = key_page ? 0 : item(i); RECT r{ m / 2, row_top + i * row_h, W - m / 2, row_top + (i + 1) * row_h }; const bool on = i == sel, grey = !key_page && needs_enhanced(it) && (!opt.enh.value || !opt.res.value), key = page == P_KEYS && i < ACTIONS; if (on) box(r, RGB(150, 32, 28)); r.left = m; r.right = W - m;
            std::wstring v = gun_page ? (i < GUNS ? gun_text(i) : i == G_RECOIL ? std::wstring(opt.recoil.value ? L"On" : L"Off") : L"") : !key_page ? value(it) : !key ? L"" : i == catching ? L"Press a key or button…" : binds[i].keys.empty() ? L"None" : keys_text(binds[i], L"  or  "), name = gun_page ? (i < GUNS ? L"Gun of player " + std::to_wstring(i + 1) : i == G_RECOIL ? std::wstring(L"Recoil signal for other programs") : L"Back") : !key_page ? NAMES[it] : key ? binds[i].label : i == K_DEFAULTS ? L"Restore the default keys" : L"Back";
            put(r, name, on ? bold : mid, on ? RGB(255, 255, 255) : grey ? RGB(110, 114, 126) : RGB(205, 208, 216), DT_LEFT); if (!v.empty()) put(r, on && !key_page && cycles(it) ? L"‹  " + v + L"  ›" : v, on ? bold : mid, on ? RGB(255, 255, 255) : grey ? RGB(130, 112, 70) : RGB(255, 200, 90), DT_RIGHT); }
        int y = row_top + rows() * row_h + (int)(4 * k), l = (int)(22 * k); put({ m, y, W - m, y + l }, gun_page ? gun_help() : key_page ? key_help() : now_ == STAGES || now_ == PLAYERS ? L"This change takes effect after \"Restart game\"." : needs_enhanced(now_) && !opt.enh.value && now_ != PRESET ? std::wstring(L"Needs \"Enhanced picture\" on.") : needs_enhanced(now_) && !opt.res.value ? std::wstring(L"Needs a resolution higher than the original.") : now_ >= WIDE && now_ != BACK ? std::wstring(HELP[now_ - WIDE]) : std::wstring(L"Controller: left/right changes, A selects, Y opens and closes.  Mouse: click to change.  Keyboard: arrows, Enter."), small_, catching >= 0 || (!key_page && (now_ == STAGES || now_ == PLAYERS || (needs_enhanced(now_) && (!opt.res.value || (!opt.enh.value && now_ != PRESET))))) ? RGB(255, 200, 90) : RGB(150, 155, 168), DT_LEFT);
        put({ m, y + l, W - m, y + 2 * l }, gun_page ? std::wstring(L"A gun without a reload button reloads when you shoot beside the picture.") : key_page ? std::wstring(L"Shoot and Reload are for the player with the mouse. Controllers keep their own buttons.") : page != P_MAIN ? std::wstring(L"Left/right or Enter changes.  Esc or B goes back.") : game_help(), small_, RGB(150, 155, 168), DT_LEFT);
        if (page == P_PICTURE || page == P_EFFECTS) put({ m, y + 2 * l, W - m, y + 3 * l }, speed_help(), small_, RGB(150, 155, 168), DT_LEFT); }
    GdiFlush(); panel_px.assign((u32 *)bits, (u32 *)bits + W * H);
    for (auto &p : panel_px) { u32 a = (p & 0xffffff) == 0x12141c ? 232 : 255; p = (((p & 0xff00ff) * a >> 8) & 0xff00ff) | (((p & 0xff00) * a >> 8) & 0xff00) | a << 24; }
    SelectObject(dc, of); for (HFONT f : { big, mid, bold, small_ }) DeleteObject(f); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
}
static int row_at(int x, int y) { if (gun_setup_player() >= 0 || x < panel.left || x >= panel.right || y < panel.top + row_top) return -1; int r = (y - panel.top - row_top) / std::max(1, row_h); return r < rows() ? r : -1; }
static void menu_open() { menu = menu_dirty = true; sel = 0; page = P_MAIN; factory_sure = false; keys_clear(); buzz_stop(); }
static void menu_pads() {
    static int hold; int b = 0, nb = 0; for (auto &p : pads) if (p.on) { auto bits = [](const XINPUT_GAMEPAD &g) { int w = g.wButtons; if (g.sThumbLY > 18000) w |= XINPUT_GAMEPAD_DPAD_UP; if (g.sThumbLY < -18000) w |= XINPUT_GAMEPAD_DPAD_DOWN; if (g.sThumbLX < -18000) w |= XINPUT_GAMEPAD_DPAD_LEFT; if (g.sThumbLX > 18000) w |= XINPUT_GAMEPAD_DPAD_RIGHT; return w; }; int c = bits(p.g); b |= c; nb |= c & ~bits(p.old); }
    if (gun_setup_player() >= 0) { for (int i = 0; i < PADS; i++) if (pads[i].on && pads_known(i) && pads[i].g.wButtons & ~pads[i].old.wButtons & XINPUT_GAMEPAD_B) { gun_setup_cancel(); menu_dirty = true; } return; }
    if (catching >= 0) { if (nb & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START)) { catching = -1; menu_dirty = true; } return; }
    int dirs = b & 15; hold = dirs ? hold + 1 : 0; if (hold > 24 && hold % 6 == 0) nb |= dirs;
    if (nb & XINPUT_GAMEPAD_DPAD_UP) sel = (sel + rows() - 1) % rows(), menu_dirty = true; if (nb & XINPUT_GAMEPAD_DPAD_DOWN) sel = (sel + 1) % rows(), menu_dirty = true;
    if (nb & XINPUT_GAMEPAD_DPAD_LEFT) change(sel, -1, false); else if (nb & XINPUT_GAMEPAD_DPAD_RIGHT) change(sel, 1, false); else if (nb & XINPUT_GAMEPAD_A) change(sel, 1, true); else if (page != P_MAIN && nb & XINPUT_GAMEPAD_B) go_back(); else if (nb & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START)) close_menu();
}
static int mouse_key(UINT m, WPARAM w) {
    switch (m) { case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_LBUTTONDBLCLK: return VK_LBUTTON; case WM_RBUTTONDOWN: case WM_RBUTTONUP: case WM_RBUTTONDBLCLK: return VK_RBUTTON; case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_MBUTTONDBLCLK: return VK_MBUTTON; }
    return GET_XBUTTON_WPARAM(w) == XBUTTON2 ? VK_XBUTTON2 : VK_XBUTTON1; }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    switch (m) {
    case WM_CLOSE: quit = true; return 0; case WM_ERASEBKGND: return 1; case WM_PAINT: ValidateRect(h, nullptr); return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED) { client_w = LOWORD(l); client_h = HIWORD(l); render_resize(client_w, client_h); menu_dirty = true; } return 0;
    case WM_ACTIVATE: active = LOWORD(w) != WA_INACTIVE; if (!active) { keys_clear(); buzz_stop(); if (catching >= 0) { catching = -1; menu_dirty = true; } } return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = { 480, 400 }; return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(menu || !opt.mouse.value ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr); return TRUE; } break;
    case WM_SYSCOMMAND: if ((w & 0xfff0) == SC_KEYMENU && (!l || catching >= 0 || key_bound(VK_MENU))) return 0; break;     // Alt alone would open the window's menu and stop the game
    case WM_SYSKEYDOWN: case WM_KEYDOWN: { const bool rep = l & (1 << 30), alt = m == WM_SYSKEYDOWN && w != VK_F10 && w != VK_MENU; if (alt && w == VK_F4) break;      // Alt+F4
        if (menu && catching >= 0) { if (!rep) caught((int)w); return 0; }
        if (menu && gun_setup_player() >= 0 && w != VK_F11) { if (!rep && w == VK_ESCAPE) { gun_setup_cancel(); menu_dirty = true; } return 0; }
        if (alt && !key_bound(VK_MENU)) { if (w == VK_RETURN) { if (!rep) set_full(!full); return 0; } break; }
        if (w == VK_F1 || w == VK_ESCAPE) { if (!rep) { if (!menu) menu_open(); else if (page != P_MAIN && w == VK_ESCAPE) go_back(); else close_menu(); } return 0; } if (w == VK_F11) { if (!rep) set_full(!full); return 0; }
        if (menu) { switch (w) { case VK_UP: sel = (sel + rows() - 1) % rows(); break; case VK_DOWN: sel = (sel + 1) % rows(); break; case VK_LEFT: change(sel, -1, false); break; case VK_RIGHT: change(sel, 1, false); break; case VK_RETURN: case VK_SPACE: if (!rep) change(sel, 1, true); break; case VK_DELETE: case VK_BACK: if (page == P_KEYS || (page == P_GUNS && sel < GUNS)) change(sel, -1, false); break; } menu_dirty = true; }
        else if (w < 256 && !rep) keys[w] = hits[w] = true; return 0; }
    case WM_KEYUP: case WM_SYSKEYUP: if (w < 256) keys[w] = false; if (m == WM_SYSKEYUP) break; return 0;
    case WM_MOUSEMOVE: if (menu) { static int ox, oy; int r = row_at(x, y); if ((x != ox || y != oy) && r >= 0 && r != sel && catching < 0) { sel = r; menu_dirty = true; } ox = x; oy = y; }
        else if (int p = opt.mouse.value; p >= 1 && p <= 3) { RECT r = game_rect(); if (r.right > r.left && r.bottom > r.top) { static LPARAM last = -1; if (l != last) { last = l; aim[p - 1].x = std::clamp((x - r.left + .5f) / (r.right - r.left), -side_aim(), 1 + side_aim()); aim[p - 1].y = std::clamp((y - r.top + .5f) / (r.bottom - r.top), 0.f, 1.f); aim[p - 1].seen = true; } } } return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: case WM_MBUTTONDBLCLK: case WM_XBUTTONDBLCLK: { const int k = mouse_key(m, w);
        if (menu && catching >= 0) caught(k); else if (menu) { int r = row_at(x, y); if (r >= 0 && (k == VK_LBUTTON || k == VK_RBUTTON)) { sel = r; change(r, k == VK_LBUTTON ? 1 : -1, k == VK_LBUTTON); } } else { keys[k] = hits[k] = true; SetCapture(h); } return k > VK_MBUTTON; }
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: { const int k = mouse_key(m, w); keys[k] = false; if (!keys[VK_LBUTTON] && !keys[VK_RBUTTON] && !keys[VK_MBUTTON] && !keys[VK_XBUTTON1] && !keys[VK_XBUTTON2]) ReleaseCapture(); return k > VK_MBUTTON; }
    case WM_MOUSEWHEEL: { const int k = GET_WHEEL_DELTA_WPARAM(w) > 0 ? WHEEL_UP : WHEEL_DOWN; if (menu && catching >= 0) caught(k); else if (!menu) hits[k] = true; return 0; } }
    return DefWindowProcW(h, m, w, l);
}
static int fail(const std::wstring &m, int code = 1) { if (launcher) return code; MessageBoxW(wnd, m.c_str(), L"Crypt Killer", MB_ICONERROR); return 1; }
static double now() { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / f.QuadPart; }
static void restart() { board_reset(); booting = true; boot_frames = 0; audio_out.clear(); }
static unsigned fired;                                     // bit 0 to 2: this player fired since the last picture
static void frame() {                                     // one emulated frame; watches for the end of the self test
    static int run; read_inputs(); board_frame();
    static int held[3]; static u8 rounds[3]; for (int p = 0; p < 3; p++) { const u8 r = ram[0x2377d3 + p * 0x58]; held[p] = inputs.trigger[p] ? 12 : std::max(0, held[p] - 1); if (r < rounds[p] && rounds[p] - r <= 2 && held[p] && !booting) fired |= 1u << p; rounds[p] = r; }      // the game's own count of rounds: no kick when the gun is empty
    if (booting) { boot_frames++; Display d = gpu_display(); static bool loader; if (boot_frames == 1) loader = false; if (boot_frames > 1000 && d.w == 256) loader = true; if ((loader && d.w == 320) || boot_frames > 6000) booting = false; }
    if (eeprom_dirty && ++run >= 60) { run = 0; eeprom_dirty = !eeprom_save((data + L"cryptkiller.eep").c_str()); }
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED);
    wchar_t p[1024]; GetModuleFileNameW(nullptr, p, 1024); dir = p; dir.resize(dir.find_last_of(L"\\/") + 1); data = dir;
    // --rom=<cryptklr.zip> --disk=<420uaa04.chd> --data=<folder for settings>. Without them everything is next to the program.
    std::wstring rom, disk, to; auto env = [](const wchar_t *n) { wchar_t v[2048]; DWORD k = GetEnvironmentVariableW(n, v, 2048); return k && k < 2048 ? std::wstring(v, k) : std::wstring(); };
    launcher = env(L"RECOMPLAUNCHER") == L"1"; to = env(L"RECOMPLAUNCHER_DATA");
    for (int i = 1; i < __argc; i++) { std::wstring a = __wargv[i]; for (auto [key, val] : { std::pair{ L"--rom=", &rom }, { L"--disk=", &disk }, { L"--data=", &to } }) if (!a.compare(0, wcslen(key), key)) *val = a.substr(wcslen(key)); }
    if (!to.empty()) { CreateDirectoryW(to.c_str(), nullptr); data = to; if (data.back() != L'\\' && data.back() != L'/') data += L'\\'; }
    ini = data + L"cryptkiller.ini";
    int sh = GetSystemMetrics(SM_CYSCREEN), sw = GetSystemMetrics(SM_CXSCREEN); for (auto &r : RES) if (r.lines <= std::max(480, sh)) opt.res.value = (int)(&r - RES); const int best = opt.res.value; opts_load(); if (opt.res.value < 0) opt.res.value = best;     // -1: choose for this screen
    opt.res.value = std::clamp(opt.res.value, 0, (int)std::size(RES) - 1); opt.speed.value = std::clamp(opt.speed.value, 1, 10); opt.mouse.value = std::clamp(opt.mouse.value, 0, 3); opt.volume.value = std::clamp(opt.volume.value, 0, 300); dip_switches = (u8)opt.dips.value;
    std::wstring err; if (int code = media_load(dir, rom, disk, err)) return fail(err, code);
    eeprom_load((data + L"cryptkiller.eep").c_str());
    WNDCLASSW wc{}; wc.style = CS_DBLCLKS; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"CryptKiller"; wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1)); RegisterClassW(&wc);
    opt.wide.value = opt.wide.value != 0; int ch = std::max(480, sh * 3 / 4), cw = opt.wide.value ? ch * 16 / 9 : ch * 4 / 3; RECT r{ 0, 0, cw, ch }; AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE); int ww = r.right - r.left, wh = r.bottom - r.top;
    wnd = CreateWindowW(L"CryptKiller", L"Crypt Killer – F1 or controller Y for settings", WS_OVERLAPPEDWINDOW, std::max(0, (sw - ww) / 2), std::max(0, (sh - wh) / 2), ww, wh, nullptr, nullptr, inst, nullptr); if (!wnd) return fail(L"Could not create the window."); ShowWindow(wnd, SW_SHOW); GetClientRect(wnd, &r); client_w = r.right; client_h = r.bottom;
    std::string e; if (!render_init(wnd, e)) return fail(L"Could not start the graphics card: " + std::wstring(e.begin(), e.end()), 22);
    render_resize(client_w, client_h); if (int was = opt.full.value; was || env(L"RECOMPLAUNCHER_MODE") == L"bigpicture") { opt.full.value = 0; set_full(true); opt.full.value = was; } set_res(opt.res.value); gpu_set_wide(opt.wide.value); opt.reverb.value = std::clamp(opt.reverb.value, 0, 3); snd_reverb = opt.reverb.value; apply_graphics(); pads_init(dir); outputs_set(opt.recoil.value); sound_open(); timeBeginPeriod(1); restart();
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); PROCESS_POWER_THROTTLING_STATE pt{ 1, 1 | 4, 0 };      // no energy saving for this program: a fast processor core and exact timers
    if (!SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof pt)) { pt.ControlMask = 1; SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &pt, sizeof pt); }
    double next = now(); const double T = 1 / GAME_HZ; double last = next, debt = 0; int queue = 3; bool was_ui = false; std::wstring shown; int ret = 0;
    while (!quit) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } if (quit) break;
        pads_poll(); if (menu && gun_setup_poll()) menu_dirty = true; else if (menu) menu_pads(); else for (auto &p : pads) if (p.on && p.g.wButtons & ~p.old.wButtons & XINPUT_GAMEPAD_Y) { menu_open(); break; } if (want_restart) { want_restart = false; restart(); }
        int every = 0; const bool fast_boot = booting && opt.skip.value; double rate = opt.sync.value && !fast_boot && !IsIconic(wnd) ? sync_rate(every) : 0, step = rate ? 1 / rate : T;
        if (!menu) { if (booting && opt.skip.value) { double t = now(); do { frame(); audio_out.clear(); } while (booting && now() - t < .014); } else { double t0 = now(); frame(); if (!booting) { t_game.add((float)((now() - t0) * 1000)); t_card.add(render_ms); } int &q = queue; if (rate) { static double fix; fix = std::clamp(fix + (q > 4 ? -.0002 : q < 3 ? .0002 : -fix * .02), -.004, .004); sound_stretch(GAME_HZ / rate * (1 + fix)); q = sound_frame(); } else { q = sound_frame(); step = T * (q > 4 ? 1.004 : q < 3 ? .996 : 1); } } }
        else audio_out.clear();
        outputs_poll(fired); fired = 0;
        std::wstring text = booting ? L"The arcade cabinet is starting up and testing itself…" : note_ticks > 0 ? note : L""; if (note_ticks > 0) note_ticks--;
        bool ui = menu || !text.empty(), ch2 = false; if (ui && (menu ? menu_dirty : text != shown || menu_dirty || !was_ui)) { draw_panel(menu, text); ch2 = true; menu_dirty = false; shown = menu ? L"" : text; } was_ui = ui && !menu;
        RECT g = game_rect(); Sprite sp[3]; int n = 0; static const float C[3][3] = { { .35f, .6f, 1 }, { .35f, 1, .35f }, { 1, .3f, .25f } };
        if (opt.cross.value && !menu && !booting) for (int i = 0; i < 3; i++) if (aim[i].seen) sp[n++] = { g.left + aim[i].x * (g.right - g.left), g.top + aim[i].y * (g.bottom - g.top), (g.bottom - g.top) * .075f, C[i][0], C[i][1], C[i][2] };
        if (float x, y; menu && gun_setup_target(x, y)) sp[n++] = { g.left + x * (g.right - g.left), g.top + y * (g.bottom - g.top), (g.bottom - g.top) * .12f, 1, .85f, .3f };
        Picture pic{ g, opt.smooth.value != 0, sp, n, ui ? panel_px.data() : nullptr, panel, ch2, menu ? .45f : 1.f, queue < 2 && !menu ? 0 : every, opt.scan.value, side_px() / 320 }; if (!render_present(pic)) { ret = fail(L"The graphics card stopped responding. Please start the program again."); break; }
        if (rate) {                                          // the screen sets the pace; the clock only guards against running too fast. Frames are only skipped if the sound would run dry
            double t = now(), took = t - last; last = t; debt = took > .1 ? 0 : std::min(debt + took - step, 3 * step); if (std::fabs(took - step) < step / 10) debt *= .98;
            static float late; late = took > .1 ? 0 : std::max(0.f, late + (took > step * 1.1 ? 1 : -.2f)); if (late > 90) { late = 0; bad_hz = screen_hz; }
            if (debt < -step / 2) { double end = t - debt; while ((t = now()) < end) if (end - t > .002) Sleep(1); else YieldProcessor(); last = t; debt = 0; } next = t; continue; }
        last = now(); debt = 0; next += step; double t = now(); if (t > next + .1 || t < next - .1) next = t; while ((t = now()) < next) if (next - t > .002) Sleep(1); else YieldProcessor();
        if (IsIconic(wnd)) Sleep(10);
    }
    buzz_stop(); opts_save(); if (eeprom_dirty) eeprom_save((data + L"cryptkiller.eep").c_str()); if (wo.h) waveOutReset(wo.h); timeEndPeriod(1); outputs_set(false); pads_quit(); return ret;
}
