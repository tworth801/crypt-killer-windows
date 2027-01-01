// GQ420 board: interrupts, DMA, timers, SCSI disk, EEPROM, inputs.
#include "gq.h"
#include "scene.h"
#include <cstdlib>
u8 ram[RAM_SIZE], bios[0x80000];
Inputs inputs; u8 dip_switches = 0xfd;
std::string board_error; bool trace_io = false;
static u32 i_stat, i_mask, reg_latch[0x100], spu_reg[0x100];

void irq_raise(int n) { i_stat |= 1u << n; }
bool irq_pending() { return i_stat & i_mask; }

// ---- root counters ----
static struct { u32 count, mode, target; u64 last; u32 frac; } tm[3];
static void timer_sync(int n) {
    auto &t = tm[n]; u64 el = cpu.cycles - t.last; t.last = cpu.cycles;
    u32 src = t.mode >> 8 & 3, div = 1;
    if (n == 0 && (src & 1)) div = 7;                    // dot clock (approximation)
    if (n == 1 && (src & 1)) div = FRAME_CYCLES / LINES;
    if (n == 2 && (src & 2)) div = 8;
    if (n == 2 && (t.mode & 1) && ((t.mode >> 1 & 3) == 0 || (t.mode >> 1 & 3) == 3)) return;
    u64 f = t.frac + el; u32 steps = (u32)(f / div); t.frac = (u32)(f % div);
    if (!steps) return;
    u32 old = t.count; u64 now = (u64)old + steps; bool irq = false;
    if (t.target && old < t.target && now >= t.target) { t.mode |= 0x800; irq |= t.mode >> 4 & 1; }
    if (now > 0xffff) { t.mode |= 0x1000; irq |= t.mode >> 5 & 1; }
    if ((t.mode & 8) && t.target && now >= t.target) now %= (u64)t.target + 1;
    t.count = now & 0xffff;
    if (irq) irq_raise(4 + n);
}

// ---- 93C46, 16-bit organisation ----
u16 eeprom[64] = { 0x292b, 0x5256, 0x2094, 0x4155, 0x0041, 0x1414, 0x0003, 0x0101,
    0x0103, 0x0000, 0x0707, 0x0001, 0xaa00, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa, 0xaaaa };
bool eeprom_dirty;
static struct { bool clk, cs, wen, dout = true; int bits, state, addr, out; u32 sr; } ee;
static void eeprom_pins(bool di, bool cs, bool clk) {
    if (!cs) { ee.cs = false; ee.state = 0; ee.dout = true; ee.clk = clk; return; }
    if (!ee.cs) { ee.cs = true; ee.state = 0; ee.bits = 0; ee.sr = 0; ee.dout = true; }
    if (clk && !ee.clk) switch (ee.state) {
        case 0: if (di) { ee.state = 1; ee.bits = 0; ee.sr = 0; } break;   // start bit
        case 1: ee.sr = ee.sr << 1 | di;
            if (++ee.bits == 8) { int op = ee.sr >> 6; ee.addr = ee.sr & 63; ee.bits = 0; ee.sr = 0;
                if (op == 2) { ee.state = 2; ee.out = eeprom[ee.addr]; ee.dout = false; }
                else if (op == 1) ee.state = 3;
                else if (op == 3) { if (ee.wen) { eeprom[ee.addr] = 0xffff; eeprom_dirty = true; } ee.state = 5; }
                else switch (ee.addr >> 4) {
                    case 0: ee.wen = false; ee.state = 5; break;
                    case 1: ee.state = 4; break;
                    case 2: if (ee.wen) { memset(eeprom, 0xff, sizeof eeprom); eeprom_dirty = true; } ee.state = 5; break;
                    default: ee.wen = true; ee.state = 5; }
            } break;
        case 2: ee.dout = ee.out >> 15 & 1; ee.out = ee.out << 1 & 0xffff;
            if (++ee.bits == 16) { ee.bits = 0; ee.addr = (ee.addr + 1) & 63; ee.out = eeprom[ee.addr]; } break;
        case 3: case 4: ee.sr = ee.sr << 1 | di;
            if (++ee.bits == 16) { if (ee.wen) { eeprom_dirty = true;
                    if (ee.state == 3) eeprom[ee.addr] = (u16)ee.sr; else for (auto &w : eeprom) w = (u16)ee.sr; }
                ee.state = 5; ee.dout = true; } break;
    }
    ee.clk = clk;
}

