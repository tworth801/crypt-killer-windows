// Operator settings, stored exactly where the arcade game keeps them.
#pragma once
#include "gq.h"
#ifdef _WIN32
typedef wchar_t EPATH;
#else
typedef char EPATH;
#endif
enum : int { EE_LIVES = 12, EE_DIFFICULTY = 16, EE_VIOLENT = 17, EE_FREE_PLAY = 18, EE_DEMO_SOUND = 23 };
int setting_get(int byte);
void setting_set(int byte, int value);   // also refreshes the game's checksum
bool eeprom_load(const EPATH *path);      // false when missing or corrupt
bool eeprom_save(const EPATH *path);
void eeprom_defaults();
// Changes a running game at once: patches its RAM copy as well. False = takes effect at the next start.
bool setting_apply_live(int byte, int value);
