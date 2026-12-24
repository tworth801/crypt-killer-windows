#pragma once
#include "gq.h"
extern u8 snd_rom[0x80000], pcm_rom[0x400000];
extern std::vector<s16> audio_out;   // interleaved stereo, 48 kHz
extern int snd_reverb;                // effects chip in the mix: 0 off, 1 as on the board, 2 and 3 louder
bool snd_dsp_warned();
u32 snd_pc();