// ---- SCSI: NCR53CF96 with one hard disk at id 0 ----
static FILE *disk; static u32 disk_blocks; static bool (*disk_read)(u32, u32, u8 *);
void disk_attach(u32 blocks, bool (*read)(u32, u32, u8 *)) { disk_blocks = blocks; disk_read = read; }
static bool raw_read(u32 lba, u32 n, u8 *to) { return !fseek(disk, (long)lba * 512, SEEK_SET) && fread(to, 512, n, disk) == n; }
bool disk_open(const char *p) {
    disk = fopen(p, "rb"); if (!disk) return false;
    fseek(disk, 0, SEEK_END); disk_attach((u32)(ftell(disk) / 512), raw_read); return disk_blocks > 0;
}
enum { DOUT = 0, DIN = 1, CMD = 2, STAT = 3, MOUT = 6, MIN = 7 };
static struct {
    u32 tc, tcr; u8 fifo[16]; int fn; u8 stat, intr, seq, cfg[16]; int phase; bool drq;
    std::vector<u8> data; size_t pos; u8 status; u8 sense;
    u64 irq_at; u8 irq_bits, irq_seq; int phase_next;
} sc;
static u32 dma_scsi_addr, dma_scsi_words; static bool dma_scsi_armed, dma_scsi_write;
static void dma_done(int ch);

