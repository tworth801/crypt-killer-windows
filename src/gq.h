// Konami GQ420 board: shared declarations.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int16_t s16; typedef int32_t s32; typedef int64_t s64;

constexpr u32 RAM_SIZE = 4 << 20;
constexpr u32 CPU_HZ = 33868800;
constexpr u32 FRAME_CYCLES = CPU_HZ * 1000ull / 59825;
constexpr u32 LINES = 263;

// ---- main CPU (R3000A) ----
struct Cpu {
    u32 r[32], hi, lo, pc, npc, sr, cause, epc, badv;
    u32 ld_reg, ld_val;      // pending load (visible after the delay slot)
    bool next_ds;            // next instruction sits in a branch delay slot
    u64 cycles;
};
extern Cpu cpu;
void cpu_reset();
void cpu_run(u64 until);
void gte_reset();
u32 gte_read_data(int r); void gte_write_data(int r, u32 v);
u32 gte_read_ctrl(int r); void gte_write_ctrl(int r, u32 v);
void gte_command(u32 op);
// ---- enhanced picture ----
struct GraphicsConfig { bool enhanced = false, perspective = true, subpixel = true; int fog = 2; };   // fog: 0 original, 1 smooth, 2 atmospheric
extern GraphicsConfig graphics;       // only read while drawing for the high-resolution renderer; the game never notices
// What the GTE knew about a word that the game stored in RAM. kind 1: exact position; 2: face colour before the game's fog.
struct Exact { u32 word; union { struct { float x, y, z; }; struct { u32 rgb; float fa, fb; }; }; };
extern Exact exact[]; extern u8 exact_kind[];
u8 gte_exact(int reg, Exact &e);      // for the register about to be stored; 0 = nothing known
void gte_keep(bool save);             // save / put back all registers
extern u32 extra_hook; extern u8 extra_flag[];   // extra scenery for widescreen, see cpu.cpp

// ---- memory and board ----
extern u8 ram[RAM_SIZE];
extern u8 bios[0x80000];
u32 io_read(u32 phys, int size);
void io_write(u32 phys, u32 v, int size);
void irq_raise(int n);
bool irq_pending();
void board_reset();
void board_frame();          // run one video frame
extern std::string board_error;
extern bool trace_io;

// ---- inputs; gun coordinates are board units ----
struct Inputs {
    bool trigger[3], reload[3], start[3], coin[3], service[3], test;
    int gun_x[3], gun_y[3];
};
extern Inputs inputs;
extern u8 dip_switches;      // active low, as read by the board
constexpr int GUN_X0 = 0x7d, GUN_X1 = 0x1bc, GUN_Y0 = 0, GUN_Y1 = 0xef;

// ---- EEPROM 93C46 ----
extern u16 eeprom[64];
extern bool eeprom_dirty;

// ---- disk ----
bool disk_open(const char *path);                 // raw image (test runner)
void disk_attach(u32 blocks, bool (*read)(u32 lba, u32 count, u8 *to));

// ---- GPU ----
extern u16 vram[1024 * 1024];
void gpu_reset();
void gpu_gp0(u32 v, const Exact *e = nullptr, u8 kind = 0);
void gpu_strips_only(bool on);        // following polygons are drawn beside the picture, not in it
void gpu_gp1(u32 v);
u32 gpu_read();
u32 gpu_status();
void gpu_vblank();
struct Display { int x, y, w, h; bool on, rgb24; };
Display gpu_display();
extern u64 gpu_prims;

// Widescreen: the game already sends scenery that lies outside its 320-pixel picture. With gpu_wide on,
// that part is drawn as well, in strips of WIDE_M pixels left and right of each of the two picture buffers.
// The picture itself, VRAM and everything the game can read back stay exactly the same.
constexpr int WIDE_M = 64;
extern bool gpu_wide;                   // change through gpu_set_wide()
void gpu_set_wide(bool on);
extern float gpu_side_level;            // brightness of the strips, 0 = this screen has no scenery there
bool gpu_side_on();                     // strips in use, so aiming there makes sense
extern bool gpu_side_mend;                 // continue the scenery where it stops inside a strip
extern u16 wide_side[2][240][2 * WIDE_M];   // 1x strips: left, then right

// Optional high-resolution renderer; it mirrors everything the 1x rasteriser draws.
struct HiVx { float x, y, r, g, b, u, v, w = 1, iz = 0, fa = 0, fb = 0, sx = 0, sy = 0; };   // w: depth for perspective; fog = fa + fb * iz
enum : u32 { HI_TI = 1 << 22, HI_TEX = 1 << 23, HI_RAW = 1 << 24, HI_SEMI = 1 << 25, HI_ABR = 26, HI_DIRECT = 1 << 28, HI_BLANK = 1 << 29 };
struct GpuSink {
    virtual void clip(int x0, int y0, int x1, int y1) = 0;
    virtual void tris(const HiVx *v, int n, u32 m0, u32 m1, u32 m2) = 0;   // n is 3 or 6
    virtual void side_fill(int page, int y0, int y1, u32 rgb) = 0;           // strips of one picture buffer
    virtual void strips_only(bool on) = 0;
    virtual void before_write() = 0;                                       // VRAM is about to change
    virtual void after_write(int x, int y, int w, int h) = 0;
};
extern GpuSink *gpu_sink;
extern u32 gpu_at;                      // where in RAM the command being drawn comes from
extern struct Extra hi_extra;           // see scene.h: about the polygon that goes to the renderer now

// ---- sound link (K056800) ----
u8 snd_host_r(int r);
void snd_host_w(int r, u8 v);
void snd_reset_line(bool run);
u8 pcm_r(u32 a); void pcm_w(u32 a, u8 v);
void snd_run(u32 main_cycles);
