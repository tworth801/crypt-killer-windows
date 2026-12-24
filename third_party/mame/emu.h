// Minimal stand-in for MAME's emu.h, enough to build gte.cpp.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <algorithm>
#define ATTR_PRINTF(a, b)
union PAIR {
    struct { uint8_t l, h, h2, h3; } b; struct { uint16_t l, h; } w;
    struct { int8_t l, h, h2, h3; } sb; struct { int16_t l, h; } sw;
    uint32_t d; int32_t sd;
};
namespace util { inline int64_t sext(int64_t v, int bits) { return (int64_t)((uint64_t)v << (64 - bits)) >> (64 - bits); } }
template <class... A> inline void logerror(A...) {}
template <class... A> inline void popmessage(A...) {}
