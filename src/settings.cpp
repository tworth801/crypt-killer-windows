#include "settings.h"
#ifdef _WIN32
#define EOPEN(p, m) _wfopen(p, L##m)
#else
#define EOPEN(p, m) fopen(p, m)
#endif
static u16 factory[64]; static bool have_factory;
static u16 checksum(const u16 *w) { u16 s = 0; for (int i = 2; i < 64; i++) s += w[i]; return s; }
static bool valid(const u16 *w) { u16 s = checksum(w); return w[0] == s && w[1] == (u16)(s * 2); }
static void remember() { if (!have_factory) { memcpy(factory, eeprom, sizeof factory); have_factory = true; } }
int setting_get(int b) { return eeprom[b / 2] >> (b & 1) * 8 & 0xff; }
void setting_set(int b, int v) {
    remember(); int sh = (b & 1) * 8; u16 &w = eeprom[b / 2];
    w = (w & ~(0xff << sh)) | (v & 0xff) << sh;
    eeprom[0] = checksum(eeprom); eeprom[1] = eeprom[0] * 2; eeprom_dirty = true;
}
void eeprom_defaults() { remember(); memcpy(eeprom, factory, sizeof factory); eeprom_dirty = true; }
bool eeprom_load(const EPATH *p) {
    remember(); u16 w[64]; FILE *f = EOPEN(p, "rb"); if (!f) return false;
    bool ok = fread(w, 2, 64, f) == 64; fclose(f); if (!ok || !valid(w)) return false;
    memcpy(eeprom, w, sizeof w); return true;
}
bool eeprom_save(const EPATH *p) { FILE *f = EOPEN(p, "wb"); if (!f) return false; bool ok = fwrite(eeprom, 2, 64, f) == 64; return fclose(f) == 0 && ok; }
// Where the game keeps the working copy of each setting (from its own load routine at 0x800428b0).
bool setting_apply_live(int b, int v) {
    static const struct { int byte; u32 at; } T[] = { { 12, 0x237c85 }, { 16, 0x2379a4 }, { 17, 0x237c8a }, { 18, 0x218a11 }, { 19, 0x237c68 }, { 23, 0x2018fc } };
    const u32 mirror = 0x237e44; bool live = !memcmp(ram + mirror, eeprom, sizeof eeprom);
    setting_set(b, v); if (!live) return false;
    memcpy(ram + mirror, eeprom, sizeof eeprom);
    for (auto &t : T) if (t.byte == b) { ram[t.at] = (u8)v; return true; }
    return false;
}
