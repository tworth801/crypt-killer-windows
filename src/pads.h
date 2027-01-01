// Controllers through SDL3: Xbox, PlayStation, Nintendo and many others, with the same button places on all of them.
#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <xinput.h>
constexpr int PADS = 4;
void pads_init(const std::wstring &dir);                  // also reads extra controllers from dir\gamecontrollerdb.txt
bool pads_get(int slot, XINPUT_GAMEPAD &state);           // false = nothing connected there. Slot 0 refreshes all of them
void pads_rumble(int slot, int low, int high, int ms);
bool pads_known(int slot);                                // a PlayStation, Xbox or Nintendo controller, so certainly not a gun
void pads_quit();
// Every other joystick that Windows knows (DirectInput), with its plain axes (-32768 to 32767) and buttons.
struct Stick { unsigned id; std::wstring name, guid, path; std::vector<int> axes; std::vector<bool> buttons; };
void sticks_poll(bool wanted);                            // not wanted: they are left alone, for other programs
const std::vector<Stick> &sticks_get();
void pads_hide(const std::vector<unsigned> &ids);         // these are guns: pads_get skips them
