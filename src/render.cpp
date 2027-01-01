#include "render.h"
#include "scene.h"
#include <d3d11.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
template <class T> static void drop(T *&p) { if (p) { p->Release(); p = nullptr; } }
int render_fb_textures; std::wstring render_card; float render_ms;
// Laptops have two graphics chips. Without this the game runs on the slow one. (These two names are read by the NVIDIA and AMD drivers.)
extern "C" { __declspec(dllexport) DWORD NvOptimusEnablement = 1; __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1; }
static const char HLSL[] = R"(
cbuffer C : register(b0) { float4 rect, uvr, lim, misc, tint, gap; };
Texture2D tx : register(t0); SamplerState ss : register(s0);
struct B { float4 p : SV_Position; float2 uv : TEXCOORD0; };
B blit_vs(uint i : SV_VertexID) { float2 c = float2(i & 1, i >> 1); B o; o.p = float4(lerp(rect.xy, rect.zw, c), 0, 1); o.uv = lerp(uvr.xy, uvr.zw, c); return o; }
float4 blit_ps(B i) : SV_Target {
    float2 t = i.uv;
    if (misc.z > 0) { float2 f = frac(t), k = 0.5 / max(misc.zw, 1); t = floor(t) + 0.5 + clamp((f - 0.5) * max(misc.zw, 1), -0.5, 0.5); }
    t = clamp(t, lim.xy + 0.5, lim.zw - 0.5);
    // Strips: alpha 0 = nothing drawn here. Where the scenery stops just inside the strip, continue it mirrored.
    // gap = direction to the picture, edge of the picture.
    if (gap.x != 0 && tx.Load(int3(t, 0)).a < 0.5) { float n = (gap.y - t.x) * gap.x;
        [loop] for (float k = 1; k < n; k += 1) if (tx.Load(int3(t.x + gap.x * k, t.y, 0)).a > 0.5) {
            float q = min(2 * k + 1, n - 1); if (tx.Load(int3(t.x + gap.x * q, t.y, 0)).a < 0.5) q = min(k + 1, n - 1); t.x += gap.x * q; break; } }
    return tx.SampleLevel(ss, t / misc.xy, 0) * tint; }
cbuffer H : register(b1) { float4 scale; uint4 pass_; };
Texture2D<uint> vram : register(t1);
struct I { float2 p : POSITION; float3 c : COLOR; float2 uv : TEXCOORD; float4 d : DEPTH; float2 s : SCREEN; uint3 m : MODE; };
struct V { float4 p : SV_Position; float3 c : COLOR; float2 uv : TEXCOORD; noperspective float3 iz : DEPTH; nointerpolation float2 f : FOG; nointerpolation uint3 m : MODE; };
struct O { float4 a : SV_Target0; float4 b : SV_Target1; };
V hi_vs(I i) { V o; o.p = float4((i.p.x + scale.z) * scale.x - 1, 1 - i.p.y * scale.y, 0, 1) * float4(i.d.x, i.d.x, 1, i.d.x); o.c = i.c; o.uv = i.uv; o.iz = float3(i.d.y, i.s); o.f = i.d.zw; o.m = i.m; return o; }
uint fetch(int x, int y) { return vram.Load(int3(x & 1023, y & 1023, 0)); }
float hash(float3 p) { p = frac(p * 0.3183099 + 0.1); p *= 17; return frac(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float noise(float3 x) { float3 p = floor(x), f = frac(x); f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(hash(p), hash(p + float3(1, 0, 0)), f.x), lerp(hash(p + float3(0, 1, 0)), hash(p + float3(1, 1, 0)), f.x), f.y),
                lerp(lerp(hash(p + float3(0, 0, 1)), hash(p + float3(1, 0, 1)), f.x), lerp(hash(p + float3(0, 1, 1)), hash(p + float3(1, 1, 1)), f.x), f.y), f.z); }
O hi_ps(V i) {
    float3 c = i.c; bool semi = (i.m.x >> 25) & 1;
    if ((i.m.x >> 28) & 1) { uint d = fetch((int)floor(i.uv.x), (int)floor(i.uv.y)); c = float3(d & 31, (d >> 5) & 31, (d >> 10) & 31) * 8; }
    else if ((i.m.x >> 23) & 1) {
        int2 q = (int2)floor(i.uv + 0.0005); int w = i.m.z;
        int u = ((q.x & (w & 255)) | ((w >> 16) & 255)) & 255, v = ((q.y & ((w >> 8) & 255)) | ((w >> 24) & 255)) & 255;
        int px = i.m.x & 1023, py = (i.m.x >> 10) & 1023, mode = (i.m.x >> 20) & 3, cx = i.m.y & 1023, cy = (i.m.y >> 10) & 1023; bool ti = (i.m.x >> 22) & 1; uint t;
        if (mode == 0) { uint k = ti ? fetch(px + ((u >> 2) & ~0x3c) + ((v << 2) & 0x3c), py + (v & ~15) + ((u >> 4) & 15)) : fetch(px + (u >> 2), py + v); t = fetch(cx + ((k >> ((u & 3) * 4)) & 15), cy); }
        else if (mode == 1) { uint k = ti ? fetch(px + ((u >> 1) & ~0x78) + ((u << 2) & 0x40) + ((v << 3) & 0x38), py + (v & ~7) + ((u >> 5) & 7)) : fetch(px + (u >> 1), py + v); t = fetch(cx + ((k >> ((u & 1) * 8)) & 255), cy); }
        else t = fetch(px + u, py + v);
        if (t == 0) discard;
        float3 k = float3(t & 31, (t >> 5) & 31, (t >> 10) & 31) * 8; c = ((i.m.x >> 24) & 1) ? k : k * i.c / 128;
        semi = semi && (t & 0x8000);
    }
    if (pass_.x == 1 && semi) discard; if (pass_.x == 2 && !semi) discard;
    c = c / 248;
    if (i.f.x != 0) { float f = saturate(i.f.x + i.f.y * i.iz.x); c *= 1 - f;    // the game's own fog, worked out per pixel
        if (pass_.y == 2 && !semi && i.iz.x > 0) {                               // cool drifting haze, gone again where the game's fog is complete
            float z = 1 / i.iz.x, t = pass_.z / 60.0; float3 q = float3(i.iz.yz * z / 512, z) / 420;
            float n = noise(q + float3(t * 0.10, t * 0.03, -t * 0.12)) * 0.65 + noise(q * 2.3 + float3(-t * 0.13, t * 0.05, t * 0.07)) * 0.35;
            float low = saturate(i.iz.z * z / 512 / 400 + 0.35), h = saturate((z - 200) / 800) * (1 - f * f) * smoothstep(0.15, 0.75, n * (0.65 + 0.55 * low));   // thicker near the ground
            c = c * (1 - 0.6 * h) + float3(0.21, 0.26, 0.31) * h; } }
    c = saturate(c); float keep = 0; uint abr = (i.m.x >> 26) & 3;
    if (semi) { keep = abr == 0 ? 0.5 : 1; if (abr == 0) c *= 0.5; if (abr == 3) c *= 0.25; }
    O o; o.a = float4(c, semi || ((i.m.x >> 29) & 1) ? 0 : 1); o.b = float4(keep, keep, keep, semi ? 1 : 0); return o; }
)";
static const char HLSL_FX[] = R"(
// ---- polygons with visual effects; hi_ps above stays as it is for the picture without them ----
cbuffer F : register(b2) { float4 cam, fx, fy; float4 light[16]; float4 blob[16]; };   // cam: centre, H; fx: sprite haze, shadow, hit, filter; fy: lights, shadows
struct W { float4 p : SV_Position; float3 c : COLOR; float2 uv : TEXCOORD; noperspective float3 iz : DEPTH; nointerpolation float2 f : FOG; nointerpolation uint3 m : MODE; nointerpolation uint2 e : EXTRA; };
struct J { float2 p : POSITION; float3 c : COLOR; float2 uv : TEXCOORD; float4 d : DEPTH; float2 s : SCREEN; uint3 m : MODE; uint2 e : EXTRA; };
W fx_vs(J i) { W o; o.p = float4((i.p.x + scale.z) * scale.x - 1, 1 - i.p.y * scale.y, 0, 1) * float4(i.d.x, i.d.x, 1, i.d.x); o.c = i.c; o.uv = i.uv; o.iz = float3(i.d.y, i.s); o.f = i.d.zw; o.m = i.m; o.e = i.e; return o; }
uint texel(uint3 m, int2 q) {
    int w = m.z, u = ((q.x & (w & 255)) | ((w >> 16) & 255)) & 255, v = ((q.y & ((w >> 8) & 255)) | ((w >> 24) & 255)) & 255;
    int px = m.x & 1023, py = (m.x >> 10) & 1023, mode = (m.x >> 20) & 3, cx = m.y & 1023, cy = (m.y >> 10) & 1023; bool ti = (m.x >> 22) & 1; uint t;
    if (mode == 0) { uint k = ti ? fetch(px + ((u >> 2) & ~0x3c) + ((v << 2) & 0x3c), py + (v & ~15) + ((u >> 4) & 15)) : fetch(px + (u >> 2), py + v); t = fetch(cx + ((k >> ((u & 3) * 4)) & 15), cy); }
    else if (mode == 1) { uint k = ti ? fetch(px + ((u >> 1) & ~0x78) + ((u << 2) & 0x40) + ((v << 3) & 0x38), py + (v & ~7) + ((u >> 5) & 7)) : fetch(px + (u >> 1), py + v); t = fetch(cx + ((k >> ((u & 1) * 8)) & 255), cy); }
    else t = fetch(px + u, py + v);
    return t; }
