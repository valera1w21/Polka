#include "prefs.h"
#include "settings.h"
#include "trigger.h"
#include "lang.h"

_Static_assert(CORNER_COUNT == CORNER_BOTTOM_RIGHT + 1, "углов — столько же, сколько в Corner");
_Static_assert(LANGUAGE_COUNT == LANG_CHOICE_COUNT, "выборов языка — столько же, сколько в lang.h");

typedef struct {
    const wchar_t *name;      /* имя в реестре — не менять, иначе у всех сбросится настройка */
    DWORD          fallback;  /* по умолчанию */
    DWORD          count;     /* сколько вариантов (у «да/нет» — 2) */
} PrefInfo;

static const PrefInfo kPrefs[PREF_COUNT] = {
    [PREF_THEME]         = { L"Theme",                 0, THEME_COUNT },
    [PREF_ICON_SIZE]     = { L"IconSize",              1, ICON_SIZE_COUNT },
    [PREF_GAME_PICTURES] = { L"GamePictures",          0, 2 },
    [PREF_HOTKEY]        = { L"Hotkey",                0, HOTKEY_COUNT },
    [PREF_CORNER]        = { L"Corner",                CORNER_TOP_LEFT, CORNER_COUNT },
    [PREF_CORNER_DELAY]  = { L"CornerDelay",           1, CORNER_DELAY_COUNT },
    [PREF_HIDE_ICONS]    = { L"HideDesktopIcons",      1, 2 },
    [PREF_SHOW_STATS]    = { L"ShowComputerLoad",      1, 2 },
    [PREF_QUIET_GAMES]   = { L"QuietInGames",          1, 2 },
    [PREF_SEARCH_CALC]   = { L"SearchCalculator",      1, 2 },
    [PREF_SEARCH_WINSET] = { L"SearchWindowsSettings", 1, 2 },
    [PREF_UPDATE_AUTO]   = { L"UpdateCheck",           1, 2 },
    [PREF_WELCOMED]      = { L"Welcomed",              0, 2 },
    [PREF_OTHER_GAMES]   = { L"OtherLauncherGames",    1, 2 },
    [PREF_LANGUAGE]      = { L"Language",              LANG_CHOICE_WINDOWS, LANGUAGE_COUNT },
};

static const wchar_t *const kTextPrefs[TEXT_PREF_COUNT] = {
    [TEXT_CLASSIC_ICONS] = L"ClassicIconsFile",
    [TEXT_UPDATE_SKIP]   = L"UpdateSkip",
    [TEXT_UPDATE_SEEN]   = L"UpdateSeen",
    [TEXT_GLAZOK]        = L"GlazokPath",
};

DWORD pref_get(Pref p)
{
    const PrefInfo *info = &kPrefs[p];
    DWORD value = settings_get(info->name, info->fallback);
    return value < info->count ? value : info->fallback;
}

BOOL pref_on(Pref p) { return pref_get(p) != 0; }

void pref_set(Pref p, DWORD value)
{
    if (value < kPrefs[p].count)
        settings_set(kPrefs[p].name, value);
}

void pref_toggle(Pref p) { pref_set(p, pref_on(p) ? 0 : 1); }

DWORD pref_step(Pref p, int step)
{
    int count = (int)kPrefs[p].count;
    int next = ((int)pref_get(p) + step % count + count) % count;
    pref_set(p, (DWORD)next);
    return (DWORD)next;
}

/* Такого числа настройка хранить не может — значит, вернулось именно «в реестре пусто». */
BOOL pref_is_set(Pref p) { return settings_get(kPrefs[p].name, kPrefs[p].count) != kPrefs[p].count; }

const wchar_t *pref_name(Pref p)  { return kPrefs[p].name; }
DWORD          pref_count(Pref p) { return kPrefs[p].count; }

const wchar_t *pref_text_name(TextPref p) { return kTextPrefs[p]; }
BOOL pref_text(TextPref p, wchar_t *out, DWORD cap) { return settings_get_text(kTextPrefs[p], out, cap); }
void pref_set_text(TextPref p, const wchar_t *text) { settings_set_text(kTextPrefs[p], text); }
