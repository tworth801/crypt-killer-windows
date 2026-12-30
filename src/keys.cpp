#include "keys.h"
#include <algorithm>
#include <cwctype>
Bind binds[ACTIONS] = { { L"KeyShoot", L"Shoot", L"Mouse Left" }, { L"KeyReload", L"Reload", L"Mouse Right" }, { L"KeyStart1", L"Start, player 1", L"1" }, { L"KeyStart2", L"Start, player 2", L"2" }, { L"KeyStart3", L"Start, player 3", L"3" },
    { L"KeyCoin1", L"Insert coin, player 1", L"5" }, { L"KeyCoin2", L"Insert coin, player 2", L"6" }, { L"KeyCoin3", L"Insert coin, player 3", L"7" } };
// The names RecompLauncher uses too. The first name of a key is the one that is written; capitals and spaces do not matter.
static const struct { int vk; const wchar_t *name; } NAMES[] = {
    { VK_LBUTTON, L"Mouse Left" }, { VK_RBUTTON, L"Mouse Right" }, { VK_MBUTTON, L"Mouse Middle" }, { VK_XBUTTON1, L"Mouse 4" }, { VK_XBUTTON2, L"Mouse 5" }, { WHEEL_UP, L"Wheel Up" }, { WHEEL_DOWN, L"Wheel Down" },
    { VK_LBUTTON, L"Left Mouse" }, { VK_RBUTTON, L"Right Mouse" }, { VK_MBUTTON, L"Middle Mouse" }, { VK_LBUTTON, L"Mouse 1" }, { VK_RBUTTON, L"Mouse 2" }, { VK_MBUTTON, L"Mouse 3" },
    { VK_SPACE, L"Space" }, { VK_RETURN, L"Return" }, { VK_RETURN, L"Enter" }, { VK_TAB, L"Tab" }, { VK_BACK, L"Backspace" }, { VK_SHIFT, L"Shift" }, { VK_CONTROL, L"Ctrl" }, { VK_CONTROL, L"Control" }, { VK_MENU, L"Alt" }, { VK_CAPITAL, L"Caps Lock" },
    { VK_UP, L"Up" }, { VK_DOWN, L"Down" }, { VK_LEFT, L"Left" }, { VK_RIGHT, L"Right" }, { VK_INSERT, L"Insert" }, { VK_DELETE, L"Delete" }, { VK_HOME, L"Home" }, { VK_END, L"End" }, { VK_PRIOR, L"Page Up" }, { VK_NEXT, L"Page Down" },
    { VK_ADD, L"Numpad Add" }, { VK_SUBTRACT, L"Numpad Subtract" }, { VK_MULTIPLY, L"Numpad Multiply" }, { VK_DIVIDE, L"Numpad Divide" }, { VK_DECIMAL, L"Numpad Decimal" }, { VK_PAUSE, L"Pause" }, { VK_SCROLL, L"Scroll Lock" }, { VK_NUMLOCK, L"Num Lock" },
    { VK_OEM_1, L"Semicolon" }, { VK_OEM_PLUS, L"Equal" }, { VK_OEM_COMMA, L"Comma" }, { VK_OEM_MINUS, L"Minus" }, { VK_OEM_PERIOD, L"Period" }, { VK_OEM_2, L"Slash" }, { VK_OEM_3, L"Backquote" }, { VK_OEM_4, L"Bracket Left" }, { VK_OEM_5, L"Backslash" }, { VK_OEM_6, L"Bracket Right" }, { VK_OEM_7, L"Quote" }, { VK_OEM_102, L"Intl Backslash" } };
static std::wstring plain(const std::wstring &s) { std::wstring r; for (wchar_t c : s) if (!std::iswspace(c)) r += (wchar_t)std::towlower(c); return r; }
std::wstring key_name(int vk) {
    if ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z')) return std::wstring(1, (wchar_t)vk);
    if (vk >= VK_F1 && vk <= VK_F24) return L"F" + std::to_wstring(vk - VK_F1 + 1); if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return L"Numpad " + std::to_wstring(vk - VK_NUMPAD0);
    for (auto &n : NAMES) if (n.vk == vk) return n.name; return L"Key " + std::to_wstring(vk);
}
static int key_code(const std::wstring &name) {
    std::wstring s = plain(name); if (s.empty()) return 0; for (auto &n : NAMES) if (plain(n.name) == s) return n.vk;
    static std::vector<std::wstring> all; if (all.empty()) for (int k = 0; k < 256; k++) all.push_back(plain(key_name(k)));
    auto at = std::find(all.begin(), all.end(), s); if (at != all.end()) return (int)(at - all.begin()); return 0;
}
bool key_allowed(int vk) { return vk > 0 && vk < 255 && vk != VK_ESCAPE && vk != VK_F1 && vk != VK_F2 && vk != VK_F3 && vk != VK_F11 && vk != VK_LWIN && vk != VK_RWIN && vk != VK_APPS && vk != VK_SNAPSHOT && vk != VK_PROCESSKEY && vk != VK_PACKET; }
bool key_bound(int vk) { for (auto &b : binds) if (std::find(b.keys.begin(), b.keys.end(), vk) != b.keys.end()) return true; return false; }
void keys_parse(Bind &b, const std::wstring &text) {
    b.keys.clear(); if (plain(text).empty()) return;
    for (size_t i = 0; i <= text.size();) { size_t j = std::min(text.find(L'|', i), text.size()); int k = key_code(text.substr(i, j - i)); if (key_allowed(k) && std::find(b.keys.begin(), b.keys.end(), k) == b.keys.end()) b.keys.push_back(k); i = j + 1; }
    if (b.keys.empty() && text != b.def) keys_parse(b, b.def);
}
std::wstring keys_text(const Bind &b, const wchar_t *between) { std::wstring s; for (int k : b.keys) s += (s.empty() ? L"" : between) + key_name(k); return s; }