float4 rgba(uint t) { return t == 0 ? float4(0, 0, 0, 0) : float4(float3(t & 31, (t >> 5) & 31, (t >> 10) & 31) * 8, 1); }
float4 pick(uint3 m, int2 q, int4 lim) { return rgba(texel(m, clamp(q, lim.xy, lim.zw))); }
float diff(float4 a, float4 b) { float3 d = abs(a.rgb - b.rgb); return dot(d, float3(0.3, 0.5, 0.2)) + 255 * abs(a.a - b.a); }
float4 smooth_figure(uint3 m, float2 uv, int4 lim) {                         // bilinear, without a dark edge around the figure
    float2 p = uv - 0.5; int2 q = (int2)floor(p); float2 f = p - q;
    return lerp(lerp(pick(m, q, lim), pick(m, q + int2(1, 0), lim), f.x), lerp(pick(m, q + int2(0, 1), lim), pick(m, q + int2(1, 1), lim), f.x), f.y); }
float4 xbr_figure(uint3 m, float2 uv, int2 q, int4 lim, float w) {                    // the xBR edge rule for the corner of the texel that this pixel is in
    float2 f = uv - q; int2 s = f < 0.5 ? int2(-1, -1) : int2(1, 1); f = f < 0.5 ? 1 - f : f; int2 x = int2(s.x, 0), y = int2(0, s.y);
    float4 E = pick(m, q, lim), R = pick(m, q + x, lim), D = pick(m, q + y, lim), I = pick(m, q + s, lim);
    if (diff(E, R) < 1 && diff(E, D) < 1) return E;
    float4 L = pick(m, q - x, lim), U = pick(m, q - y, lim), C = pick(m, q + x - y, lim), G = pick(m, q + y - x, lim), R2 = pick(m, q + 2 * x, lim), D2 = pick(m, q + 2 * y, lim), I4 = pick(m, q + s + x, lim), I5 = pick(m, q + s + y, lim);
    float a = diff(E, C) + diff(E, G) + diff(I, D2) + diff(I, R2) + 4 * diff(D, R), b = diff(D, L) + diff(D, I5) + diff(R, I4) + diff(R, U) + 4 * diff(E, I);
    if (a >= b) return E; float4 n = diff(E, R) <= diff(E, D) ? R : D;
    return lerp(E, n, smoothstep(1.5 - w, 1.5 + w, f.x + f.y)); }
float haze(float3 pos, float f) {
    float far = saturate((pos.z - 200) / 800) * (1 - f * f); [branch] if (far <= 0) return 0;
    float t = pass_.z / 60.0; float3 q = pos / 420; float n = noise(q + float3(t * 0.10, t * 0.03, -t * 0.12)) * 0.65 + noise(q * 2.3 + float3(-t * 0.13, t * 0.05, t * 0.07)) * 0.35;
    float low = saturate(pos.y / 400 + 0.35); return far * smoothstep(0.15, 0.75, n * (0.65 + 0.55 * low)); }
