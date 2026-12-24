#include "pads.h"
#include <SDL3/SDL.h>
#include <algorithm>
static SDL_Gamepad *open_[PADS]; static bool ready;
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
    s = {}; if (!ready) return false; if (!slot) refresh(); SDL_Gamepad *g = open_[slot]; if (!g) return false;
    static const struct { SDL_GamepadButton from; WORD to; } B[] = { { SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A }, { SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B }, { SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X }, { SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y },
        { SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK }, { SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START }, { SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER }, { SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER },
        { SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP }, { SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN }, { SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT }, { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT } };
    for (auto &b : B) if (SDL_GetGamepadButton(g, b.from)) s.wButtons |= b.to;
    auto ax = [&](SDL_GamepadAxis a) { return (int)SDL_GetGamepadAxis(g, a); }; auto up = [](int v) { return (SHORT)std::clamp(-v, -32768, 32767); };   // SDL: down is positive
    s.bLeftTrigger = (BYTE)std::clamp(ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >> 7, 0, 255); s.bRightTrigger = (BYTE)std::clamp(ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >> 7, 0, 255);
    s.sThumbLX = (SHORT)ax(SDL_GAMEPAD_AXIS_LEFTX); s.sThumbLY = up(ax(SDL_GAMEPAD_AXIS_LEFTY)); s.sThumbRX = (SHORT)ax(SDL_GAMEPAD_AXIS_RIGHTX); s.sThumbRY = up(ax(SDL_GAMEPAD_AXIS_RIGHTY)); return true;
}
void pads_rumble(int slot, int low, int high, int ms) { if (ready && open_[slot]) SDL_RumbleGamepad(open_[slot], (Uint16)low, (Uint16)high, (Uint32)ms); }
void pads_quit() { if (!ready) return; for (auto &g : open_) if (g) { SDL_CloseGamepad(g); g = nullptr; } ready = false; SDL_Quit(); }
