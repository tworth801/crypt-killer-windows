// Loads the user's own dump: cryptklr.zip (or loose ROM files) and 420uaa04.chd.
#pragma once
#include <string>
bool media_load(const std::wstring &dir, std::wstring &error);