O fx_ps(W i) {
    float3 c = i.c; bool semi = (i.m.x >> 25) & 1, direct = (i.m.x >> 28) & 1, flat_ = (i.e.x & 1) != 0; float lum = (i.e.x >> 16 & 255) / 255.0; float3 base = 0; float tint = max(max(i.c.r, i.c.g), i.c.b) / 128;
    float3 pos = i.iz.x > 0 ? float3((i.iz.yz + 160 * float2(1, 0.75) - cam.xy) / (i.iz.x * cam.z), 1 / i.iz.x) : float3(0, 0, 0); float3 nrm = cross(ddx(pos), ddy(pos));    // before any discard
    float2 grad = fwidth(i.uv);                                                                      // also before any branch: otherwise all figure filters run for every pixel
    if (direct) { uint d = fetch((int)floor(i.uv.x), (int)floor(i.uv.y)); c = float3(d & 31, (d >> 5) & 31, (d >> 10) & 31) * 8; }
    else if ((i.m.x >> 23) & 1) {
        int2 q = (int2)floor(i.uv + 0.0005); uint t = texel(i.m, q); float4 k = rgba(t);
        [branch] if ((i.e.x & 8) && fx.w > 0) { int4 lim = int4(i.e.y & 255, (i.e.y >> 8) & 255, (i.e.y >> 16) & 255, (i.e.y >> 24) & 255); lim.zw = max(max(lim.zw - 1, lim.xy), min(q, lim.zw));
            k = fx.w > 1 ? xbr_figure(i.m, i.uv + 0.0005, q, lim, max(grad.x + grad.y, 0.05) * 0.5) : smooth_figure(i.m, i.uv, lim); if (k.a < 0.5) discard; k.rgb /= k.a; if (t == 0) t = 0x8000; }
        if (t == 0) discard;
        base = k.rgb / 248; c = ((i.m.x >> 24) & 1) ? k.rgb : k.rgb * i.c / 128; semi = semi && (t & 0x8000); }
    if (pass_.x == 1 && semi) discard; if (pass_.x == 2 && !semi) discard;
    c = c / 248; float f = 0;
    if (i.f.x != 0) { f = saturate(i.f.x + i.f.y * i.iz.x);
        if (!flat_) c *= 1 - f; else if (fx.x > 0 && pass_.y) c *= lerp(1, min(1, (1 - f) / max(tint, 0.01)), fx.x); }      // the game already darkens its figures in steps: only add what is missing
    if (!semi && i.iz.x > 0) {
        float3 add = 0; nrm = dot(nrm, nrm) > 0 ? normalize(nrm) : float3(0, 0, 1);
        [loop] for (int n = 0; n < (int)fy.x; n++) { float4 l = light[n * 2]; float3 d = l.xyz - pos; float r = length(d), a = saturate(1 - r * r / (l.w * l.w)); a *= a; add += light[n * 2 + 1].rgb * a * (flat_ ? 0.8 : 0.35 + 0.65 * abs(dot(nrm, d / max(r, 1)))); }
        add /= max(1, max(max(add.r, add.g), add.b));
        float3 x = (base * 0.85 + c * 0.5) * add * (1 - 0.7 * f) * (1 - lum); c += (1 - saturate(c)) * (1 - exp(-x * (flat_ ? 0.9 : 1.15)));     // never beyond white, so the drawing stays visible
        [branch] if (!flat_ && abs(nrm.y) > 0.5) { float s = 0; [loop] for (int n = 0; n < (int)fy.y; n++) { float4 b = blob[n]; float2 d = (pos.xz - b.xz) / float2(b.w, b.w * 0.85); s = max(s, saturate(1 - dot(d, d)) * saturate(1.6 - abs(pos.y - b.y) / 50)); } c *= 1 - fx.y * smoothstep(0, 0.75, s); }
        [branch] if (i.f.x != 0 && pass_.y == 2) { float h = haze(float3(i.iz.yz / (512 * i.iz.x), pos.z), f) * (flat_ ? fx.x * 0.85 : 1); c = c * (1 - 0.6 * h) + float3(0.21, 0.26, 0.31) * h; } }
    float hit = (i.e.x >> 8 & 255) / 255.0 * fx.z; c = lerp(c, c * 0.35 + float3(1, 0.74, 0.42) * (0.32 + 0.9 * dot(c, float3(0.3, 0.6, 0.1))), hit);
    c = saturate(c); float keep = 0; uint abr = (i.m.x >> 26) & 3;
    if (semi) { keep = abr == 0 ? 0.5 : 1; if (abr == 0) c *= 0.5; if (abr == 3) c *= 0.25; }
    O o; o.a = float4(c, semi || ((i.m.x >> 29) & 1) ? 0 : (i.e.x & 2) ? 0.53 : 0.6 + 0.4 * lum); o.b = float4(keep, keep, keep, semi ? 1 : 0); return o; }       // alpha tells the glow how much of this gives light itself
// ---- the finished picture ----
cbuffer P : register(b3) { float4 dst, area, amount, move, strip; };   // dst: 1 / size, source 1 / size; area: the game's picture; amount: bloom, film, vignette, scanlines; move: shake x, y, colour shift, status bar height
Texture2D glow : register(t2);
struct T { float4 p : SV_Position; float2 uv : TEXCOORD0; };
T full_vs(uint i : SV_VertexID) { float2 c = float2(i & 1, i >> 1) * 2; T o; o.p = float4(c.x * 2 - 1, 1 - c.y * 2, 0, 1); o.uv = c; return o; }
bool status(float2 p) { return p.y < move.w && p.x >= area.x && p.x < area.z; }
float4 bright_ps(T i) : SV_Target { float3 s = 0; [unroll] for (int k = 0; k < 4; k++) { float2 uv = i.uv + (float2(k & 1, k >> 1) * 2 - 1) * dst.zw; float4 c = tx.SampleLevel(ss, uv, 0); if (status(uv / dst.zw)) c = 0;
        float m = max(max(c.r, c.g), c.b), g = saturate((c.a - 0.65) / 0.3); c.rgb *= c.rgb; s += c.rgb * ((c.a > 0.57 ? saturate((m - 0.85) * 5) * 0.2 : 0) + g * smoothstep(0.35, 0.8, m) * 1.0); } return float4(s / 4, 1); }
float4 down_ps(T i) : SV_Target { float2 h = dst.zw; float3 s = tx.SampleLevel(ss, i.uv, 0).rgb * 4; [unroll] for (int k = 0; k < 4; k++) s += tx.SampleLevel(ss, i.uv + (float2(k & 1, k >> 1) * 2 - 1) * h, 0).rgb; return float4(s / 8, 1); }
float4 up_ps(T i) : SV_Target { float2 h = dst.zw * 0.5; float3 s = 0; [unroll] for (int k = 0; k < 4; k++) { float2 d = float2(k & 1, k >> 1) * 2 - 1; s += tx.SampleLevel(ss, i.uv + d * h, 0).rgb * 2; }
    s += tx.SampleLevel(ss, i.uv + float2(2 * h.x, 0), 0).rgb + tx.SampleLevel(ss, i.uv - float2(2 * h.x, 0), 0).rgb + tx.SampleLevel(ss, i.uv + float2(0, 2 * h.y), 0).rgb + tx.SampleLevel(ss, i.uv - float2(0, 2 * h.y), 0).rgb; return float4(s / 12, 1); }
