// Which keys and mouse buttons do what in the game. Kept in cryptkiller.ini, for example KeyStart1=1|Space.
#pragma once
#include <windows.h>
#include <string>
#include <vector>
// A key is its Windows virtual key code. Mouse buttons have one too; the wheel gets two codes that Windows does not use.
constexpr int WHEEL_UP = 0x0E, WHEEL_DOWN = 0x0F;
enum Action { A_SHOOT, A_RELOAD, A_START, A_COIN = A_START + 3, ACTIONS = A_COIN + 3 };      // start and coin: one for each player
struct Bind { const wchar_t *ini, *label, *def; std::vector<int> keys; };
extern Bind binds[ACTIONS];
constexpr int MAX_KEYS = 2;                               // that the menu sets for one action. The ini file may hold more
void keys_parse(Bind &b, const std::wstring &text);       // empty = no key. Nothing readable = the default
std::wstring keys_text(const Bind &b, const wchar_t *between);
std::wstring key_name(int vk);
bool key_allowed(int vk);                                 // false for the program's own keys and keys that games cannot use
bool key_bound(int vk);
