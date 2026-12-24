// Sound board: 68000, K056800 mailbox, two K054539 PCM chips.
// and the TMS57002 effects DSP, which adds echo and reverb to the PCM output.
#include "gq.h"
#include "sound.h"
#include "tms57002.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
extern "C" {
#include "m68k.h"
}
u8 snd_rom[0x80000], pcm_rom[0x400000];                    // PCM RAM starts at 0x80000
static u8 sram[0x10000], h2s[4], s2h[2], ctrl_; static bool run_, ien, ipend, intck; static bool inited;
std::vector<s16> audio_out;

struct K054539 {
    u8 reg[0x280] = {}, latch[8][3] = {}; u8 rv[0x8000] = {}; int rpos = 0; u32 ptr = 0, bank = 0;
    struct { u32 pos; int frac, val, pval; } c[8] = {}; double tper = 0, tacc = 0; int tstate = 0;
    double vol[256], pan[15];
    K054539() { for (int i = 0; i < 256; i++) vol[i] = pow(10., (-36. * i / 64) / 20) / 4; for (int i = 0; i < 15; i++) pan[i] = sqrt(i / 14.); }
    static u8 rb(u32 a) { return pcm_rom[a & 0x3fffff]; }
    void write(u32 o, u8 d) {
        if (o >= 0x280) return; bool lat = reg[0x22f] & 1;
        if (lat && o < 0x100 && (o & 31) >= 12 && (o & 31) <= 14) { latch[o >> 5][(o & 31) - 12] = d; return; }
        switch (o) {
        case 0x214: for (int i = 0; i < 8; i++) if (d >> i & 1) { if (lat) memcpy(reg + i * 32 + 12, latch[i], 3); if (!(reg[0x22f] & 0x80)) reg[0x22c] |= 1 << i; } break;
        case 0x215: if (!(reg[0x22f] & 0x80)) reg[0x22c] &= ~d; break;
        case 0x227: tper = 48000. / ((38 + d) * (48000. / 14400.)) / 2; tacc = 0; tstate = 0; break;
        case 0x22d: if (bank == 0x80) rv[(ptr & 0x3fff) | (ptr & 0x10000) >> 2] = d; ptr = (ptr + 1) & 0x1ffff; break;
        case 0x22e: bank = d; ptr = 0; break;
        case 0x22f: if (!(d & 0x20)) tstate = 0; break; case 0x22c: return; }
        reg[o] = d;
    }
    u8 read(u32 o) {
        if (o == 0x22d) { if (!(reg[0x22f] & 0x10)) return 0; u8 v = bank == 0x80 ? rv[(ptr & 0x3fff) | (ptr & 0x10000) >> 2] : rb(0x20000 * bank + ptr); ptr = (ptr + 1) & 0x1ffff; return v; }
        return o < 0x280 ? reg[o] : 0;
    }
    bool tick() {                                          // timer edge at 48 kHz resolution
        if (!(reg[0x22f] & 0x20) || tper <= 0) return false; tacc += 1; if (tacc < tper) return false; tacc -= tper; tstate ^= 1; return true; }
    void mix(double &L, double &R) {
        static const int dp[16] = { 0, 256, 512, 1024, 2048, 4096, 8192, 16384, 0, -16384, -8192, -4096, -2048, -1024, -512, -256 };
        if (!(reg[0x22f] & 1)) return; s16 *rb16 = (s16 *)rv; double l = rb16[rpos], r = l; rb16[rpos] = 0;
        for (int i = 0; i < 8; i++) { if (!(reg[0x22c] >> i & 1)) continue; u8 *a = reg + 32 * i, *b = reg + 0x200 + 2 * i;
            int delta = a[0] | a[1] << 8 | a[2] << 16, v = a[3], bv = std::min(255, v + a[4]), p = a[5];
            p = p >= 0x81 && p <= 0x8f ? p - 0x81 : p >= 0x11 && p <= 0x1f ? p - 0x11 : 7;
            u32 pos = a[12] | a[13] << 8 | a[14] << 16, loop = a[8] | a[9] << 8 | a[10] << 16; int fd = -0x10000, pd = 1; auto &q = c[i]; bool stop = false;
            if (b[0] & 0x20) { delta = -delta; fd = 0x10000; pd = -1; }
            if (pos != q.pos) q = { pos, 0, 0, 0 }; int fr = q.frac, val = q.val;
            auto off = [&] { stop = true; if (!(reg[0x22f] & 0x80)) reg[0x22c] &= ~(1 << i); val = 0; };
            switch (b[0] & 12) {
            case 0: case 4: { bool w = b[0] & 4; int st = w ? pd * 2 : pd; auto g = [&] { return (int)(s16)(w ? rb(pos) | rb(pos + 1) << 8 : rb(pos) << 8); };
                fr += delta; while ((fr & ~0xffff) && !stop) { fr += fd; pos += st; val = g(); if (val == -32768 && (b[1] & 1)) { pos = loop; val = g(); } if (val == -32768) off(); } break; }
            case 8: { pos <<= 1; fr <<= 1; if (fr & 0x10000) { fr &= 0xffff; pos |= 1; } fr += delta;
                while ((fr & ~0xffff) && !stop) { fr += fd; pos += pd; int pv = val, n = rb(pos >> 1); if (n == 0x88 && (b[1] & 1)) { pos = loop << 1; n = rb(pos >> 1); } if (n == 0x88) { off(); break; }
                    n = pos & 1 ? n >> 4 : n & 15; val = std::max(-32768, std::min(32767, pv + dp[n])); }
                fr >>= 1; if (pos & 1) fr |= 0x8000; pos >>= 1; break; } }
            l += val * std::min(1.8, vol[v] * pan[p]); r += val * std::min(1.8, vol[v] * pan[14 - p]);
            rb16[(((a[6] | a[7] << 8) >> 3) + rpos) & 0x1fff] += (s16)(val * vol[bv] / 2);
            q = { pos, fr, val, 0 }; if (!(reg[0x22f] & 0x80)) { a[12] = pos; a[13] = pos >> 8; a[14] = pos >> 16; } }
        rpos = (rpos + 1) & 0x1fff; L += l; R += r;
    }
};
static K054539 k1, k2;
static bool irq2;
static tms57002_device dsp; static bool dsp_run; int snd_reverb = 1;
static void set_irq() { m68k_set_irq(irq2 ? 2 : ipend ? 1 : 0); }