float4 final_ps(T i) : SV_Target { float2 p = i.p.xy; float2 uv = i.uv; bool bar = status(p); float3 c; float2 whole = area.zw - area.xy, mid = 0.5; 
    if (bar || (move.x == 0 && move.y == 0 && move.z == 0)) c = tx.Load(int3(p, 0)).rgb;
    else { float2 lo = float2(0, p.x >= area.x && p.x < area.z ? move.w + 0.5 : 0.5) * dst.xy, u = uv + move.xy * dst.xy, d = (uv - mid) * dot(uv - mid, uv - mid) * 2 * move.z;
        c = float3(tx.SampleLevel(ss, max(u + d, lo), 0).r, tx.SampleLevel(ss, max(u, lo), 0).g, tx.SampleLevel(ss, max(u - d, lo), 0).b); }
    if (!bar && (amount.x > 0 || amount.y > 0)) { float3 x = c * c, g = glow.SampleLevel(ss, uv, 0).rgb * amount.x; g /= 1 + 0.8 * max(max(g.r, g.g), g.b); x += g * (1 - 0.85 * saturate(x)) * (p.x >= area.x && p.x < area.z ? 1 : strip.x);      // never a white-out, and not in the black bars
       
        if (amount.y > 0) { float3 y = x * 0.6; y = (y * (2.51 * y + 0.03)) / (y * (2.43 * y + 0.59) + 0.14) / 0.75; x = lerp(x, y, amount.y); } c = sqrt(saturate(x)); }
    if (!bar) { float2 d = (uv - 0.5) * 2; d.x *= 0.95; c *= 1 - amount.z * smoothstep(0.35, 1.5, dot(d, d)); }
    if (amount.w > 0) { float y = (p.y - area.y) * 240 / whole.y, l = 0.5 - 0.5 * cos(6.2831853 * y), b = max(max(c.r, c.g), c.b); float3 m = fmod(floor(p.x), 3) == 0 ? float3(1.06, 0.97, 0.97) : fmod(floor(p.x), 3) == 1 ? float3(0.97, 1.06, 0.97) : float3(0.97, 0.97, 1.06);
        c *= lerp(1, (0.55 + 0.45 * l) * lerp(1.28, 1.12, b) , amount.w) * lerp(1, m, amount.w); }
    return float4(saturate(c), 1); }
)";
static ID3D11Device *dev; static ID3D11DeviceContext *ctx; static IDXGISwapChain *swap; static ID3D11RenderTargetView *back;
static ID3D11VertexShader *bvs, *hvs; static ID3D11PixelShader *bps, *hps; static ID3D11InputLayout *lay;
static ID3D11Buffer *cb0, *cb1[6], *vb; static ID3D11SamplerState *lin; static ID3D11BlendState *bl_none, *bl_alpha, *bl_dual, *bl_sub, *bl_add;
static ID3D11RasterizerState *rs, *rs_clip; static ID3D11Texture2D *t_low, *t_vram, *t_hi, *t_side, *t_ui, *t_cross;
static ID3D11ShaderResourceView *s_low, *s_vram, *s_hi, *s_side, *s_ui, *s_cross; static ID3D11RenderTargetView *r_hi, *r_side;
static int win_w, win_h, ui_w, ui_h; static float S;     // S = internal pixels per original pixel, 0 = off
static ID3D11VertexShader *xvs, *fvs; static ID3D11PixelShader *xps, *p_bright, *p_down, *p_up, *p_final; static ID3D11InputLayout *xlay; static ID3D11Buffer *cb2, *cb3;
struct Target { ID3D11Texture2D *t = nullptr; ID3D11ShaderResourceView *s = nullptr; ID3D11RenderTargetView *r = nullptr; int w = 0, h = 0; };
constexpr int STEPS = 6; static Target whole, glows[STEPS];    // the picture before the last step, and its glow at 1/2, 1/4, ...
constexpr int FBW = 640, FBH = 512;                      // the part of VRAM that holds pictures
constexpr int SW = 320 + 2 * WIDE_M;                     // widescreen canvas: per picture buffer SW x 240; only its edges are shown
struct Vtx { float x, y, r, g, b, u, v, w, iz, fa, fb, sx, sy; u32 m0, m1, m2, flags, uv; };
constexpr int VMAX = 3 * 8192;

