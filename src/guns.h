// Guns that Windows sees as a joystick: mounted arcade guns with potentiometers, and light guns in joystick mode. The place of
// the axes is the place on the screen. Every player has a device, two axes, their range and the buttons, kept in cryptkiller.ini.
#pragma once
#include <string>
constexpr int GUNS = 3;
struct GunState { bool on, shoot, reload, start, coin; float x, y; bool has_reload, at_end; };      // x, y: 0 to 1 over the original picture, further in the widescreen strips. at_end: an axis cannot go any further
void guns_load(const std::wstring &ini);
bool guns_save(const std::wstring &ini);
void guns_poll();                                         // once per frame, before pads_get
GunState gun_get(int player);
std::wstring gun_text(int player);                        // for the menu
bool gun_is_set(int player);
void gun_forget(int player);
// The setup: pull the trigger, shoot at three corners, press the other buttons.
enum GunStep { G_TRIGGER, G_TOP_LEFT, G_TOP_RIGHT, G_BOTTOM_RIGHT, G_RELOAD, G_START, G_COIN, G_STEPS };
void gun_setup(int player);
void gun_setup_cancel();
bool gun_setup_poll();                                    // true = something changed on the screen
int gun_setup_player();                                   // -1 = no setup
int gun_setup_step();
std::wstring gun_setup_hint();                            // what went wrong, or empty
bool gun_setup_target(float &x, float &y);                // where to draw the mark to shoot at
