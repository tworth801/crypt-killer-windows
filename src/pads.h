// Controllers through SDL3: Xbox, PlayStation, Nintendo and many others, with the same button places on all of them.
#pragma once
#include <windows.h>
#include <string>
#include <xinput.h>
constexpr int PADS = 4;
void pads_init(const std::wstring &dir);                  // also reads extra controllers from dir\gamecontrollerdb.txt
bool pads_get(int slot, XINPUT_GAMEPAD &state);           // false = nothing connected there. Slot 0 refreshes all of them
void pads_rumble(int slot, int low, int high, int ms);
void pads_quit();
