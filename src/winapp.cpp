// Windows program: window, native Xbox controllers (XInput), mouse, keyboard, sound and the F1 settings menu.
#include "render.h"
#include "media.h"
#include "settings.h"
#include "sound.h"
#include <windowsx.h>
#include <mmsystem.h>
#include <xinput.h>
#include <algorithm>
#include <cmath>
static HWND wnd; static bool quit, active = true, booting, menu, menu_dirty, full, want_restart; static std::wstring dir, data, ini;   // dir: the program and the game files; data: what the program writes
static bool launcher;                                      // started by RecompLauncher (or another launcher that reads recomplauncher.json)
static int boot_frames, note_ticks; static std::wstring note;
static int client_w, client_h; static WINDOWPLACEMENT place{ sizeof place };

// ---- program settings (cryptkiller.ini) ----
struct Opt { const wchar_t *key, *old; int value; };       // old: name used by the Dutch test versions
static struct { Opt res{ L"Resolution", L"Resolutie", 0 }, full{ L"Fullscreen", L"VolledigScherm", 0 }, smooth{ L"SmoothScaling", L"Zacht", 0 }, cross{ L"Crosshair", L"Richtkruis", 1 }, speed{ L"CrosshairSpeed", L"Snelheid", 5 }, mouse{ L"MousePlayer", L"MuisSpeler", 1 }, rumble{ L"Rumble", L"Trillen", 1 }, volume{ L"Volume", nullptr, 150 }, reverb{ L"Reverb", L"Galm", 1 }, dips{ L"DipSwitches", nullptr, 0xfd }, skip{ L"FastBoot", L"SnelStarten", 1 }, wide{ L"Widescreen", L"Breedbeeld", 0 }, enh{ L"Enhanced", L"VerbeterdBeeld", 0 }, persp{ L"SteadyTextures", L"RustigeTexturen", 1 }, sub{ L"Stable3D", L"Stabiel3D", 1 }, fog{ L"Fog", L"Mist", 2 }, sync{ L"ScreenSync", nullptr, 1 }; } opt;
static Opt *const all_opts[] = { &opt.res, &opt.full, &opt.smooth, &opt.cross, &opt.speed, &opt.mouse, &opt.rumble, &opt.volume, &opt.reverb, &opt.dips, &opt.skip, &opt.wide, &opt.enh, &opt.persp, &opt.sub, &opt.fog, &opt.sync };
static void opts_load() { for (auto *o : all_opts) { if (o->old) o->value = GetPrivateProfileIntW(L"CryptKiller", o->old, o->value, ini.c_str()); o->value = GetPrivateProfileIntW(L"CryptKiller", o->key, o->value, ini.c_str()); } }
static bool opts_save() { bool ok = true; for (auto *o : all_opts) { if (o->old) WritePrivateProfileStringW(L"CryptKiller", o->old, nullptr, ini.c_str()); ok &= WritePrivateProfileStringW(L"CryptKiller", o->key, std::to_wstring(o->value).c_str(), ini.c_str()) != 0; } return ok; }
static void apply_graphics() { graphics = { opt.enh.value != 0, opt.persp.value != 0, opt.sub.value != 0, opt.fog.value = std::clamp(opt.fog.value, 0, 2) }; }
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
typedef DWORD(WINAPI *GetState)(DWORD, XINPUT_STATE *); typedef DWORD(WINAPI *SetState)(DWORD, XINPUT_VIBRATION *);
static GetState xget; static SetState xset;
static struct Pad { bool on; int player = -1; XINPUT_GAMEPAD g, old; int buzz; } pads[4];
static struct Aim { float x = .5f, y = .5f; bool seen; int idle; } aim[3];
static bool ms_left, ms_right, ms_left_hit, ms_right_hit, keys[256];
static void pads_open() { HMODULE m = nullptr; for (auto n : { L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll" }) if (!m) m = LoadLibraryW(n); if (m) { xget = (GetState)(void *)GetProcAddress(m, "XInputGetState"); xset = (SetState)(void *)GetProcAddress(m, "XInputSetState"); } }
static void pads_poll() {
    static int tick; tick++; if (!xget) return;
    for (int i = 0; i < 4; i++) { Pad &p = pads[i]; if (!p.on && tick % 32 != i * 8 && tick > 1) continue;      // asking for absent pads is slow
        XINPUT_STATE s{}; bool on = xget(i, &s) == ERROR_SUCCESS; p.old = p.on ? p.g : s.Gamepad; p.g = s.Gamepad;
        if (on && !p.on) { bool used[3] = {}; for (auto &o : pads) if (o.on && o.player >= 0 && o.player < 3) used[o.player] = true;
            if (p.player < 0 || p.player > 2 || used[p.player]) { p.player = 3; for (int k = 2; k >= 0; k--) if (!used[k]) p.player = k; }
            if (p.player < 3) { note = L"Controller connected: player " + std::to_wstring(p.player + 1); note_ticks = 180; } }
        if (!on && p.on) { note = L"Controller disconnected"; note_ticks = 180; }
        p.on = on; }
}
static void buzz(int player) { if (!opt.rumble.value || !xset) return; for (int i = 0; i < 4; i++) if (pads[i].on && pads[i].player == player) { XINPUT_VIBRATION v{ 26000, 14000 }; xset(i, &v); pads[i].buzz = 6; } }
static void buzz_stop(bool now) { if (xset) for (int i = 0; i < 4; i++) if (pads[i].buzz && (now || !--pads[i].buzz)) { pads[i].buzz = 0; XINPUT_VIBRATION v{ 0, 0 }; if (pads[i].on) xset(i, &v); } }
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
    if (int m = opt.mouse.value; m >= 1 && m <= 3) { n.trigger[m - 1] |= ms_left || ms_left_hit; n.reload[m - 1] |= ms_right || ms_right_hit; }
    ms_left_hit = ms_right_hit = false;
    for (int i = 0; i < 3; i++) { n.start[i] |= keys['1' + i]; n.coin[i] |= keys['5' + i]; } n.test = keys[VK_F2]; n.service[0] = keys[VK_F3];
    for (int i = 0; i < 3; i++) { int gx = (int)std::floor(aim[i].x * 319.99f); if (gx == -1) gx = -2; n.gun_x[i] = GUN_X0 + std::clamp(gx, -WIDE_M, 319 + WIDE_M);   // -1 means "no aim" to the game
         n.gun_y[i] = GUN_Y0 + (int)(aim[i].y * 239.99f); if (n.trigger[i] && !was[i]) buzz(i); was[i] = n.trigger[i]; }
    inputs = n;
}

// ---- F1 menu ----
enum Item { FREEPLAY, DIFF, LIVES, BLOOD, DEMO, STAGES, PLAYERS, WIDE, RESOL, FULLSC, SYNC, ENHANCED, PERSP, SUBPIX, FOG, FILTER, CROSS, MOUSE, SPEED, RUMBLE, VOLUME, REVERB, FASTBOOT, FACTORY, RESTART, RESUME, QUIT, ITEMS };
static int sel; static RECT panel; static int row_h, row_top; static bool factory_sure; static std::vector<u32> panel_px;
static const wchar_t *const NAMES[ITEMS] = { L"Free Play (no credits needed)", L"Difficulty", L"Lives", L"Blood", L"Demo sound", L"Stages", L"Number of players", L"Widescreen (see more to the sides)", L"Resolution", L"Full screen", L"Match screen refresh (smoother)", L"Enhanced picture", L"    • Steady textures (no warping)", L"    • Stable 3D (no jitter)", L"    • Fog", L"Picture at original resolution", L"Show crosshair", L"Mouse controls", L"Crosshair speed (controller)", L"Controller rumble when shooting", L"Volume", L"Reverb (echo)", L"Fast start-up test", L"Cabinet factory settings", L"Restart game", L"Resume", L"Quit" };
static std::wstring value(int i) {
    static const wchar_t *const D[8] = { L"easiest", L"very easy", L"easy", L"medium", L"medium hard", L"hard", L"very hard", L"hardest" }; auto yn = [](bool b) { return std::wstring(b ? L"On" : L"Off"); };
    switch (i) { case FREEPLAY: return yn(setting_get(EE_FREE_PLAY)); case DIFF: { int d = setting_get(EE_DIFFICULTY) & 7; return std::to_wstring(d + 1) + L" – " + D[d]; } case LIVES: return std::to_wstring(setting_get(EE_LIVES)); case BLOOD: return yn(setting_get(EE_VIOLENT));
        case DEMO: { int v = setting_get(EE_DEMO_SOUND); return v == 0 ? L"Always" : v == 1 ? L"Once every 4 times" : L"Off"; } case STAGES: return dip_switches & 2 ? L"Endless" : L"End after 6 stages"; case PLAYERS: return dip_switches & 16 ? L"3" : L"2";
        case SYNC: { int e; double hz = sync_rate(e); return !opt.sync.value ? L"Off" : hz || !screen_hz ? L"On" : L"On, but does not fit " + std::to_wstring(screen_hz) + L" Hz"; }
        case WIDE: return yn(opt.wide.value); case ENHANCED: return !opt.enh.value ? L"Off (arcade)" : opt.res.value ? L"On" : L"On, but needs a higher resolution"; case PERSP: return yn(opt.persp.value); case SUBPIX: return yn(opt.sub.value);
        case FOG: return opt.fog.value == 0 ? L"Original" : opt.fog.value == 1 ? L"Smooth" : L"Atmospheric";
        case RESOL: { auto &q = RES[opt.res.value]; int w = (int)std::lround(q.lines * (4 / 3.f + 2 * side_px() / 240)); return std::to_wstring(w) + L" × " + std::to_wstring(q.lines) + (*q.name ? std::wstring(L" (") + q.name + L")" : L""); } case FULLSC: return yn(full); case FILTER: return opt.smooth.value ? L"Smooth" : L"Sharp"; case CROSS: return yn(opt.cross.value); case MOUSE: return opt.mouse.value ? L"Player " + std::to_wstring(opt.mouse.value) : L"Nobody (off)"; case SPEED: return std::to_wstring(opt.speed.value);
        case RUMBLE: return yn(opt.rumble.value); case VOLUME: return std::to_wstring(opt.volume.value) + L"%"; case REVERB: { static const wchar_t *const G[] = { L"Off", L"Normal (like the cabinet)", L"Strong", L"Extra strong" }; return G[opt.reverb.value]; } case FASTBOOT: return yn(opt.skip.value); case FACTORY: return factory_sure ? L"Are you sure? Select again" : L""; } return L"";
}
static void set_full(bool on) {
    if (on == full) return; full = on; opt.full.value = on;
    if (on) { GetWindowPlacement(wnd, &place); MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi); SetWindowLongW(wnd, GWL_STYLE, WS_POPUP | WS_VISIBLE); auto &r = mi.rcMonitor; SetWindowPos(wnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED); }
    else { SetWindowLongW(wnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE); SetWindowPlacement(wnd, &place); SetWindowPos(wnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED); }
    menu_dirty = true;
}
static void set_res(int i) { int old = opt.res.value; opt.res.value = i; if (!render_set_height(RES[i].lines, opt.wide.value)) { opt.res.value = old; if (!render_set_height(RES[old].lines, opt.wide.value)) { opt.res.value = 0; render_set_height(240, opt.wide.value); } note = L"This graphics card cannot do that resolution"; note_ticks = 240; } }
static void fit_window() {                                // give a normal window the shape of the picture
    WINDOWPLACEMENT wp{ sizeof wp }; if (full || !GetWindowPlacement(wnd, &wp) || wp.showCmd != SW_SHOWNORMAL) return; MONITORINFO mi{ sizeof mi }; GetMonitorInfoW(MonitorFromWindow(wnd, MONITOR_DEFAULTTONEAREST), &mi); RECT &wa = mi.rcWork, o; GetWindowRect(wnd, &o);
    int bw = o.right - o.left - client_w, bh = o.bottom - o.top - client_h, h = client_h, w = opt.wide.value ? h * 16 / 9 : h * 4 / 3; int room = wa.right - wa.left - bw; if (w > room) { h = h * room / w; w = room; }
    int x = std::clamp<int>((o.left + o.right - w - bw) / 2, wa.left, std::max<int>(wa.left, wa.right - w - bw)); SetWindowPos(wnd, nullptr, x, o.top, w + bw, h + bh, SWP_NOZORDER | SWP_NOACTIVATE);
}
static void set_wide(bool on) { opt.wide.value = on; set_res(opt.res.value); gpu_set_wide(on); fit_window(); menu_dirty = true; }
static void close_menu() { menu = factory_sure = false; if (!opts_save() || (eeprom_dirty && !eeprom_save((data + L"cryptkiller.eep").c_str()))) { note = L"Could not save the settings"; note_ticks = 300; } else eeprom_dirty = false; ms_left = ms_right = ms_left_hit = ms_right_hit = false; }
static void change(int i, int d, bool pressed) {          // d = -1 / +1; pressed = chosen with Enter, A or a click
    auto cyc = [&](int v, int lo, int hi) { v += d; return v > hi ? (pressed ? lo : hi) : v < lo ? (pressed ? hi : lo) : v; }; auto ee = [&](int b, int lo, int hi) { int v = cyc(std::clamp(setting_get(b), lo, hi), lo, hi); if (lo == 0 && hi == 1) v = !setting_get(b); setting_apply_live(b, v); };
    if (i != FACTORY) factory_sure = false;
    switch (i) { case FREEPLAY: ee(EE_FREE_PLAY, 0, 1); break; case DIFF: ee(EE_DIFFICULTY, 0, 7); break; case LIVES: ee(EE_LIVES, 1, 5); break; case BLOOD: ee(EE_VIOLENT, 0, 1); break; case DEMO: ee(EE_DEMO_SOUND, 0, 2); break;
        case STAGES: dip_switches ^= 2; opt.dips.value = dip_switches; break; case PLAYERS: dip_switches ^= 16; opt.dips.value = dip_switches; break;
        case ENHANCED: opt.enh.value ^= 1; apply_graphics(); break; case PERSP: opt.persp.value ^= 1; apply_graphics(); break; case SUBPIX: opt.sub.value ^= 1; apply_graphics(); break; case FOG: opt.fog.value = cyc(opt.fog.value, 0, 2); apply_graphics(); break;
        case WIDE: set_wide(!opt.wide.value); break; case RESOL: set_res(cyc(opt.res.value, 0, (int)std::size(RES) - 1)); break; case FULLSC: set_full(!full); break; case SYNC: opt.sync.value ^= 1; bad_hz = 0; break; case FILTER: opt.smooth.value ^= 1; break; case CROSS: opt.cross.value ^= 1; break; case MOUSE: opt.mouse.value = cyc(opt.mouse.value, 0, 3); break; case SPEED: opt.speed.value = cyc(opt.speed.value, 1, 10); break;
        case RUMBLE: opt.rumble.value ^= 1; break; case VOLUME: opt.volume.value = cyc(opt.volume.value / 25, 0, 12) * 25; break; case REVERB: opt.reverb.value = cyc(opt.reverb.value, 0, 3); snd_reverb = opt.reverb.value; break; case FASTBOOT: opt.skip.value ^= 1; break;
        case FACTORY: if (!pressed) break; if (!factory_sure) factory_sure = true; else { eeprom_defaults(); dip_switches = 0xfd; opt.dips.value = 0xfd; factory_sure = false; want_restart = true; close_menu(); } break;
        case RESTART: if (pressed) { want_restart = true; close_menu(); } break; case RESUME: if (pressed) close_menu(); break; case QUIT: if (pressed) { close_menu(); quit = true; } break; }
    menu_dirty = true;
}
static void draw_panel(bool is_menu, const std::wstring &text) {
    float k = std::max(.6f, std::min(client_w / 960.f, client_h / 720.f)); int W = (int)((is_menu ? 760 : 520) * k), H; row_h = (int)(22 * k); row_top = (int)(62 * k); H = is_menu ? row_top + row_h * ITEMS + (int)(58 * k) : (int)(44 * k);
    panel = { (client_w - W) / 2, is_menu ? std::max(0, (client_h - H) / 2) : client_h - H - (int)(40 * k), 0, 0 }; panel.right = panel.left + W; panel.bottom = panel.top + H;
    BITMAPINFO bi{}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB }; void *bits; HDC dc = CreateCompatibleDC(nullptr); HBITMAP bm = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0); if (!bm) { DeleteDC(dc); return; } HGDIOBJ ob = SelectObject(dc, bm);
    auto box = [&](RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }; auto font = [&](float px, int w) { return CreateFontW(-(int)(px * k), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, L"Segoe UI"); };
    HFONT big = font(26, 700), mid = font(16, 400), bold = font(16, 700), small_ = font(14, 400); HGDIOBJ of = SelectObject(dc, mid); SetBkMode(dc, TRANSPARENT); box({ 0, 0, W, H }, RGB(18, 20, 28)); int m = (int)(26 * k);
    auto put = [&](RECT r, const std::wstring &s, HFONT f, COLORREF c, UINT a) { SelectObject(dc, f); SetTextColor(dc, c); DrawTextW(dc, s.c_str(), -1, &r, a | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX); };
    if (!is_menu) put({ m, 0, W - m, H }, text, mid, RGB(240, 240, 240), DT_CENTER);
    else { box({ 0, 0, W, (int)(4 * k) }, RGB(200, 40, 32)); put({ m, (int)(8 * k), W - m, row_top }, L"Settings", big, RGB(255, 255, 255), DT_LEFT);
        for (int i = 0; i < ITEMS; i++) { RECT r{ m / 2, row_top + i * row_h, W - m / 2, row_top + (i + 1) * row_h }; if (i == sel) box(r, RGB(150, 32, 28)); r.left = m; r.right = W - m; std::wstring v = value(i); put(r, NAMES[i], i == sel ? bold : mid, i == sel ? RGB(255, 255, 255) : i >= PERSP && i <= FOG && !opt.enh.value ? RGB(110, 114, 126) : RGB(205, 208, 216), DT_LEFT); if (!v.empty()) put(r, (i == sel && i < FACTORY ? L"‹  " + v + L"  ›" : v), i == sel ? bold : mid, i == sel ? RGB(255, 255, 255) : i >= PERSP && i <= FOG && !opt.enh.value ? RGB(130, 112, 70) : RGB(255, 200, 90), DT_RIGHT); }
        int y = row_top + ITEMS * row_h + (int)(4 * k), l = (int)(22 * k); put({ m, y, W - m, y + l }, sel == STAGES || sel == PLAYERS ? L"This change takes effect after \"Restart game\"." : L"Controller: left/right changes, A selects, B closes.  Mouse: click to change.  Keyboard: arrows and Enter.", small_, sel == STAGES || sel == PLAYERS ? RGB(255, 200, 90) : RGB(150, 155, 168), DT_LEFT);
        put({ m, y + l, W - m, y + 2 * l }, L"In game: 1/2/3 = start, 5/6/7 = coin, left mouse = shoot, right mouse = reload, F11 = full screen.", small_, RGB(150, 155, 168), DT_LEFT); }
    GdiFlush(); panel_px.assign((u32 *)bits, (u32 *)bits + W * H);
    for (auto &p : panel_px) { u32 a = (p & 0xffffff) == 0x12141c ? 232 : 255; p = (((p & 0xff00ff) * a >> 8) & 0xff00ff) | (((p & 0xff00) * a >> 8) & 0xff00) | a << 24; }
    SelectObject(dc, of); for (HFONT f : { big, mid, bold, small_ }) DeleteObject(f); SelectObject(dc, ob); DeleteObject(bm); DeleteDC(dc);
}
static int row_at(int x, int y) { if (x < panel.left || x >= panel.right || y < panel.top + row_top) return -1; int r = (y - panel.top - row_top) / std::max(1, row_h); return r < ITEMS ? r : -1; }
static void menu_open() { menu = menu_dirty = true; sel = 0; factory_sure = false; memset(keys, 0, sizeof keys); buzz_stop(true); }
static void menu_pads() {
    static int hold; int b = 0, nb = 0; for (auto &p : pads) if (p.on) { auto bits = [](const XINPUT_GAMEPAD &g) { int w = g.wButtons; if (g.sThumbLY > 18000) w |= XINPUT_GAMEPAD_DPAD_UP; if (g.sThumbLY < -18000) w |= XINPUT_GAMEPAD_DPAD_DOWN; if (g.sThumbLX < -18000) w |= XINPUT_GAMEPAD_DPAD_LEFT; if (g.sThumbLX > 18000) w |= XINPUT_GAMEPAD_DPAD_RIGHT; return w; }; int c = bits(p.g); b |= c; nb |= c & ~bits(p.old); }
    int dirs = b & 15; hold = dirs ? hold + 1 : 0; if (hold > 24 && hold % 6 == 0) nb |= dirs;
    if (nb & XINPUT_GAMEPAD_DPAD_UP) sel = (sel + ITEMS - 1) % ITEMS, menu_dirty = true; if (nb & XINPUT_GAMEPAD_DPAD_DOWN) sel = (sel + 1) % ITEMS, menu_dirty = true;
    if (nb & XINPUT_GAMEPAD_DPAD_LEFT) change(sel, -1, false); else if (nb & XINPUT_GAMEPAD_DPAD_RIGHT) change(sel, 1, false); else if (nb & XINPUT_GAMEPAD_A) change(sel, 1, true); else if (nb & (XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START)) close_menu();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    int x = GET_X_LPARAM(l), y = GET_Y_LPARAM(l);
    switch (m) {
    case WM_CLOSE: quit = true; return 0; case WM_ERASEBKGND: return 1; case WM_PAINT: ValidateRect(h, nullptr); return 0;
    case WM_SIZE: if (w != SIZE_MINIMIZED) { client_w = LOWORD(l); client_h = HIWORD(l); render_resize(client_w, client_h); menu_dirty = true; } return 0;
    case WM_ACTIVATE: active = LOWORD(w) != WA_INACTIVE; if (!active) { memset(keys, 0, sizeof keys); ms_left = ms_right = false; buzz_stop(true); } return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = { 480, 400 }; return 0;
    case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(menu || !opt.mouse.value ? LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW) : nullptr); return TRUE; } break;
    case WM_SYSKEYDOWN: if (w == VK_RETURN) { if (!(l & (1 << 30))) set_full(!full); return 0; } if (w == VK_F10) return 0; break;
    case WM_KEYDOWN: { bool rep = l & (1 << 30);
        if (w == VK_F1 || w == VK_ESCAPE) { if (!rep) { if (menu) close_menu(); else menu_open(); } return 0; } if (w == VK_F11) { if (!rep) set_full(!full); return 0; }
        if (menu) { switch (w) { case VK_UP: sel = (sel + ITEMS - 1) % ITEMS; break; case VK_DOWN: sel = (sel + 1) % ITEMS; break; case VK_LEFT: change(sel, -1, false); break; case VK_RIGHT: change(sel, 1, false); break; case VK_RETURN: case VK_SPACE: if (!rep) change(sel, 1, true); break; } menu_dirty = true; }
        else if (w < 256) { if (w >= VK_NUMPAD1 && w <= VK_NUMPAD7) w = '1' + (w - VK_NUMPAD1); keys[w] = true; } return 0; }
    case WM_KEYUP: if (w >= VK_NUMPAD1 && w <= VK_NUMPAD7) w = '1' + (w - VK_NUMPAD1); if (w < 256) keys[w] = false; return 0;
    case WM_MOUSEMOVE: if (menu) { static int ox, oy; int r = row_at(x, y); if ((x != ox || y != oy) && r >= 0 && r != sel) { sel = r; menu_dirty = true; } ox = x; oy = y; }
        else if (int p = opt.mouse.value; p >= 1 && p <= 3) { RECT r = game_rect(); if (r.right > r.left && r.bottom > r.top) { static LPARAM last = -1; if (l != last) { last = l; aim[p - 1].x = std::clamp((x - r.left + .5f) / (r.right - r.left), -side_aim(), 1 + side_aim()); aim[p - 1].y = std::clamp((y - r.top + .5f) / (r.bottom - r.top), 0.f, 1.f); aim[p - 1].seen = true; } } } return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_LBUTTONDBLCLK: case WM_RBUTTONDBLCLK: { bool left = m == WM_LBUTTONDOWN || m == WM_LBUTTONDBLCLK;
        if (menu) { int r = row_at(x, y); if (r >= 0) { sel = r; change(r, left ? 1 : -1, left); } } else { if (left) ms_left = ms_left_hit = true; else ms_right = ms_right_hit = true; SetCapture(h); } return 0; }
    case WM_LBUTTONUP: ms_left = false; if (!ms_right) ReleaseCapture(); return 0; case WM_RBUTTONUP: ms_right = false; if (!ms_left) ReleaseCapture(); return 0; }
    return DefWindowProcW(h, m, w, l);
}
static int fail(const std::wstring &m, int code = 1) { if (launcher) return code; MessageBoxW(wnd, m.c_str(), L"Crypt Killer", MB_ICONERROR); return 1; }
static double now() { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart / f.QuadPart; }
static void restart() { board_reset(); booting = true; boot_frames = 0; audio_out.clear(); }
static void frame() {                                     // one emulated frame; watches for the end of the self test
    static int run; read_inputs(); board_frame();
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
    wnd = CreateWindowW(L"CryptKiller", L"Crypt Killer – F1 for settings", WS_OVERLAPPEDWINDOW, std::max(0, (sw - ww) / 2), std::max(0, (sh - wh) / 2), ww, wh, nullptr, nullptr, inst, nullptr); if (!wnd) return fail(L"Could not create the window."); ShowWindow(wnd, SW_SHOW); GetClientRect(wnd, &r); client_w = r.right; client_h = r.bottom;
    std::string e; if (!render_init(wnd, e)) return fail(L"Could not start the graphics card: " + std::wstring(e.begin(), e.end()), 22);
    render_resize(client_w, client_h); if (int was = opt.full.value; was || env(L"RECOMPLAUNCHER_MODE") == L"bigpicture") { opt.full.value = 0; set_full(true); opt.full.value = was; } set_res(opt.res.value); gpu_set_wide(opt.wide.value); opt.reverb.value = std::clamp(opt.reverb.value, 0, 3); snd_reverb = opt.reverb.value; apply_graphics(); pads_open(); sound_open(); timeBeginPeriod(1); restart();
    double next = now(); const double T = 1 / GAME_HZ; double last = next, debt = 0; int queue = 3; bool was_ui = false; std::wstring shown; int ret = 0;
    while (!quit) {
        MSG m; while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } if (quit) break;
        pads_poll(); if (menu) menu_pads(); if (want_restart) { want_restart = false; restart(); }
        int every = 0; const bool fast_boot = booting && opt.skip.value; double rate = opt.sync.value && !fast_boot && !IsIconic(wnd) ? sync_rate(every) : 0, step = rate ? 1 / rate : T;
        if (!menu) { if (booting && opt.skip.value) { double t = now(); do { frame(); audio_out.clear(); } while (booting && now() - t < .014); } else { frame(); int &q = queue; if (rate) { static double fix; fix = std::clamp(fix + (q > 4 ? -.0002 : q < 3 ? .0002 : -fix * .02), -.004, .004); sound_stretch(GAME_HZ / rate * (1 + fix)); q = sound_frame(); } else { q = sound_frame(); step = T * (q > 4 ? 1.004 : q < 3 ? .996 : 1); } } buzz_stop(false); }
        else audio_out.clear();
        std::wstring text = booting ? L"The arcade cabinet is starting up and testing itself…" : note_ticks > 0 ? note : L""; if (note_ticks > 0) note_ticks--;
        bool ui = menu || !text.empty(), ch2 = false; if (ui && (menu ? menu_dirty : text != shown || menu_dirty || !was_ui)) { draw_panel(menu, text); ch2 = true; menu_dirty = false; shown = menu ? L"" : text; } was_ui = ui && !menu;
        RECT g = game_rect(); Sprite sp[3]; int n = 0; static const float C[3][3] = { { .35f, .6f, 1 }, { .35f, 1, .35f }, { 1, .3f, .25f } };
        if (opt.cross.value && !menu && !booting) for (int i = 0; i < 3; i++) if (aim[i].seen) sp[n++] = { g.left + aim[i].x * (g.right - g.left), g.top + aim[i].y * (g.bottom - g.top), (g.bottom - g.top) * .075f, C[i][0], C[i][1], C[i][2] };
        Picture pic{ g, opt.smooth.value != 0, sp, n, ui ? panel_px.data() : nullptr, panel, ch2, menu ? .45f : 1.f, queue < 2 && !menu ? 0 : every, side_px() / 320 }; if (!render_present(pic)) { ret = fail(L"The graphics card stopped responding. Please start the program again."); break; }
        if (rate) {                                          // the screen sets the pace; the clock only guards against running too fast. Frames are only skipped if the sound would run dry
            double t = now(), took = t - last; last = t; debt = took > .1 ? 0 : std::min(debt + took - step, 3 * step); if (std::fabs(took - step) < step / 10) debt *= .98;
            static float late; late = took > .1 ? 0 : std::max(0.f, late + (took > step * 1.1 ? 1 : -.2f)); if (late > 90) { late = 0; bad_hz = screen_hz; }
            if (debt < -step / 2) { double end = t - debt; while ((t = now()) < end) if (end - t > .002) Sleep(1); else YieldProcessor(); last = t; debt = 0; } next = t; continue; }
        last = now(); debt = 0; next += step; double t = now(); if (t > next + .1 || t < next - .1) next = t; while ((t = now()) < next) if (next - t > .002) Sleep(1); else YieldProcessor();
        if (IsIconic(wnd)) Sleep(10);
    }
    buzz_stop(true); opts_save(); if (eeprom_dirty) eeprom_save((data + L"cryptkiller.eep").c_str()); if (wo.h) waveOutReset(wo.h); timeEndPeriod(1); return ret;
}
