// R3000A interpreter: reference core and fallback for recompiled code.
#include "gq.h"
Cpu cpu;
static u8 scratch[1024];
// Widescreen: some levels have no scenery just outside the original picture. When the game has drawn a scenery tile
// (it then arrives at extra_hook), the same routine draws it again one square further. Everything the repeat writes is
// marked, so the video chip shows those polygons in the widescreen strips only; processor state and time are put back.
u32 extra_hook; u8 extra_flag[RAM_SIZE / 4]; static bool extra_busy;
static void extra_tiles(u32 obj);

static inline u32 rd(u32 a, int size) {
    u32 p = a & 0x1fffffff;
    if (p < 0x00800000) { p &= RAM_SIZE - 1;
        if (size == 4) { u32 v; memcpy(&v, ram + p, 4); return v; }
        if (size == 2) { u16 v; memcpy(&v, ram + p, 2); return v; }
        return ram[p]; }
    if (p >= 0x1fc00000) { p &= 0x7ffff; u32 v = 0; memcpy(&v, bios + p, size); return v; }
    if ((p & 0xfffffc00) == 0x1f800000) { u32 v = 0; memcpy(&v, scratch + (p & 0x3ff), size); return v; }
    if (a >= 0xfffe0000) return 0;
    return io_read(p, size);
}
static inline void wr(u32 a, u32 v, int size) {
    if (cpu.sr & 0x10000) return;                      // isolated cache
    u32 p = a & 0x1fffffff;
    if (p < 0x00800000) { p &= RAM_SIZE - 1; memcpy(ram + p, &v, size); if (extra_hook) extra_flag[p >> 2] = extra_busy; exact_kind[p >> 2] = 0; return; }
    if ((p & 0xfffffc00) == 0x1f800000) { memcpy(scratch + (p & 0x3ff), &v, size); return; }
    if (p >= 0x1fc00000 || a >= 0xfffe0000) return;
    io_write(p, v, size);
}
static u32 cur, cur_ds;
static void exception(int code) {
    cpu.epc = cur_ds ? cur - 4 : cur;
    cpu.cause = (cpu.cause & 0x300) | (cur_ds ? 0x80000000 : 0) | code << 2 | (irq_pending() ? 0x400 : 0);
    cpu.sr = (cpu.sr & ~0x3f) | (cpu.sr << 2 & 0x3c);
    cpu.pc = cpu.sr & 0x400000 ? 0xbfc00180 : 0x80000080;
    cpu.npc = cpu.pc + 4; cpu.next_ds = false;
}
void cpu_reset() {
    memset(&cpu, 0, sizeof cpu); memset(scratch, 0, sizeof scratch);
    cpu.pc = 0xbfc00000; cpu.npc = cpu.pc + 4; cpu.sr = 0x400000;
    gte_reset();
}
void cpu_run(u64 until) {
    u32 *r = cpu.r;
    while (cpu.cycles < until) {
        cur = cpu.pc; cur_ds = cpu.next_ds;
        if (cur == extra_hook && cur && !extra_busy) { extra_tiles(r[17]); cur = cpu.pc; cur_ds = cpu.next_ds; }
        if (cur & 3) { cpu.badv = cur; exception(4); continue; }
        u32 op = rd(cur, 4);
        if ((cpu.sr & 0x401) == 0x401 && irq_pending() && (op & 0xfe000000) != 0x4a000000) {
            r[cpu.ld_reg] = cpu.ld_val; r[0] = 0; cpu.ld_reg = 0; cpu.ld_val = 0;
            exception(0); continue;
        }
        if (trace_io && ((cur & 0x1fffffff) == 0xa0 || (cur & 0x1fffffff) == 0xb0) && (r[9] == 0x3c || r[9] == 0x3d)) fputc(r[4], stderr);  // kernel putchar
        cpu.cycles += 2;
        cpu.pc = cpu.npc; cpu.npc += 4; cpu.next_ds = false;
        u32 lr = cpu.ld_reg, lv = cpu.ld_val; cpu.ld_reg = 0; cpu.ld_val = 0;
        const int rs = op >> 21 & 31, rt = op >> 16 & 31, rdn = op >> 11 & 31, sh = op >> 6 & 31;
        const u32 S = r[rs], T = r[rt]; const u32 imm = op & 0xffff, simm = (s32)(s16)op;
        int wreg = 0; u32 wval = 0;                    // written after the pending load
        #define W(n, v) (wreg = (n), wval = (v))
        #define BR(c) do { cpu.next_ds = true; if (c) cpu.npc = cur + 4 + (simm << 2); } while (0)
        #define LOAD(n, v) do { u32 x_ = (v); cpu.ld_reg = (n); cpu.ld_val = x_; if (lr == (u32)(n)) lr = 0; } while (0)
        #define EXC(c) do { r[lr] = lv; r[0] = 0; exception(c); goto next; } while (0)
        const u32 ea = S + simm;
        switch (op >> 26) {
        case 0: switch (op & 63) {
            case 0x00: W(rdn, T << sh); break;
            case 0x02: W(rdn, T >> sh); break;
            case 0x03: W(rdn, (s32)T >> sh); break;
            case 0x04: W(rdn, T << (S & 31)); break;
            case 0x06: W(rdn, T >> (S & 31)); break;
            case 0x07: W(rdn, (s32)T >> (S & 31)); break;
            case 0x08: cpu.next_ds = true; cpu.npc = S; break;
            case 0x09: cpu.next_ds = true; W(rdn, cur + 8); cpu.npc = S; break;
            case 0x0c: EXC(8);
            case 0x0d: EXC(9);
            case 0x10: W(rdn, cpu.hi); break;
            case 0x11: cpu.hi = S; break;
            case 0x12: W(rdn, cpu.lo); break;
            case 0x13: cpu.lo = S; break;
            case 0x18: { s64 m = (s64)(s32)S * (s32)T; cpu.lo = (u32)m; cpu.hi = (u32)(m >> 32); cpu.cycles += 6; break; }
            case 0x19: { u64 m = (u64)S * T; cpu.lo = (u32)m; cpu.hi = (u32)(m >> 32); cpu.cycles += 6; break; }
            case 0x1a: cpu.cycles += 30;
                if (!T) { cpu.lo = (s32)S < 0 ? 1 : ~0u; cpu.hi = S; }
                else if (S == 0x80000000 && T == ~0u) { cpu.lo = S; cpu.hi = 0; }
                else { cpu.lo = (s32)S / (s32)T; cpu.hi = (s32)S % (s32)T; } break;
            case 0x1b: cpu.cycles += 30;
                if (!T) { cpu.lo = ~0u; cpu.hi = S; } else { cpu.lo = S / T; cpu.hi = S % T; } break;
            case 0x20: { u32 v = S + T; if (~(S ^ T) & (S ^ v) & 0x80000000) EXC(12); W(rdn, v); break; }
            case 0x21: W(rdn, S + T); break;
            case 0x22: { u32 v = S - T; if ((S ^ T) & (S ^ v) & 0x80000000) EXC(12); W(rdn, v); break; }
            case 0x23: W(rdn, S - T); break;
            case 0x24: W(rdn, S & T); break;
            case 0x25: W(rdn, S | T); break;
            case 0x26: W(rdn, S ^ T); break;
            case 0x27: W(rdn, ~(S | T)); break;
            case 0x2a: W(rdn, (s32)S < (s32)T); break;
            case 0x2b: W(rdn, S < T); break;
            default: EXC(10);
        } break;
        case 1: { bool c = rt & 1 ? (s32)S >= 0 : (s32)S < 0; if ((rt & 0x1e) == 0x10) W(31, cur + 8); BR(c); break; }
        case 2: cpu.next_ds = true; cpu.npc = (cur & 0xf0000000) | (op & 0x3ffffff) << 2; break;
        case 3: cpu.next_ds = true; W(31, cur + 8); cpu.npc = (cur & 0xf0000000) | (op & 0x3ffffff) << 2; break;
        case 4: BR(S == T); break;
        case 5: BR(S != T); break;
        case 6: BR((s32)S <= 0); break;
        case 7: BR((s32)S > 0); break;
        case 8: { u32 v = S + simm; if (~(S ^ simm) & (S ^ v) & 0x80000000) EXC(12); W(rt, v); break; }
        case 9: W(rt, S + simm); break;
        case 10: W(rt, (s32)S < (s32)simm); break;
        case 11: W(rt, S < simm); break;
        case 12: W(rt, S & imm); break;
        case 13: W(rt, S | imm); break;
        case 14: W(rt, S ^ imm); break;
        case 15: W(rt, imm << 16); break;
        case 16:
            if (rs == 0) { u32 v = 0;
                switch (rdn) { case 8: v = cpu.badv; break; case 12: v = cpu.sr; break;
                    case 13: v = (cpu.cause & ~0x400) | (irq_pending() ? 0x400 : 0); break;
                    case 14: v = cpu.epc; break; case 15: v = 2; break; }
                LOAD(rt, v);
            } else if (rs == 4) {
                if (rdn == 12) cpu.sr = T; else if (rdn == 13) cpu.cause = (cpu.cause & ~0x300) | (T & 0x300);
                else if (rdn == 14) cpu.epc = T;
            } else if (rs == 16) cpu.sr = (cpu.sr & ~0xf) | (cpu.sr >> 2 & 0xf);
            break;
        case 18:
            if (op & 0x2000000) { gte_command(op); cpu.cycles += 10; }
            else if (rs == 0) LOAD(rt, gte_read_data(rdn));
            else if (rs == 2) LOAD(rt, gte_read_ctrl(rdn));
            else if (rs == 4) gte_write_data(rdn, T);
            else if (rs == 6) gte_write_ctrl(rdn, T);
            break;
        case 32: LOAD(rt, (s32)(int8_t)rd(ea, 1)); break;
        case 33: if (ea & 1) { cpu.badv = ea; EXC(4); } LOAD(rt, (s32)(s16)rd(ea, 2)); break;
        case 35: if (ea & 3) { cpu.badv = ea; EXC(4); } LOAD(rt, rd(ea, 4)); break;
        case 36: LOAD(rt, rd(ea, 1)); break;
        case 37: if (ea & 1) { cpu.badv = ea; EXC(4); } LOAD(rt, rd(ea, 2)); break;
        case 34: case 38: {                             // lwl/lwr merge with an in-flight load
            u32 b = lr == (u32)rt ? lv : T, m = rd(ea & ~3u, 4), k = (ea & 3) * 8, v;
            if (op >> 26 == 34) v = (b & (0x00ffffffu >> k)) | m << (24 - k);
            else v = (b & ~(0xffffffffu >> k)) | m >> k;
            LOAD(rt, v); break; }
        case 40: wr(ea, T & 0xff, 1); break;
        case 41: if (ea & 1) { cpu.badv = ea; EXC(5); } wr(ea, T & 0xffff, 2); break;
        case 43: if (ea & 3) { cpu.badv = ea; EXC(5); } wr(ea, T, 4); break;
        case 42: { u32 k = (ea & 3) * 8, m = rd(ea & ~3u, 4); wr(ea & ~3u, (m & ~(0xffffffffu >> (24 - k))) | T >> (24 - k), 4); break; }
        case 46: { u32 k = (ea & 3) * 8, m = rd(ea & ~3u, 4); wr(ea & ~3u, (m & ~(0xffffffffu << k)) | T << k, 4); break; }
        case 50: if (ea & 3) { cpu.badv = ea; EXC(4); } gte_write_data(rt, rd(ea, 4)); break;
        case 58: if (ea & 3) { cpu.badv = ea; EXC(5); } wr(ea, gte_read_data(rt), 4); if (graphics.enhanced && (ea & 0x1fffffff) < 0x00800000) { u32 q = (ea & (RAM_SIZE - 1)) >> 2; exact_kind[q] = gte_exact(rt, exact[q]); } break;
        default: EXC(10);
        }
        r[lr] = lv; r[wreg] = wval; r[0] = 0;
        next:;
    }
}

