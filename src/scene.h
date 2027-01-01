// Reads the game's drawing list just before it is drawn, to find out what the visual effects need: how far away the flat
// figures are, where they stand, what gives light, and when somebody shoots or is hit. It only reads; the game never notices.
#pragma once
#include "gq.h"
struct Effects { int sprite_fog = 0, shadows = 0, muzzle = 0, lights = 0, hit = 0, filter = 0, bloom = 0, film = 0, vignette = 0, shake = 0, split = 0;      // 0 = off, 1, 2 = stronger
    bool draw() const { return sprite_fog || shadows || muzzle || lights || hit || filter || post(); }   // needs the second polygon shader
    bool post() const { return bloom || film || vignette || shake || split; } };
extern Effects effects;                                   // only set while the enhanced picture is on and the resolution is above the original
extern bool shot_flash;                                   // the game's own white flash when somebody shoots
constexpr int MAX_LIGHTS = 8, MAX_BLOBS = 16;
struct Scene {
    bool on;                                              // this is a 3D scene, not a title or a menu
    float cam[3], fa, fb;                                 // centre of the projection and its distance; the level's fog
    int lights, blobs; float light[MAX_LIGHTS][8];        // x, y, z, reach, r, g, b
    float blob[MAX_BLOBS][4];                             // contact shadow: x, y, z, half width
    int flash;                                            // the white flash is on the screen
    float shake, mix;                                     // 1 = just hit, fades out; mix: 0 to 1 while a scene begins
};
extern Scene scene;
void scene_scan(u32 list);                                // the list is about to be drawn
void scene_slot(u32 at);                                  // drawing has reached this place in the ordering table
void scene_shot();                                        // the game put its white flash on the screen
void scene_hurt();                                        // the game made a player's panel red
void scene_vblank();
extern float gte_centre[3];                               // OFX, OFY, H of the last projection
// What the polygon shader has to know about a flat figure.
enum : u32 { X_DEPTH = 1, X_HUD = 2, X_SHADOW = 4, X_FILTER = 8, X_HIT = 8, X_GLOW = 16 };    // X_HIT, X_GLOW: 8-bit amounts from that bit
struct Extra { u32 flags = 0, uv = 0; float z = 0; };
Extra scene_figure(const u32 *cmd, u32 at, int oy);       // for a textured four-corner polygon without 3D positions
