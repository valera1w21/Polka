#include "hotkey.h"
#include "prefs.h"
#include "lang.h"

static const struct { UINT mods; UINT vk; const wchar_t *label; } kHotkeys[] = {
    { MOD_ALT, VK_OEM_3, L"Alt+`" },
    { MOD_CONTROL | MOD_ALT, VK_SPACE, TR_LATER(L"Ctrl+Alt+Пробел") },
    { MOD_CONTROL | MOD_WIN | MOD_ALT, VK_SPACE, TR_LATER(L"Ctrl+Win+Alt+Пробел") },
    { 0, 0, TR_LATER(L"Без горячей клавиши") },
};
_Static_assert(sizeof kHotkeys / sizeof kHotkeys[0] == HOTKEY_COUNT, "HOTKEY_COUNT в prefs.h — столько же сочетаний");

static DWORD clamp(DWORD index) { return index < HOTKEY_COUNT ? index : 0; }

const wchar_t *hotkey_label(DWORD index) { return TR(kHotkeys[clamp(index)].label); }
BOOL hotkey_is_none(DWORD index) { return kHotkeys[clamp(index)].vk == 0; }

BOOL hotkey_register(HWND hwnd, int id, DWORD index)
{
    index = clamp(index);
    UnregisterHotKey(hwnd, id);
    if (hotkey_is_none(index))
        return TRUE;
    return RegisterHotKey(hwnd, id, kHotkeys[index].mods | MOD_NOREPEAT, kHotkeys[index].vk);
}
