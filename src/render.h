// Direct3D 11 output: scales the picture to the window and redraws the game's polygons at high resolution.
#pragma once
#include "gq.h"
#include <windows.h>
#include <string>
struct Sprite { float x, y, size, r, g, b; };            // crosshair, window pixels
struct Picture {
    RECT game; bool smooth; const Sprite *cross; int crosses;
    const u32 *ui; RECT ui_at;                           // opaque-ish menu panel (premultiplied BGRA), or null
    bool ui_changed; float dim;
    int sync;                                            // wait for this many screen refreshes, 0 = do not wait
    int scanlines;                                       // 0 = off, 1, 2 = stronger
    float side;                                          // widescreen strip on each side, as a part of the picture width
};
bool render_init(HWND, std::string &error);
void render_resize(int w, int h);
bool render_set_height(int lines, bool wide);                     // 240 = original software picture, else internal height
bool render_present(const Picture &);                    // false = device lost
extern std::wstring render_card; extern float render_ms;  // the graphics card in use, and its time for a recent frame
extern int render_fb_textures;                           // statistics: textures read from the picture area