static void extra_draw(u32 obj, int x, int z) {
    u8 *o = ram + (obj & (RAM_SIZE - 1)); u32 pos[3], np[3]; memcpy(pos, o + 0x3c, 12); memcpy(np, pos, 12); np[0] = x; np[2] = z; memcpy(o + 0x3c, np, 12);
    cpu.r[4] = obj; cpu.r[31] = extra_hook; cpu.pc = 0x80051f58; cpu.npc = cpu.pc + 4; cpu.next_ds = false;
    for (int i = 0; i < 200000 && !(cpu.pc == extra_hook && !cpu.next_ds); i++) cpu_run(cpu.cycles + 1);
    memcpy(o + 0x3c, pos, 12);
}
static void extra_tiles(u32 obj) {
    u32 call; memcpy(&call, ram + 0x51e98, 4); u8 *o = ram + (obj & (RAM_SIZE - 1)); if (call != 0x0c0147d6 || (obj & (RAM_SIZE - 1)) + 0x5c > RAM_SIZE || !o[0]) return;
    struct { s32 x, y, z; u32 model; } t; memcpy(&t, o + 0x3c, 16);
    // river level, first scene: water and bank stop at z = 750
    static const struct { s32 x; u32 model; s32 to[4]; } LIST[] = { { -500, 0x80254158, { 500, 0, -500, -1000 } }, { -1500, 0x802542a0, { -1500 } }, { -2000, 0x80240568, { -2000 } } };
    for (auto &l : LIST) if (t.z == 750 && t.x == l.x && t.model == l.model) {
        Cpu keep = cpu; u8 sp[1024]; memcpy(sp, scratch, 1024); gte_keep(true); extra_busy = true; cpu.sr &= ~1u;
        for (s32 x : l.to) if (x) extra_draw(obj, x, 250); if (l.x == -500) extra_draw(obj, 0, 250);
        extra_busy = false; gte_keep(false); memcpy(scratch, sp, 1024); cpu = keep;
    }
}