static void sc_irq(u8 bits, u8 seq, int phase, u32 delay) {
    sc.irq_bits = bits; sc.irq_seq = seq; sc.phase_next = phase; sc.irq_at = cpu.cycles + delay;
}
static void sc_poll() {
    if (sc.irq_at && cpu.cycles >= sc.irq_at) {
        sc.irq_at = 0; sc.intr |= sc.irq_bits; sc.seq = sc.irq_seq; sc.phase = sc.phase_next;
        sc.stat |= 0x80; irq_raise(10);
    }
}
static void sc_execute(const u8 *c) {
    sc.data.clear(); sc.pos = 0; sc.status = 0; u32 lba = 0, n = 0;
    switch (c[0]) {
    case 0x00: case 0x01: case 0x0b: case 0x1b: case 0x1e: case 0x35: break;
    case 0x03: sc.data.assign(c[4] ? c[4] : 4, 0); sc.data[0] = 0x70; if (sc.data.size() > 2) sc.data[2] = sc.sense;
        if (sc.data.size() > 7) sc.data[7] = 10; sc.sense = 0; break;
    case 0x12: { static const char id[] = "TOSHIBA MK1924FBV       420 ";
        sc.data.assign(c[4], 0); u8 h[36] = { 0, 0, 2, 2, 31 }; memcpy(h + 8, id, 28);
        memcpy(sc.data.data(), h, sc.data.size() < 36 ? sc.data.size() : 36); break; }
    case 0x25: { u32 l = disk_blocks - 1; sc.data = { u8(l >> 24), u8(l >> 16), u8(l >> 8), u8(l), 0, 0, 2, 0 }; break; }
    case 0x1a: sc.data.assign(c[4], 0); break;
    case 0x08: lba = (c[1] & 31) << 16 | c[2] << 8 | c[3]; n = c[4] ? c[4] : 256; break;
    case 0x28: lba = (u32)c[2] << 24 | c[3] << 16 | c[4] << 8 | c[5]; n = c[7] << 8 | c[8]; break;
    default: fprintf(stderr, "scsi: unsupported command %02x\n", c[0]); sc.status = 2; sc.sense = 5; }
    if (n) {
        if ((u64)lba + n > disk_blocks) { sc.status = 2; sc.sense = 5; }
        else { sc.data.resize(n * 512); 
            if (!disk_read(lba, n, sc.data.data())) board_error = "disk read failed"; }
        if (trace_io) fprintf(stderr, "scsi: read lba %u count %u\n", lba, n);
    } else if (trace_io) fprintf(stderr, "scsi: command %02x\n", c[0]);
}
static void sc_transfer() {                                // DMA data-in, when both sides are ready
    if (!sc.drq || !dma_scsi_armed) return;
    u32 n = dma_scsi_words * 4; if (n > sc.tc) n = sc.tc;
    u32 left = (u32)(sc.data.size() - sc.pos); if (n > left) n = left;
    if (!dma_scsi_write) for (u32 i = 0; i < n; i++) ram[(dma_scsi_addr + i) & (RAM_SIZE - 1)] = sc.data[sc.pos + i];
    sc.pos += n; sc.tc -= n; dma_scsi_addr += n; dma_scsi_words -= n / 4;
    if (!dma_scsi_words || sc.tc == 0) dma_scsi_armed = false;
    if (sc.tc == 0 || sc.pos >= sc.data.size()) {
        sc.drq = false; if (sc.tc == 0) sc.stat |= 0x10;
        sc_irq(0x10, sc.seq, sc.pos >= sc.data.size() ? STAT : DIN, 2000 + n * 4);
    }
}
static void sc_push(u8 v) { if (sc.fn < 16) sc.fifo[sc.fn++] = v; }
static u8 sc_pop() { if (!sc.fn) return 0; u8 v = sc.fifo[0]; memmove(sc.fifo, sc.fifo + 1, --sc.fn); return v; }
static void sc_command(u8 c) {
    bool dma = c & 0x80;
    if (dma) { sc.tc = sc.tcr ? sc.tcr : 0x10000; sc.stat &= ~0x10; }
    switch (c & 0x7f) {
    case 0x00: break;
    case 0x01: sc.fn = 0; break;
    case 0x02: sc.fn = 0; sc.stat = sc.intr = sc.seq = 0; sc.drq = false; sc.irq_at = 0; sc.phase = 0; break;
    case 0x03: sc.phase = 0; sc.drq = false; if (!(sc.cfg[8] & 0x40)) sc_irq(0x80, 0, 0, 3000); break;
    case 0x41: case 0x42: case 0x43: case 0x46: {
        u8 id = sc.cfg[4] & 7;
        if (id != 0) { sc.fn = 0; sc_irq(0x20, 0, 0, 100000); break; }   // selection timeout
        if ((c & 0x7f) != 0x41) sc_pop();                  // identify message
        u8 cdb[12] = {}; for (int i = 0; i < 12 && sc.fn; i++) cdb[i] = sc_pop();
        sc_execute(cdb); sc_irq(0x18, 4, sc.data.empty() ? STAT : DIN, 4000); break; }
    case 0x44: case 0x45: break;
    case 0x10:
        if (sc.phase == DIN) {
            if (dma) { sc.drq = true; sc_transfer(); }
            else { if (sc.pos < sc.data.size()) sc_push(sc.data[sc.pos++]); sc_irq(0x10, sc.seq, sc.pos >= sc.data.size() ? STAT : DIN, 60); }
        } else if (sc.phase == STAT) { sc_push(sc.status); sc_irq(0x10, sc.seq, MIN, 60); }
        else if (sc.phase == MIN) { sc_push(0); sc_irq(0x08, sc.seq, MIN, 60); }
        else sc_irq(0x20, sc.seq, 0, 60);
        break;
    case 0x11: sc_push(sc.status); sc_push(0); sc_irq(0x08, sc.seq, MIN, 300); break;
    case 0x12: sc_irq(0x20, 0, 0, 300); break;
    case 0x1a: case 0x1b: break;
    default: fprintf(stderr, "scsi: chip command %02x\n", c); sc_irq(0x40, sc.seq, sc.phase, 60);
    }
}
static u8 sc_read(int r) {
    sc_poll();
    switch (r) {
    case 0: return sc.tc; case 1: return sc.tc >> 8; case 14: return sc.tc >> 16;
    case 2: return sc_pop(); case 3: return 0;
    case 4: return (sc.stat & 0xf8) | sc.phase;
    case 5: { u8 v = sc.intr; if (sc.stat & 0x80) { sc.intr = 0; sc.stat &= 0x10; } return v; }
    case 6: return sc.seq; case 7: return sc.fn | sc.seq << 5;
    default: return sc.cfg[r]; }
}
static void sc_write(int r, u8 v) {
    switch (r) {
    case 0: sc.tcr = (sc.tcr & ~0xff) | v; break;
    case 1: sc.tcr = (sc.tcr & ~0xff00) | v << 8; break;
    case 14: sc.tcr = (sc.tcr & 0xffff) | v << 16; break;
    case 2: sc_push(v); break;
    case 3: sc_command(v); break;
    default: sc.cfg[r] = v; }
}

