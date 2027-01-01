#include "pads.h"
#include <SDL3/SDL.h>
#include <algorithm>
static SDL_Gamepad *open_[PADS]; static bool ready; static std::vector<unsigned> hidden; static std::vector<Stick> sticks; static std::vector<SDL_Joystick *> stick_open;
void pads_init(const std::wstring &dir) {
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1"); SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    ready = SDL_Init(SDL_INIT_GAMEPAD); if (!ready) return; SDL_SetJoystickEventsEnabled(false); SDL_SetGamepadEventsEnabled(false);
    std::wstring f = dir + L"gamecontrollerdb.txt"; char p[4096]; if (GetFileAttributesW(f.c_str()) != INVALID_FILE_ATTRIBUTES && WideCharToMultiByte(CP_UTF8, 0, f.c_str(), -1, p, sizeof p, nullptr, nullptr)) SDL_AddGamepadMappingsFromFile(p);
}
static void refresh() {
    static int tick; SDL_UpdateGamepads(); SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    for (auto &g : open_) if (g && !SDL_GamepadConnected(g)) { SDL_CloseGamepad(g); g = nullptr; }
    if (tick++ % 16) return; int n = 0; SDL_JoystickID *ids = SDL_GetGamepads(&n);
    for (int i = 0; ids && i < n; i++) { if (SDL_GetGamepadFromID(ids[i])) continue; auto at = std::find(open_, open_ + PADS, nullptr); if (at == open_ + PADS) break; *at = SDL_OpenGamepad(ids[i]); }
    SDL_free(ids);
}
bool pads_get(int slot, XINPUT_GAMEPAD &s) {
    s = {}; if (!ready) return false; if (!slot) refresh(); SDL_Gamepad *g = open_[slot]; if (!g || std::find(hidden.begin(), hidden.end(), SDL_GetGamepadID(g)) != hidden.end()) return false;
    static const struct { SDL_GamepadButton from; WORD to; } B[] = { { SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A }, { SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B }, { SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X }, { SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y },
        { SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK }, { SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START }, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT } };
    for (auto &b : B) if (SDL_GetGamepadButton(g, b.from)) s.wButtons |= b.to;
    auto ax = [&](SDL_GamepadAxis a) { return (int)SDL_GetGamepadAxis(g, a); }; auto up = [](int v) { return (SHORT)std::clamp(-v, -32768, 32767); };   // SDL: down is positive
    s.bLeftTrigger = (BYTE)std::clamp(ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7, 0, 255); s.bRightTrigger = (BYTE)std::clamp(ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7, 0, 255);
    s.sThumbLX = (SHORT)ax(SDL_GAMEPAD_AXIS_LEFTX); s.sThumbLY = up(ax(SDL_GAMEPAD_AXIS_LEFTY)); s.sThumbRX = (SHORT)ax(SDL_GAMEPAD_AXIS_RIGHTX); s.sThumbRY = up(ax(SDL_GAMEPAD_AXIS_RIGHTY)); return true;
}
void pads_rumble(int slot, int low, int high, int ms) { if (ready && open_[slot]) SDL_RumbleGamepad(open_[slot], (Uint16)low, (Uint16)high, (Uint32)ms); }
static bool known(SDL_GamepadType t) { return t != SDL_GAMEPAD_TYPE_UNKNOWN && t != SDL_GAMEPAD_TYPE_STANDARD; }
bool pads_known(int slot) { return ready && open_[slot] && known(SDL_GetGamepadType(open_[slot])); }
void pads_hide(const std::vector<unsigned> &ids) { hidden = ids; }
const std::vector<Stick> &sticks_get() { return sticks; }
static std::wstring wide(const char *s) { if (!s) return L""; wchar_t w[512]; return MultiByteToWideChar(CP_UTF8, 0, s, -1, w, 512) ? w : L""; }
void sticks_poll(bool wanted) {
    if (!ready) return; static int tick; SDL_UpdateJoysticks();
    for (size_t i = 0; i < stick_open.size();) if (!wanted || !SDL_JoystickConnected(stick_open[i])) { SDL_CloseJoystick(stick_open[i]); stick_open.erase(stick_open.begin() + i); sticks.erase(sticks.begin() + i); } else i++;
    if (!wanted) { tick = 0; return; }
    if (!(tick++ % 16)) { int n = 0; SDL_JoystickID *ids = SDL_GetJoysticks(&n);
        for (int i = 0; ids && i < n; i++) { if (std::any_of(sticks.begin(), sticks.end(), [&](const Stick &s) { return s.id == ids[i]; }) || known(SDL_GetGamepadTypeForID(ids[i]))) continue; SDL_Joystick *j = SDL_OpenJoystick(ids[i]); if (!j) continue;
            char g[33]; SDL_GUIDToString(SDL_GetJoystickGUID(j), g, sizeof g); Stick s{ ids[i], wide(SDL_GetJoystickName(j)), wide(g), wide(SDL_GetJoystickPath(j)) }; if (s.name.empty()) s.name = L"Joystick"; stick_open.push_back(j); sticks.push_back(s); }
        SDL_free(ids); }
    for (size_t i = 0; i < sticks.size(); i++) { Stick &s = sticks[i]; SDL_Joystick *j = stick_open[i]; s.axes.resize(std::max(0, SDL_GetNumJoystickAxes(j))); s.buttons.resize(std::max(0, SDL_GetNumJoystickButtons(j)));
        for (size_t k = 0; k < s.axes.size(); k++) s.axes[k] = SDL_GetJoystickAxis(j, (int)k); for (size_t k = 0; k < s.buttons.size(); k++) s.buttons[k] = SDL_GetJoystickButton(j, (int)k); }
}
void pads_quit() { if (!ready) return; sticks_poll(false); for (auto &g : open_) if (g) { SDL_CloseGamepad(g); g = nullptr; } ready = false; SDL_Quit(); }
