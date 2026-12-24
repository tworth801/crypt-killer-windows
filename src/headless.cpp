// Test runner: boots the board without a window, dumps frames as PPM.
#include "gq.h"
#include "sound.h"
#include "settings.h"
#include <cstdlib>
static bool load(const std::string &p, u8 *d, size_t n) { FILE *f = fopen(p.c_str(), "rb"); if (!f) return false; size_t k = fread(d, 1, n, f); fclose(f); return k == n; }
static void shot(const std::string &p) {
    Display d = gpu_display(); FILE *f = fopen(p.c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", d.w, d.h);
    for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) { u16 v = d.on ? vram[((d.y + y) & 1023) << 10 | ((d.x + x) & 1023)] : 0; u8 c[3] = { u8((v & 31) << 3), u8((v >> 5 & 31) << 3), u8((v >> 10 & 31) << 3) }; fwrite(c, 1, 3, f); }
    fclose(f);
}
static void shot_wide(const std::string &p) {              // picture plus strips
    Display d = gpu_display(); FILE *f = fopen(p.c_str(), "wb"); constexpr int W = 320 + 2 * WIDE_M; fprintf(f, "P6 %d 240 255\n", W); bool ok = d.w == 320 && d.y == 0 && d.x % 320 == 0 && d.x < 640;
    for (int y = 0; y < 240; y++) for (int x = 0; x < W; x++) { int q = x - WIDE_M; bool in = q >= 0 && q < 320; u16 v = in ? vram[(d.y + y) << 10 | (d.x + q)] : ok ? wide_side[d.x / 320][y][q < 0 ? x : x - 320] : 0; float k = in ? 8 : 8 * gpu_side_level;
        u8 c[3] = { u8((v & 31) * k), u8((v >> 5 & 31) * k), u8((v >> 10 & 31) * k) }; fwrite(c, 1, 3, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: headless <romdir> <disk.raw> <outdir> <frames> [every] [trace]\n"); return 2; }
    std::string r = argv[1], o = argv[3]; int n = atoi(argv[4]), ev = argc > 5 ? atoi(argv[5]) : 60; trace_io = argc > 6;
    if (!load(r + "/420b03.27p", bios, 0x80000) || !load(r + "/420a01.2g", snd_rom, 0x80000) || !load(r + "/420a02.3m", pcm_rom, 0x80000)) { fprintf(stderr, "ROM files missing\n"); return 1; }
    for (int i = 0; i < 0x80000; i += 2) std::swap(snd_rom[i], snd_rom[i + 1]);   // word-swapped dump
    if (!disk_open(argv[2])) { fprintf(stderr, "disk missing\n"); return 1; }
    // GQ_EE="18=1,12=5" sets EEPROM bytes; GQ_KEYS="4000 test 10,4100 trigger1 5" presses inputs.
    if (const char *e = getenv("GQ_EE")) for (int b, v, k; sscanf(e, "%d=%d%n", &b, &v, &k) == 2;) { setting_set(b, v); e += k; if (*e == ',') e++; }
    struct Key { int at; char name[16]; int len; }; std::vector<Key> keys;
    if (const char *e = getenv("GQ_KEYS")) { Key q; int k; while (sscanf(e, "%d %15s %d%n", &q.at, q.name, &q.len, &k) == 3) { keys.push_back(q); e += k; if (*e == ',') e++; } }
    if (const char *e = getenv("GQ_DIP")) dip_switches = (u8)strtol(e, nullptr, 16);
    gpu_set_wide(getenv("GQ_WIDE") != nullptr); snd_reverb = getenv("GQ_DRY") ? 0 : getenv("GQ_WET") ? atoi(getenv("GQ_WET")) : 1;
    board_reset(); int lastw = 0;
    for (int i = 1; i <= n; i++) {
        for (auto &k : keys) { bool on = i >= k.at && i < k.at + k.len; if (!on && i != k.at + k.len) continue; std::string m = k.name; int p = isdigit(m.back()) ? m.back() - '1' : 0; if (isdigit(m.back())) m.pop_back();
            if (m == "test") inputs.test = on; if (m == "trigger") inputs.trigger[p] = on; if (m == "reload") inputs.reload[p] = on; if (m == "start") inputs.start[p] = on; if (m == "coin") inputs.coin[p] = on; if (m == "service") inputs.service[p] = on;
            if (m == "x" && i == k.at) inputs.gun_x[p] = k.len; if (m == "y" && i == k.at) inputs.gun_y[p] = k.len; }
        board_frame(); if (int w = gpu_display().w; w != lastw) { printf("width %d at frame %d\n", w, i); lastw = w; }
        if (i % ev == 0) { Display d = gpu_display(); char b[64]; snprintf(b, sizeof b, "/f%05d.ppm", i); if (gpu_wide) shot_wide(o + b); else shot(o + b);
            printf("frame %d pc %08x sr %08x snd %06x prims %llu disp %d,%d %dx%d on %d\n", i, cpu.pc, cpu.sr, snd_pc(), (unsigned long long)gpu_prims, d.x, d.y, d.w, d.h, d.on); } }
    if (FILE *f = fopen((o + "/audio.s16").c_str(), "wb")) { fwrite(audio_out.data(), 2, audio_out.size(), f); fclose(f); }
    if (FILE *f = fopen((o + "/ram.bin").c_str(), "wb")) { fwrite(ram, 1, RAM_SIZE, f); fclose(f); }
    if (FILE *f = fopen((o + "/vram.bin").c_str(), "wb")) { fwrite(vram, 2, 1 << 20, f); fclose(f); }
    printf("dsp unknown instruction: %d\n", snd_dsp_warned());
    for (int i = 0; i < 32; i++) printf("r%d=%08x%c", i, cpu.r[i], i % 8 == 7 ? '\n' : ' ');
    printf("stat %08x mask %08x epc %08x cause %08x\n", io_read(0x1f801070, 4), io_read(0x1f801074, 4), cpu.epc, cpu.cause);
}