// ---- DMA ----
static struct { u32 base, block, ctrl; u64 done_at; } ch[7]; static u32 dpcr, dicr;
static void dicr_update() {
    bool on = (dicr & 0x800000) && (dicr >> 24 & 0x7f & dicr >> 16);
    if (on && !(dicr & 0x80000000)) irq_raise(3);
    dicr = (dicr & 0x7fffffff) | (on ? 0x80000000 : 0);
}
static void dma_done(int n) {
    ch[n].done_at = 0; ch[n].ctrl &= ~0x11000000;
    if (dicr & 1u << (16 + n)) dicr |= 1u << (24 + n);
    dicr_update();
}
static u32 rw(u32 a) { u32 v; memcpy(&v, ram + (a & (RAM_SIZE - 4)), 4); return v; }
static void ww(u32 a, u32 v) { memcpy(ram + (a & (RAM_SIZE - 4)), &v, 4); }
static void dma_start(int n) {
    auto &c = ch[n]; if (!(c.ctrl & 0x01000000) || !(dpcr & 8u << (n * 4))) return;
    u32 sync = c.ctrl >> 9 & 3, words = c.block & 0xffff, delay = 100; if (!words) words = 0x10000;
    if (sync == 1) words *= (c.block >> 16) ? c.block >> 16 : 0x10000;
    s32 step = c.ctrl & 2 ? -4 : 4; u32 a = c.base & 0xffffff;
    if (n == 2 && sync == 2) {
        int guard = 0; scene_scan(a);
        while (guard++ < 0x40000) { u32 h = rw(a); u32 k = h >> 24; gpu_at = a; if (!k) scene_slot(a & 0xffffff);
            bool extra = k && extra_flag[(a & (RAM_SIZE - 1)) >> 2]; gpu_strips_only(extra);   // scenery added for widescreen
            for (u32 i = 1; i <= k; i++) { u32 q = ((a + i * 4) & (RAM_SIZE - 1)) >> 2; gpu_gp0(rw(a + i * 4), &exact[q], exact_kind[q]); }
            if (!extra) delay += k + 1; a = h & 0xffffff; if (a & 0x800000) break; }
        gpu_strips_only(false);
        c.base = 0xffffff;
    } else if (n == 2) { for (u32 i = 0; i < words; i++, a += step) if (c.ctrl & 1) gpu_gp0(rw(a)); else ww(a, gpu_read()); delay += words; }
    else if (n == 6) { for (u32 i = 0; i < words; i++, a -= 4) ww(a, i == words - 1 ? 0xffffff : (a - 4) & 0xffffff); delay += words; }
    else if (n == 5) { dma_scsi_addr = a; dma_scsi_words = words; dma_scsi_write = c.ctrl & 1; dma_scsi_armed = true; sc_transfer(); }
    else if (trace_io) fprintf(stderr, "dma %d ctrl %08x words %x\n", n, c.ctrl, words);
    c.done_at = cpu.cycles + delay;
}
static void dma_poll() { for (int i = 0; i < 7; i++) if (ch[i].done_at && cpu.cycles >= ch[i].done_at) dma_done(i); }