u8 snd_host_r(int r) { return r < 2 ? s2h[r] : 0; }
void snd_host_w(int r, u8 v) { if (r < 4) h2s[r] = v; else if (r == 7 && ien) { ipend = true; if (inited) set_irq(); } }
void snd_reset_line(bool on) {
    if (!inited) { m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68000); dsp.start(); inited = true; }
    if (on && !run_) { ien = ipend = irq2 = false; ctrl_ = 0; dsp_run = false; m68k_pulse_reset(); set_irq(); } run_ = on;
}
u8 pcm_r(u32 a) { return pcm_rom[(0x80000 + a) & 0x3fffff]; }
void pcm_w(u32 a, u8 v) { pcm_rom[(0x80000 + a) & 0x3fffff] = v; }

extern "C" unsigned m68k_read_memory_8(unsigned a) {
    a &= 0xffffff; if (a < 0x80000) return snd_rom[a]; if (a >= 0x100000 && a < 0x110000) return sram[a & 0xffff];
    if (a >= 0x200000 && a < 0x200500) return (a & 1 ? k2 : k1).read(a >> 1 & 0x3ff);
    if (a >= 0x400000 && a < 0x400020) { int r = a >> 1 & 7; return a & 1 ? (r < 4 ? h2s[r] : 0) : 0xff; }
    if (a == 0x300001) return dsp.data_r();
    if (a == 0x500001) return (dsp.dready_r() ? 4 : 0) | (dsp.pc0_r() ? 2 : 0) | (dsp.empty_r() ? 1 : 0); return 0;
}
extern "C" unsigned m68k_read_memory_16(unsigned a) { return m68k_read_memory_8(a) << 8 | m68k_read_memory_8(a + 1); }
extern "C" unsigned m68k_read_memory_32(unsigned a) { return m68k_read_memory_16(a) << 16 | m68k_read_memory_16(a + 2); }
extern "C" void m68k_write_memory_8(unsigned a, unsigned v) {
    a &= 0xffffff; if (a >= 0x100000 && a < 0x110000) sram[a & 0xffff] = v;
    else if (a >= 0x200000 && a < 0x200500) (a & 1 ? k2 : k1).write(a >> 1 & 0x3ff, v);
    else if (a >= 0x400000 && a < 0x400020 && (a & 1)) { int r = a >> 1 & 7; if (r < 2) s2h[r] = v; else if (r == 4) { ien = v & 1; if (!ien) ipend = false; set_irq(); } }
    else if (a == 0x300001) dsp.data_w(v);
    else if (a == 0x500001) { if (!(v & 1)) { irq2 = false; set_irq(); }
        dsp.pload_w(v & 4); dsp.cload_w(v & 8); if ((v & 16) && !dsp_run) dsp.device_reset(); dsp_run = v & 16; ctrl_ = v; }
}
extern "C" void m68k_write_memory_16(unsigned a, unsigned v) { m68k_write_memory_8(a, v >> 8 & 255); m68k_write_memory_8(a + 1, v & 255); }
extern "C" void m68k_write_memory_32(unsigned a, unsigned v) { m68k_write_memory_16(a, v >> 16); m68k_write_memory_16(a + 2, v & 0xffff); }

void snd_run(u32 main_cycles) {
    static double smp; static int debt; smp += main_cycles * 48000. / CPU_HZ;
    while (smp >= 1) { smp -= 1;
        if (run_) { debt += 167; if (debt > 0) debt -= m68k_execute(debt); }      // 8 MHz / 48 kHz
        if (k1.tick() && k1.tstate && (ctrl_ & 1)) { irq2 = true; set_irq(); }
        double w[4], in[4] = {}; k1.mix(in[0], in[1]); k2.mix(in[2], in[3]); double l = in[0] + in[2], r = in[1] + in[3];
        // Wiring and levels as on Konami's GX board, which has the same sound section: half in, 0.3 out.
        for (double &v : in) v *= .5; dsp.set_input(in); if (ctrl_ & 0x20) dsp.sync_w(1); if (dsp_run) dsp.run(500);   // 24 MHz / 48 kHz
        dsp.get_output(w); if (snd_reverb && dsp_run) { static const double WET[4] = { 0, .3, .6, 1 }; double g = WET[snd_reverb & 3]; l += g * (w[0] + w[2]); r += g * (w[1] + w[3]); }
        auto cl = [](double v) { return (s16)std::max(-32768., std::min(32767., v)); };
        audio_out.push_back(cl(l)); audio_out.push_back(cl(r)); }
}
u32 snd_pc() { return m68k_get_reg(nullptr, M68K_REG_PC); }
bool snd_dsp_warned() { return dsp.warned(); }
