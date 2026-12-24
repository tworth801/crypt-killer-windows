// Loads the user's own dump: cryptklr.zip (or loose ROM files) and 420uaa04.chd.
#pragma once
#include <string>
// rom and disk: the files to use; empty = look in dir. Returns 0, or the exit code for the launcher.
enum : int { NO_ROM = 20, NO_DISK = 21 };
int media_load(const std::wstring &dir, const std::wstring &rom, const std::wstring &disk, std::wstring &error);