// ---- inputs ----
static u32 in_player(int p) {
    u32 v = 0xff;
    if (inputs.coin[p]) v &= ~1; if (inputs.start[p]) v &= ~2; if (inputs.trigger[p]) v &= ~8;
    if (inputs.reload[p]) v &= ~0x10; if (inputs.service[p]) v &= ~0x20;
    return v;
}
static u32 io32(u32 p) {                                   // aligned board ports
    switch (p & ~3u) {
    case 0x1f200000: return inputs.gun_x[0]; case 0x1f208000: return inputs.gun_y[0];
    case 0x1f210000: return inputs.gun_x[1]; case 0x1f218000: return inputs.gun_y[1];
    case 0x1f220000: return inputs.gun_x[2]; case 0x1f228000: return inputs.gun_y[2];
    case 0x1f230000: return 0xff00ff00 | in_player(0) | in_player(1) << 16;
    case 0x1f230004: return 0xff00ff00 | in_player(2) | (inputs.test ? 0xdf : 0xff) << 16;
    case 0x1f238000: return 0xfffeff00 | dip_switches | (ee.dout ? 0x10000 : 0);
    }
    return ~0u;
}
u32 io_read(u32 p, int size) {
    if (p < 0x1f800000) {
        if (p >= 0x1f000000 && p < 0x1f000020) return sc_read(p >> 1 & 15);
        if (p >= 0x1f100000 && p < 0x1f100020) { u32 v = snd_host_r(p >> 1 & 7); if (size == 4) v |= snd_host_r((p >> 1 & 7) + 1) << 16; return v; }
        if (p >= 0x1f300000 && p < 0x1f600000) { u32 i = (p - 0x1f300000) >> 1; if (size == 4) return pcm_r(i) | pcm_r(i + 1) << 16; return p & 1 ? 0 : pcm_r(i); }
        if (p >= 0x1f680000 && p < 0x1f680020) return p & 2 ? 0x05 : 0;
        if (p >= 0x1f200000 && p < 0x1f240000) { u32 v = io32(p) >> (p & 3) * 8; return size == 4 ? v : v & (size == 2 ? 0xffff : 0xff); }
        return size == 4 ? ~0u : size == 2 ? 0xffff : 0xff;
    }
    u32 sh = (p & 3) * 8, m = size == 4 ? ~0u : (1u << size * 8) - 1, v = 0, q = p & ~3u;
    if (q == 0x1f801070) { sc_poll(); dma_poll(); v = i_stat; }
    else if (q == 0x1f801074) v = i_mask;
    else if (q >= 0x1f801080 && q < 0x1f8010f0) { dma_poll(); auto &c = ch[(q >> 4 & 15) - 8]; v = (q & 15) == 0 ? c.base : (q & 15) == 4 ? c.block : c.ctrl; }
    else if (q == 0x1f8010f0) v = dpcr;
    else if (q == 0x1f8010f4) { dma_poll(); v = dicr; }
    else if (q >= 0x1f801100 && q < 0x1f801130) { int n = q >> 4 & 3; timer_sync(n);
        if ((q & 15) == 0) v = tm[n].count; else if ((q & 15) == 4) { v = tm[n].mode; tm[n].mode &= ~0x1800; } else v = tm[n].target; }
    else if (q == 0x1f801810) v = gpu_read();
    else if (q == 0x1f801814) v = gpu_status();
    else if (q == 0x1f801824) v = 0x80040000;                // MDEC idle
    else if (q == 0x1f801040) v = 0xff;                       // serial port: nothing connected
    else if (q == 0x1f801044) v = 7;
    else if (q >= 0x1f801c00 && q < 0x1f802000) { v = spu_reg[(q & 0x3ff) >> 2]; if (q == 0x1f801dac) v &= 0xffff; }
    else if (q < 0x1f801400) v = reg_latch[(q & 0x3ff) >> 2];
    return v >> sh & m;
}
void io_write(u32 p, u32 v, int size) {
    if (p < 0x1f800000) {
        if (p >= 0x1f000000 && p < 0x1f000020) sc_write(p >> 1 & 15, (u8)v);
        else if (p >= 0x1f100000 && p < 0x1f100020) { snd_host_w(p >> 1 & 7, (u8)v); if (size == 4) snd_host_w((p >> 1 & 7) + 1, (u8)(v >> 16)); }
        else if (p == 0x1f180000) { eeprom_pins(v & 1, v & 2, v & 4); snd_reset_line(v & 0x40); }
        else if (p >= 0x1f300000 && p < 0x1f600000) { u32 i = (p - 0x1f300000) >> 1; if (!(p & 1)) pcm_w(i, (u8)v); if (size == 4) pcm_w(i + 1, (u8)(v >> 16)); }
        return;
    }
    u32 q = p & ~3u, sh = (p & 3) * 8, x = v << sh;
    if (q == 0x1f801070) i_stat &= size == 4 ? v : x | ~(((1u << size * 8) - 1) << sh);
    else if (q == 0x1f801074) { if (p == q) i_mask = v; }
    else if (q >= 0x1f801080 && q < 0x1f8010f0) { int n = (q >> 4 & 15) - 8; auto &c = ch[n];
        if ((q & 15) == 0) c.base = v; else if ((q & 15) == 4) c.block = v; else { c.ctrl = v; dma_start(n); } }
    else if (q == 0x1f8010f0) dpcr = v;
    else if (q == 0x1f8010f4) { u32 keep = dicr & 0x7f000000 & ~x; dicr = (dicr & 0x80000000) | keep | (x & 0xff803f); dicr_update(); }
    else if (q >= 0x1f801100 && q < 0x1f801130) { int n = q >> 4 & 3; timer_sync(n);
        if ((q & 15) == 0) tm[n].count = v & 0xffff; else if ((q & 15) == 4) { tm[n].mode = v & 0x3ff; tm[n].count = 0; tm[n].frac = 0; } else tm[n].target = v & 0xffff; }
    else if (q == 0x1f801810) gpu_gp0(v);
    else if (q == 0x1f801814) gpu_gp1(v);
    else if (q >= 0x1f801c00 && q < 0x1f802000) { u32 &l = spu_reg[(q & 0x3ff) >> 2]; u32 m = size == 4 ? ~0u : ((1u << size * 8) - 1) << sh; l = (l & ~m) | (x & m); }
    else if (q < 0x1f801400) reg_latch[(q & 0x3ff) >> 2] = v;
}