// How long the graphics card works on a frame. The answers come a few frames later, without waiting for them.
static struct { ID3D11Query *off, *a, *b; bool asked; } clocks[8]; static int clock_at; static bool clock_on;
static void clock_start() {
    if (clock_on) return; auto &c = clocks[clock_at]; if (!c.b) return;
    if (c.asked) { D3D11_QUERY_DATA_TIMESTAMP_DISJOINT d; UINT64 t0, t1; if (ctx->GetData(c.off, &d, sizeof d, D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
        if (!d.Disjoint && d.Frequency && ctx->GetData(c.a, &t0, 8, 0) == S_OK && ctx->GetData(c.b, &t1, 8, 0) == S_OK && t1 >= t0) render_ms = (float)((t1 - t0) * 1000. / d.Frequency); c.asked = false; }
    ctx->Begin(c.off); ctx->End(c.a); clock_on = true; }
static void clock_stop() { if (!clock_on) return; auto &c = clocks[clock_at]; ctx->End(c.b); ctx->End(c.off); c.asked = true; clock_on = false; clock_at = (clock_at + 1) % std::size(clocks); }

struct Hi : GpuSink {
    std::vector<Vtx> q; std::vector<RECT> dirty; RECT cl{ 0, 0, FBW, FBH }; int kind = 0; bool filling = false, side_only = false;   // kind 1 = subtractive
    void upload() { ctx->OMSetRenderTargets(0, nullptr, nullptr);
        for (auto &r : dirty) { D3D11_BOX b{ (UINT)r.left, (UINT)r.top, 0, (UINT)r.right, (UINT)r.bottom, 1 }; ctx->UpdateSubresource(t_vram, 0, &b, vram + r.top * 1024 + r.left, 2048, 0); }
        dirty.clear(); }
    void constants() {                                     // what scene.cpp found out, for fx_ps
        static const float HAZE[3] = { 0, .5f, 1 }, DARK[3] = { 0, .4f, .68f }, HIT[3] = { 0, .6f, 1 }; struct { float cam[4], fx[4], fy[4], light[16][4], blob[16][4]; } k{}; static decltype(k) had; static bool any;
        memcpy(k.cam, scene.cam, 12); k.fx[0] = HAZE[effects.sprite_fog]; k.fx[1] = DARK[effects.shadows]; k.fx[2] = HIT[effects.hit]; k.fx[3] = (float)effects.filter; k.fy[0] = (float)scene.lights; k.fy[1] = (float)scene.blobs;
        memcpy(k.light, scene.light, sizeof scene.light); memcpy(k.blob, scene.blob, sizeof scene.blob); if (!any || memcmp(&had, &k, sizeof k)) { ctx->UpdateSubresource(cb2, 0, nullptr, &k, 0, 0); had = k; any = true; } ctx->PSSetConstantBuffers(2, 1, &cb2); }
    void flush() {
        if (q.empty()) return; clock_start(); if (!dirty.empty()) upload();
        ID3D11ShaderResourceView *none = nullptr; ctx->PSSetShaderResources(0, 1, &none);
        auto sc = [](LONG v) { return (LONG)std::floor(v * S + 0.5f); }; ctx->RSSetState(rs_clip);
        const bool fx = effects.draw(); if (fx) constants(); ctx->IASetInputLayout(fx ? xlay : lay); UINT st = sizeof(Vtx), of = 0; ctx->IASetVertexBuffers(0, 1, &vb, &st, &of); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(fx ? xvs : hvs, nullptr, 0); ctx->PSSetShader(fx ? xps : hps, nullptr, 0); ctx->PSSetShaderResources(1, 1, &s_vram);
        bool side = r_side && !filling && cl.left % 320 == 0 && cl.left < 640 && cl.right - cl.left >= 319 && cl.right - cl.left <= 320 && cl.bottom <= 256;
        float vw = FBW, vh = FBH, shift = 0; const int pg = cl.left / 320;
        // part 0 = the picture; 1, 2 = the left and right strip of the wide canvas. Its middle is never shown, so it is not drawn either.
        auto to = [&](int part) { const bool sides = part > 0; vw = sides ? 2 * SW : FBW; vh = sides ? 240 : FBH; shift = sides ? WIDE_M + pg * 2 * WIDE_M : 0; RECT c{ sc(cl.left), sc(cl.top), sc(cl.right), sc(cl.bottom) };
            if (sides) { const LONG x = pg * SW; c = { part == 1 ? sc(x) : sc(x + WIDE_M + 320) - 1, cl.top == 40 ? 0 : sc(cl.top), part == 1 ? sc(x + WIDE_M) + 1 : sc(x + SW), sc(cl.bottom) }; }
            D3D11_VIEWPORT vp{ 0, 0, vw * S, vh * S, 0, 1 }; ctx->OMSetRenderTargets(1, sides ? &r_side : &r_hi, nullptr); ctx->RSSetViewports(1, &vp); ctx->RSSetScissorRects(1, &c); };
        auto in = [&](int part, size_t at, size_t n) { if (!part) return true; const float l = pg * 320 + 1.f, r = pg * 320 + 319.f; for (size_t i = at; i < at + n; i++) if (part == 1 ? !(q[i].x > l) : !(q[i].x < r)) return true; return false; };     // does it touch this strip?
        for (size_t i = 0; i < q.size(); i += VMAX) { UINT n = (UINT)std::min<size_t>(VMAX, q.size() - i); D3D11_MAPPED_SUBRESOURCE m;
            if (FAILED(ctx->Map(vb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) break; memcpy(m.pData, &q[i], n * sizeof(Vtx)); ctx->Unmap(vb, 0);
            auto pass = [&](u32 p, ID3D11BlendState *b, UINT at, UINT cnt) { struct K { float s[4]; u32 p[4]; } k{ { 2 / vw, 2 / vh, shift, 0 }, { p, (u32)graphics.fog, (u32)(cpu.cycles / (CPU_HZ / 60)), 0 } }; static K had[6]; const int c = (vh == 240 ? 3 : 0) + p;
                if (memcmp(&had[c], &k, sizeof k)) { ctx->UpdateSubresource(cb1[c], 0, nullptr, &k, 0, 0); had[c] = k; } ctx->VSSetConstantBuffers(1, 1, &cb1[c]); ctx->PSSetConstantBuffers(1, 1, &cb1[c]); ctx->OMSetBlendState(b, nullptr, ~0u); ctx->Draw(cnt, at); };
            for (int part = side_only; part <= (side ? 2 : 0); part++) { if (!in(part, i, n)) continue; to(part); if (!kind) pass(0, bl_dual, 0, n);
            else for (UINT t = 0; t < n; t += 3) { if (!in(part, i + t, 3)) continue; if (q[i + t].m0 & HI_TEX) pass(1, bl_none, t, 3); pass(2, bl_sub, t, 3); } } }
        q.clear();
    }
    void clip(int x0, int y0, int x1, int y1) override { RECT r{ std::min(x0, FBW), std::min(y0, FBH), std::min(x1 + 1, FBW), std::min(y1 + 1, FBH) }; if (!EqualRect(&r, &cl)) { flush(); cl = r; } }
    void push(const HiVx *v, int n, u32 m0, u32 m1, u32 m2) { for (int i = 0; i < n; i++) q.push_back({ v[i].x, v[i].y, v[i].r, v[i].g, v[i].b, v[i].u, v[i].v, v[i].w, v[i].iz, v[i].fa, v[i].fb, v[i].sx, v[i].sy, m0, m1, m2, hi_extra.flags, hi_extra.uv }); }
    void tris(const HiVx *v, int n, u32 m0, u32 m1, u32 m2) override {
        int k = (m0 & HI_SEMI) && (m0 >> HI_ABR & 3) == 2; if (k != kind) { flush(); kind = k; }
        if ((m0 & HI_TEX) && (m0 & 1023) < FBW && (m0 >> 10 & 1023) < 240) { flush(); dirty.push_back({ 0, 0, FBW, 256 }); render_fb_textures++; }   // picture used as texture
        push(v, n, m0, m1, m2);
    }
    void before_write() override { flush(); }
    void strips_only(bool on) override { flush(); side_only = on; }
    void side_fill(int page, int y0, int y1, u32 rgb) override {   // one flat quad on the wide canvas
        if (!r_side) return; RECT keep = cl; int k = kind; flush(); kind = 0; cl = { page * 320, y0, page * 320 + 320, y1 }; float r = rgb & 255, g = rgb >> 8 & 255, b = rgb >> 16 & 255, x = page * 320.f - WIDE_M, y = y0, X = x + SW, Y = y1;
        HiVx t[6] = { { x, y, r, g, b, 0, 0 }, { X, y, r, g, b, 0, 0 }, { x, Y, r, g, b, 0, 0 }, { X, y, r, g, b, 0, 0 }, { X, Y, r, g, b, 0, 0 }, { x, Y, r, g, b, 0, 0 } }; side_only = true; push(t, 6, HI_BLANK, 0, 0); flush(); side_only = false; cl = keep; kind = k; }
    void after_write(int x, int y, int w, int h) override {
        if (x + w > 1024) { w = 1024; x = 0; } if (y + h > 1024) { h = 1024; y = 0; }
        dirty.push_back({ x, y, x + w, y + h }); if (dirty.size() > 256) { dirty.clear(); dirty.push_back({ 0, 0, 1024, 1024 }); }
        if (x < FBW && y < FBH) direct(x, y, std::min(w, FBW - x), std::min(h, FBH - y));
    }
    void direct(float x, float y, float w, float h) {
        RECT keep = cl; int k = kind; flush(); filling = true; cl = { 0, 0, FBW, FBH }; kind = 0;
        HiVx a{ x, y, 0, 0, 0, x, y }, b{ x + w, y, 0, 0, 0, x + w, y }, c{ x, y + h, 0, 0, 0, x, y + h }, d{ x + w, y + h, 0, 0, 0, x + w, y + h }, t[6] = { a, b, c, b, d, c };
        push(t, 6, HI_DIRECT, 0, 0); flush(); filling = false; cl = keep; kind = k;
    }
};
static Hi hi;

static const std::string &source() { static const std::string s = std::string(HLSL) + HLSL_FX; return s; }
static bool shader(const char *entry, const char *model, ID3DBlob **out, std::string &err) {
    ID3DBlob *e = nullptr; HRESULT h = D3DCompile(source().data(), source().size(), "cryptkiller", nullptr, nullptr, entry, model, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, out, &e);
    if (FAILED(h)) err = std::string(entry) + ": " + (e ? (const char *)e->GetBufferPointer() : "shader compile failed"); drop(e); return SUCCEEDED(h);
}
static bool texture(int w, int h, DXGI_FORMAT f, UINT bind, ID3D11Texture2D *&t, ID3D11ShaderResourceView *&s, const void *data = nullptr, UINT pitch = 0) {
    drop(s); drop(t); D3D11_TEXTURE2D_DESC d{}; d.Width = w; d.Height = h; d.MipLevels = d.ArraySize = 1; d.Format = f; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE | bind;
    D3D11_SUBRESOURCE_DATA i{ data, pitch, 0 }; return SUCCEEDED(dev->CreateTexture2D(&d, data ? &i : nullptr, &t)) && SUCCEEDED(dev->CreateShaderResourceView(t, nullptr, &s));
}
static ID3D11BlendState *blend(bool on, D3D11_BLEND src, D3D11_BLEND dst, D3D11_BLEND_OP op, D3D11_BLEND alpha = D3D11_BLEND_ZERO) {
    D3D11_BLEND_DESC d{}; auto &r = d.RenderTarget[0]; r.BlendEnable = on; r.SrcBlend = src; r.DestBlend = dst; r.BlendOp = op; r.SrcBlendAlpha = D3D11_BLEND_ONE; r.DestBlendAlpha = alpha; r.BlendOpAlpha = D3D11_BLEND_OP_ADD; r.RenderTargetWriteMask = 15;
    ID3D11BlendState *b = nullptr; dev->CreateBlendState(&d, &b); return b;
}
static void drop(Target &t) { drop(t.r); drop(t.s); drop(t.t); t.w = t.h = 0; }
static bool target(Target &t, int w, int h, DXGI_FORMAT f) {
    if (t.r && t.w == w && t.h == h) return true; drop(t); if (!texture(w, h, f, D3D11_BIND_RENDER_TARGET, t.t, t.s) || FAILED(dev->CreateRenderTargetView(t.t, nullptr, &t.r))) { drop(t); return false; } t.w = w; t.h = h; return true;
}
void render_resize(int w, int h) {
    if (!swap || w < 1 || h < 1 || (w == win_w && h == win_h)) return; win_w = w; win_h = h; ctx->OMSetRenderTargets(0, nullptr, nullptr); drop(back);
    swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0); ID3D11Texture2D *t = nullptr; if (SUCCEEDED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&t))) { dev->CreateRenderTargetView(t, nullptr, &back); drop(t); }
}
static IDXGIAdapter1 *fastest() {                         // the strongest graphics card, also when the screen is connected to another one
    IDXGIFactory1 *f = nullptr; IDXGIFactory6 *f6 = nullptr; IDXGIAdapter1 *a = nullptr; if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void **)&f))) return nullptr;
    if (SUCCEEDED(f->QueryInterface(__uuidof(IDXGIFactory6), (void **)&f6))) { if (FAILED(f6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), (void **)&a))) a = nullptr; drop(f6); }
    DXGI_ADAPTER_DESC1 d{}; if (a && (FAILED(a->GetDesc1(&d)) || d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) drop(a); drop(f); return a; }
