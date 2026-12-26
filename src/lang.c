#include "lang.h"
#include <wchar.h>
#include <strsafe.h>

typedef struct { const wchar_t *russian, *english; } Pair;

static const Pair kEnglish[] = {
#include "lang_en.h"
};

#define PAIR_COUNT ((int)(sizeof kEnglish / sizeof kEnglish[0]))

static volatile LONG g_lang = LANG_RU;

void lang_set(Lang lang) { InterlockedExchange(&g_lang, lang == LANG_EN ? LANG_EN : LANG_RU); }
Lang lang_get(void) { return (Lang)g_lang; }

Lang lang_of_windows_id(LANGID id)
{
    return PRIMARYLANGID(id) == LANG_RUSSIAN ? LANG_RU : LANG_EN;   /* LANG_RUSSIAN — номер языка у Windows */
}

Lang lang_from_choice(DWORD choice)
{
    switch (choice) {
    case LANG_CHOICE_RUSSIAN: return LANG_RU;
    case LANG_CHOICE_ENGLISH: return LANG_EN;
    default:                  return lang_of_windows_id(GetUserDefaultUILanguage());
    }
}

/* Надписей несколько сотен, и ищем мы простым перебором: это доли микросекунды на
   надпись, зато ни подготовки, ни общей памяти — можно звать из любого потока. */
const wchar_t *lang_text(const wchar_t *russian)
{
    if (!russian || g_lang == LANG_RU)
        return russian;
    for (int i = 0; i < PAIR_COUNT; i++)
        if (kEnglish[i].russian[0] == russian[0] && wcscmp(kEnglish[i].russian, russian) == 0)
            return kEnglish[i].english;
    return russian;
}

/* Кусок текста без пробелов и переводов строк по краям. */
static void copy_trimmed(const wchar_t *from, const wchar_t *to, wchar_t *out, size_t cap)
{
    while (from < to && (*from == L' ' || *from == L'\n' || *from == L'\r' || *from == L'\t'))
        from++;
    while (to > from && (to[-1] == L' ' || to[-1] == L'\n' || to[-1] == L'\r' || to[-1] == L'\t'))
        to--;
    StringCchCopyNW(out, cap, from, (size_t)(to - from));
}

void lang_notes(const wchar_t *notes, wchar_t *out, size_t cap)
{
    const wchar_t *end = notes + lstrlenW(notes);
    const wchar_t *bar = wcsstr(notes, L"||");
    if (cap == 0)
        return;
    if (!bar) {
        copy_trimmed(notes, end, out, cap);
        return;
    }
    BOOL english = g_lang == LANG_EN;
    if (english)
        copy_trimmed(bar + 2, end, out, cap);
    else
        copy_trimmed(notes, bar, out, cap);
    if (!out[0])                                     /* своей половины нет — покажем другую */
        copy_trimmed(english ? notes : bar + 2, english ? bar : end, out, cap);
}

int lang_pair_count(void) { return PAIR_COUNT; }
const wchar_t *lang_pair_russian(int index) { return index >= 0 && index < PAIR_COUNT ? kEnglish[index].russian : NULL; }
const wchar_t *lang_pair_english(int index) { return index >= 0 && index < PAIR_COUNT ? kEnglish[index].english : NULL; }