void board_reset() {
    memset(ram, 0, sizeof ram); i_stat = i_mask = dpcr = dicr = 0;
    memset(ch, 0, sizeof ch); memset(tm, 0, sizeof tm); sc = {}; dma_scsi_armed = false;
    cpu_reset(); gpu_reset(); snd_reset_line(false);
    for (int i = 0; i < 3; i++) { inputs.gun_x[i] = 0x11d; inputs.gun_y[i] = 0x78; }
}
// The game treats a gun position left of the picture as "not aimed at the screen". In widescreen that limit moves
// along with the strip (three copies of the same comparison; anything else at these addresses is left alone).
static void patch_gun_limit() {
    constexpr u32 normal = 0x2c42007d, wide = normal - WIDE_M;
    for (u32 a : { 0x86d68u, 0x87014u, 0x9d630u }) { u32 v; memcpy(&v, ram + a, 4); if (v != normal && v != wide) continue; v = gpu_wide ? wide : normal; memcpy(ram + a, &v, 4); }
}
void board_frame() {
    patch_gun_limit(); extra_hook = gpu_wide ? 0x80051ea0 : 0;
    static u64 frame_start; frame_start = cpu.cycles;
    const u32 slices = LINES * 4;
    for (u32 i = 0; i < slices; i++) {
        cpu_run(frame_start + (u64)FRAME_CYCLES * (i + 1) / slices);
        for (int n = 0; n < 3; n++) timer_sync(n);
        sc_poll(); dma_poll();
        if (i == 240 * 4) { gpu_vblank(); irq_raise(0); }
        if ((i & 3) == 3) snd_run(FRAME_CYCLES / LINES);
    }
}