bool render_init(HWND wnd, std::string &err) {
    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount = 2; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = wnd; sd.SampleDesc.Count = 1; sd.Windowed = TRUE;
    HRESULT h = E_FAIL; const D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
    if (IDXGIAdapter1 *card = fastest()) { sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; h = D3D11CreateDeviceAndSwapChain(card, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, fl, 3, D3D11_SDK_VERSION, &sd, &swap, &dev, nullptr, &ctx); drop(card); }
    for (auto eff : { DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_EFFECT_DISCARD }) for (auto drv : { D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP }) if (FAILED(h)) { sd.SwapEffect = eff; h = D3D11CreateDeviceAndSwapChain(nullptr, drv, nullptr, 0, fl, 3, D3D11_SDK_VERSION, &sd, &swap, &dev, nullptr, &ctx); }
    if (FAILED(h)) { char b[64]; snprintf(b, sizeof b, "Direct3D 11 (0x%08lx)", (unsigned long)h); err = b; return false; }
    IDXGIDevice1 *gd = nullptr; if (SUCCEEDED(dev->QueryInterface(__uuidof(IDXGIDevice1), (void **)&gd))) { gd->SetMaximumFrameLatency(1); IDXGIAdapter *ad = nullptr; DXGI_ADAPTER_DESC d{}; if (SUCCEEDED(gd->GetAdapter(&ad)) && SUCCEEDED(ad->GetDesc(&d))) { d.Description[127] = 0; render_card = d.Description; } drop(ad); drop(gd); }
    for (auto &c : clocks) { D3D11_QUERY_DESC q{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 }; dev->CreateQuery(&q, &c.off); q.Query = D3D11_QUERY_TIMESTAMP; dev->CreateQuery(&q, &c.a); if (!c.off || !c.a || FAILED(dev->CreateQuery(&q, &c.b))) c.b = nullptr; }
    IDXGIFactory *fac = nullptr; if (SUCCEEDED(swap->GetParent(__uuidof(IDXGIFactory), (void **)&fac))) { fac->MakeWindowAssociation(wnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES); drop(fac); }
    ID3DBlob *a = nullptr, *b = nullptr, *c = nullptr, *d = nullptr;
    if (!shader("blit_vs", "vs_4_0", &a, err) || !shader("blit_ps", "ps_4_0", &b, err) || !shader("hi_vs", "vs_4_0", &c, err) || !shader("hi_ps", "ps_4_0", &d, err)) return false;
    dev->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, &bvs); dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &bps);
    dev->CreateVertexShader(c->GetBufferPointer(), c->GetBufferSize(), nullptr, &hvs); dev->CreatePixelShader(d->GetBufferPointer(), d->GetBufferSize(), nullptr, &hps);
    D3D11_INPUT_ELEMENT_DESC il[] = { { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0 }, { "COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 8 }, { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 20 }, { "DEPTH", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 28 }, { "SCREEN", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 44 }, { "MODE", 0, DXGI_FORMAT_R32G32B32_UINT, 0, 52 }, { "EXTRA", 0, DXGI_FORMAT_R32G32_UINT, 0, 64 } };
    dev->CreateInputLayout(il, 6, c->GetBufferPointer(), c->GetBufferSize(), &lay); drop(a); drop(b); drop(c); drop(d);
    if (!shader("fx_vs", "vs_4_0", &a, err) || !shader("fx_ps", "ps_4_0", &b, err) || !shader("full_vs", "vs_4_0", &c, err)) return false;
    dev->CreateVertexShader(a->GetBufferPointer(), a->GetBufferSize(), nullptr, &xvs); dev->CreatePixelShader(b->GetBufferPointer(), b->GetBufferSize(), nullptr, &xps); dev->CreateVertexShader(c->GetBufferPointer(), c->GetBufferSize(), nullptr, &fvs);
    dev->CreateInputLayout(il, 7, a->GetBufferPointer(), a->GetBufferSize(), &xlay); drop(a); drop(b); drop(c);
    for (auto [name, ps] : { std::pair<const char *, ID3D11PixelShader **>{ "bright_ps", &p_bright }, { "down_ps", &p_down }, { "up_ps", &p_up }, { "final_ps", &p_final } }) { if (!shader(name, "ps_4_0", &d, err)) return false; dev->CreatePixelShader(d->GetBufferPointer(), d->GetBufferSize(), nullptr, ps); drop(d); }
    D3D11_BUFFER_DESC bd{}; bd.ByteWidth = 96; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; dev->CreateBuffer(&bd, nullptr, &cb0); bd.ByteWidth = 32; for (auto &c : cb1) dev->CreateBuffer(&bd, nullptr, &c); bd.ByteWidth = 560; dev->CreateBuffer(&bd, nullptr, &cb2); bd.ByteWidth = 80; dev->CreateBuffer(&bd, nullptr, &cb3);
    bd.ByteWidth = VMAX * sizeof(Vtx); bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; bd.Usage = D3D11_USAGE_DYNAMIC; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; dev->CreateBuffer(&bd, nullptr, &vb);
    D3D11_SAMPLER_DESC sm{}; sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; dev->CreateSamplerState(&sm, &lin);
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; dev->CreateRasterizerState(&rd, &rs); rd.ScissorEnable = TRUE; dev->CreateRasterizerState(&rd, &rs_clip);
    bl_none = blend(false, D3D11_BLEND_ONE, D3D11_BLEND_ZERO, D3D11_BLEND_OP_ADD); bl_alpha = blend(true, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_OP_ADD);
    bl_dual = blend(true, D3D11_BLEND_ONE, D3D11_BLEND_SRC1_COLOR, D3D11_BLEND_OP_ADD, D3D11_BLEND_SRC1_ALPHA); bl_sub = blend(true, D3D11_BLEND_ONE, D3D11_BLEND_ONE, D3D11_BLEND_OP_REV_SUBTRACT, D3D11_BLEND_ONE);
    bl_add = blend(true, D3D11_BLEND_ONE, D3D11_BLEND_ONE, D3D11_BLEND_OP_ADD, D3D11_BLEND_ONE);
    std::vector<u32> x(64 * 64);                           // crosshair: ring, cross and centre dot, dark outline
    for (int j = 0; j < 64; j++) for (int i = 0; i < 64; i++) { float px = std::fabs(i - 31.5f), py = std::fabs(j - 31.5f), rr = std::hypot(px, py), t = 1e9f;
        t = std::min(t, std::fabs(rr - 20) - 1.5f); t = std::min(t, rr - 2.f); t = std::min(t, std::max(px - 1.5f, std::fabs(py - 20) - 8.f)); t = std::min(t, std::max(py - 1.5f, std::fabs(px - 20) - 8.f));
        float in = std::clamp(0.5f - t, 0.f, 1.f), al = std::clamp(2.5f - t, 0.f, 1.f); u32 c8 = (u32)(in * 255), a8 = (u32)(al * 255); x[j * 64 + i] = c8 | c8 << 8 | c8 << 16 | a8 << 24; }
    bool ok = texture(FBW, FBH, DXGI_FORMAT_R8G8B8A8_UNORM, 0, t_low, s_low) && texture(1024, 1024, DXGI_FORMAT_R16_UINT, 0, t_vram, s_vram) && texture(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, 0, t_cross, s_cross, x.data(), 256);
    if (!ok || !lay || !hps || !xps || !xlay || !fvs || !p_final || !cb2 || !cb3 || !vb || !bl_dual) { err = "Direct3D 11 resources"; return false; }
    RECT r; GetClientRect(wnd, &r); render_resize(r.right, r.bottom); return back != nullptr;
}
bool render_set_height(int lines, bool wide) {
    hi.q.clear(); gpu_sink = nullptr; S = 0; ID3D11ShaderResourceView *n[2] = {}; ctx->PSSetShaderResources(0, 2, n); ctx->OMSetRenderTargets(0, nullptr, nullptr); drop(r_hi); drop(s_hi); drop(t_hi); drop(r_side); drop(s_side); drop(t_side);
    if (lines <= 240) return true; float s = lines / 240.f;
    if (!texture((int)(FBW * s), (int)(FBH * s), DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_BIND_RENDER_TARGET, t_hi, s_hi) || FAILED(dev->CreateRenderTargetView(t_hi, nullptr, &r_hi))) { drop(r_hi); drop(s_hi); drop(t_hi); return false; }
    if (wide && (!texture((int)(2 * SW * s), (int)(240 * s), DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_BIND_RENDER_TARGET, t_side, s_side) || FAILED(dev->CreateRenderTargetView(t_side, nullptr, &r_side)))) { drop(r_side); drop(s_side); drop(t_side); drop(r_hi); drop(s_hi); drop(t_hi); return false; }
    if (r_side) { const float black[4] = { 0, 0, 0, 0 }; ctx->ClearRenderTargetView(r_side, black); }
    S = s; hi.dirty.clear(); hi.dirty.push_back({ 0, 0, 1024, 1024 }); hi.direct(0, 0, FBW, FBH); hi.cl = { 0, 0, FBW, FBH }; gpu_sink = &hi; return true;
}
static void blit(ID3D11ShaderResourceView *s, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, float tw, float th, float sx, float sy, float r, float g, float b, float gap = 0, float edge = 0) {
    float k[24] = { x0 / win_w * 2 - 1, 1 - y0 / win_h * 2, x1 / win_w * 2 - 1, 1 - y1 / win_h * 2, u0, v0, u1, v1, std::min(u0, u1), std::min(v0, v1), std::max(u0, u1), std::max(v0, v1), tw, th, sx, sy, r, g, b, 1, gap, edge };
    ctx->UpdateSubresource(cb0, 0, nullptr, k, 0, 0); ctx->PSSetShaderResources(0, 1, &s); ctx->Draw(4, 0);
}
static void step(ID3D11PixelShader *ps, ID3D11RenderTargetView *to, int w, int h, ID3D11ShaderResourceView *from, int fw, int fh, float *k) {       // one full-screen pass
    ID3D11ShaderResourceView *none[3] = {}; ctx->PSSetShaderResources(0, 3, none); ctx->OMSetRenderTargets(1, &to, nullptr); D3D11_VIEWPORT vp{ 0, 0, (float)w, (float)h, 0, 1 }; ctx->RSSetViewports(1, &vp);
    k[0] = 1.f / w; k[1] = 1.f / h; k[2] = 1.f / fw; k[3] = 1.f / fh; ctx->UpdateSubresource(cb3, 0, nullptr, k, 0, 0); ctx->PSSetConstantBuffers(3, 1, &cb3); ctx->PSSetShader(ps, nullptr, 0); ctx->PSSetShaderResources(0, 1, &from);
    if (ps == p_final) ctx->PSSetShaderResources(2, 1, &glows[0].s); ctx->Draw(3, 0);
}
static void finish(const Picture &p, bool scene3d, int lines, float strips) {     // glow, film look, vignette, shake, scanlines: from "whole" to the window
    const float gh = p.game.bottom - p.game.top, on = scene3d ? scene.mix * p.dim : 0; static const float BLOOM[3] = { 0, .55f, 1.1f }, FILM[3] = { 0, .45f, .85f }, VIG[3] = { 0, .28f, .5f }, SHAKE[3] = { 0, .5f, 1 }, CRT[3] = { 0, .45f, .85f };
    const float kick = scene.shake * scene.shake * on, s = kick * SHAKE[effects.shake], t = (float)(cpu.cycles / (CPU_HZ / 60)); float k[20] = { 0, 0, 0, 0, (float)p.game.left, (float)p.game.top, (float)p.game.right, (float)p.game.bottom,
        BLOOM[effects.bloom] * on * (scene.flash ? .25f : 1), FILM[effects.film] * on, VIG[effects.vignette] * on, gh >= 2 * 240 ? CRT[p.scanlines] : 0, std::sin(t * 2.3f) * s * gh * .006f, std::cos(t * 3.1f) * s * gh * .006f, kick * SHAKE[effects.split] * .014f, on > 0 && lines ? p.game.top + gh * 40 / lines : 0, strips };
    ctx->VSSetShader(fvs, nullptr, 0); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->OMSetBlendState(bl_none, nullptr, ~0u); int n = 0;
    if (k[8] > 0) { for (int w = win_w, h = win_h; n < STEPS; n++) { w = std::max(1, w / 2); h = std::max(1, h / 2); if (h < 8 || w < 8 || !target(glows[n], w, h, DXGI_FORMAT_R11G11B10_FLOAT)) break; }
        if (n < 2) { n = 0; k[8] = 0; } for (int i = 0; i < n; i++) i ? step(p_down, glows[i].r, glows[i].w, glows[i].h, glows[i - 1].s, glows[i - 1].w, glows[i - 1].h, k) : step(p_bright, glows[0].r, glows[0].w, glows[0].h, whole.s, win_w, win_h, k);
        for (int i = n - 2; i >= 0; i--) { ctx->OMSetBlendState(i ? bl_add : bl_none, nullptr, ~0u); step(p_up, glows[i].r, glows[i].w, glows[i].h, glows[i + 1].s, glows[i + 1].w, glows[i + 1].h, k); } ctx->OMSetBlendState(bl_none, nullptr, ~0u); }
    step(p_final, back, win_w, win_h, whole.s, win_w, win_h, k); ID3D11ShaderResourceView *none[3] = {}; ctx->PSSetShaderResources(0, 3, none); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ctx->VSSetShader(bvs, nullptr, 0); ctx->PSSetShader(bps, nullptr, 0);
}
bool render_present(const Picture &p) {
    if (S) hi.flush(); clock_start(); if (!back) return true; Display d = gpu_display(); d.w = std::min(d.w, FBW); d.h = std::min(d.h, FBH);
    bool sides = p.side > 0 && gpu_side_level > 0 && d.w == 320 && d.y == 0 && d.x % 320 == 0 && d.x < 640;
    bool use_hi = S && d.x + d.w <= FBW && d.y + d.h <= FBH;
    if (!use_hi) { static std::vector<u32> px(FBW * FBH); for (int y = 0; y < d.h; y++) for (int x = 0; x < d.w; x++) { u16 v = vram[((d.y + y) & 1023) << 10 | ((d.x + x) & 1023)]; auto e = [](u32 c) { return c << 3 | c >> 2; }; px[y * FBW + x] = e(v & 31) | e(v >> 5 & 31) << 8 | e(v >> 10 & 31) << 16 | 0xff000000; }
        if (sides) for (int y = 0; y < 240; y++) for (int x = 0; x < 2 * WIDE_M; x++) { u16 v = wide_side[d.x / 320][y][x]; auto e = [](u32 c) { return c << 3 | c >> 2; }; px[y * FBW + 320 + x] = e(v & 31) | e(v >> 5 & 31) << 8 | e(v >> 10 & 31) << 16 | 0xff000000; }
        D3D11_BOX b{ 0, 0, 0, (UINT)(sides ? 320 + 2 * WIDE_M : d.w), (UINT)d.h, 1 }; ctx->OMSetRenderTargets(0, nullptr, nullptr); ctx->UpdateSubresource(t_low, 0, &b, px.data(), FBW * 4, 0); }
    if (p.ui && (p.ui_changed || !t_ui)) { int w = p.ui_at.right - p.ui_at.left, h = p.ui_at.bottom - p.ui_at.top; if (!t_ui || w != ui_w || h != ui_h) { ui_w = w; ui_h = h; texture(w, h, DXGI_FORMAT_B8G8R8A8_UNORM, 0, t_ui, s_ui); } if (t_ui) ctx->UpdateSubresource(t_ui, 0, nullptr, p.ui, w * 4, 0); }
    const bool scene3d = use_hi && effects.post() && scene.mix > 0, post = d.on && (p.scanlines || scene3d) && target(whole, win_w, win_h, DXGI_FORMAT_R8G8B8A8_UNORM); ID3D11RenderTargetView *to = post ? whole.r : back; if (!p.scanlines && !effects.post() && whole.r) { ctx->OMSetRenderTargets(0, nullptr, nullptr); drop(whole); for (auto &g : glows) drop(g); }
    ctx->OMSetRenderTargets(1, &to, nullptr); const float black[4] = { 0, 0, 0, 1 }; ctx->ClearRenderTargetView(to, black); D3D11_VIEWPORT vp{ 0, 0, (float)win_w, (float)win_h, 0, 1 }; ctx->RSSetViewports(1, &vp); ctx->RSSetState(rs);
    ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP); ctx->VSSetShader(bvs, nullptr, 0); ctx->PSSetShader(bps, nullptr, 0); ctx->VSSetConstantBuffers(0, 1, &cb0); ctx->PSSetConstantBuffers(0, 1, &cb0); ctx->PSSetSamplers(0, 1, &lin);
    float gw = p.game.right - p.game.left, gh = p.game.bottom - p.game.top; ctx->OMSetBlendState(bl_none, nullptr, ~0u);
    if (d.on) { if (use_hi) blit(s_hi, p.game.left, p.game.top, p.game.right, p.game.bottom, d.x * S, d.y * S, (d.x + d.w) * S, (d.y + d.h) * S, FBW * S, FBH * S, 0, 0, p.dim, p.dim, p.dim);
        else blit(s_low, p.game.left, p.game.top, p.game.right, p.game.bottom, 0, 0, d.w, d.h, FBW, FBH, p.smooth ? 0 : gw / d.w, p.smooth ? 0 : gh / d.h, p.dim, p.dim, p.dim);
        if (sides && (!use_hi || s_side)) for (int k = 0; k < 2; k++) {      // left and right strip, same scale as the picture
            float m = p.side * 320, wpx = p.side * gw, x0 = k ? p.game.right : p.game.left - wpx, x1 = x0 + wpx, l = p.dim * gpu_side_level, hh = std::min(d.h, 240), y1 = p.game.top + gh * hh / d.h;
            if (use_hi) { float u = d.x / 320 * SW + (k ? WIDE_M + 320 : WIDE_M - m); blit(s_side, x0, p.game.top, x1, y1, u * S, 0, (u + m) * S, hh * S, 2 * SW * S, 240 * S, 0, 0, l, l, l, !gpu_side_mend ? 0 : k ? -1 : 1, (d.x / 320 * SW + (k ? WIDE_M + 320 : WIDE_M)) * S); }
            else { float u = 320 + (k ? WIDE_M : WIDE_M - m); blit(s_low, x0, p.game.top, x1, y1, u, 0, u + m, hh, FBW, FBH, p.smooth ? 0 : gw / d.w, p.smooth ? 0 : gh / d.h, l, l, l); } } }
    if (post) finish(p, scene3d, d.h, sides ? gpu_side_level : 0);
    ctx->OMSetBlendState(bl_alpha, nullptr, ~0u);
    for (int i = 0; i < p.crosses; i++) { auto &c = p.cross[i]; blit(s_cross, c.x - c.size / 2, c.y - c.size / 2, c.x + c.size / 2, c.y + c.size / 2, 0, 0, 64, 64, 64, 64, 0, 0, c.r, c.g, c.b); }
    if (p.ui && s_ui) blit(s_ui, p.ui_at.left, p.ui_at.top, p.ui_at.right, p.ui_at.bottom, 0, 0, ui_w, ui_h, ui_w, ui_h, 0, 0, 1, 1, 1);
    clock_stop();
    HRESULT h = swap->Present(p.sync, 0); return h != DXGI_ERROR_DEVICE_REMOVED && h != DXGI_ERROR_DEVICE_RESET;
}
