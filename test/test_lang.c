/* Проверки языка: перевод надписей, выбор языка, «что нового» на двух языках.
   Сверку таблицы с кодом (у каждой надписи есть пара, нет лишних) делает
   tools/check_lang.py; здесь — то, что видно только в работе. */
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "../src/lang.h"
#include "../src/groups.h"
#include "../src/hotkey.h"
#include "../src/items.h"
#include "../src/apps.h"
#include "../src/search.h"
#include "../src/winsettings.h"
#include "../src/prefs.h"
#include "../src/settings.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static BOOL same(const wchar_t *a, const wchar_t *b) { return a && b && wcscmp(a, b) == 0; }

static BOOL has_cyrillic(const wchar_t *s)
{
    for (; *s; s++)
        if (*s >= 0x0400 && *s <= 0x04FF)
            return TRUE;
    return FALSE;
}

/* Вставки строки по порядку: «%s %d %%» → "sd%". Флаги и ширина не важны, важен тип. */
static void specs(const wchar_t *s, char *out, size_t cap)
{
    size_t n = 0;
    for (; *s; s++) {
        if (*s != L'%')
            continue;
        s++;
        while (*s && wcschr(L"-+ #0123456789.lhI", *s))
            s++;
        if (!*s)
            break;
        if (n + 1 < cap)
            out[n++] = (char)*s;
    }
    out[n] = 0;
}

static void test_lookup(void)
{
    const wchar_t *settings = L"Настройки", *unknown = L"Такой надписи в Полке нет";

    CHECK(lang_get() == LANG_RU, "the language is Russian until someone sets it");
    CHECK(TR(settings) == settings, "Russian: the text comes back as it is (the very same string)");

    lang_set(LANG_EN);
    CHECK(lang_get() == LANG_EN, "the language can be switched");
    CHECK(same(TR(settings), L"Settings"), "English: 'Настройки' -> 'Settings'");
    CHECK(same(TR(L"«%s» теперь на полке."), L"“%s” is now on the shelf."), "English: a text with an insert");
    CHECK(TR(unknown) == unknown, "a text without a pair is shown in Russian, not lost");
    CHECK(TR(NULL) == NULL, "no text -> no text (and no crash)");

    /* Список типов файлов: внутри нулевые символы, а в конце их два. */
    const wchar_t *filter = TR(L"Все файлы\0*.*\0");
    const wchar_t *mask = filter + lstrlenW(filter) + 1;
    CHECK(same(filter, L"All files") && same(mask, L"*.*") && mask[lstrlenW(mask) + 1] == 0,
          "a file-type list keeps its inner zeros in English");

    lang_set(LANG_RU);
    CHECK(TR(settings) == settings, "and back to Russian");
}

static void test_table(void)
{
    int count = lang_pair_count(), empty = 0, cyrillic = 0, inserts = 0;
    for (int i = 0; i < count; i++) {
        const wchar_t *ru = lang_pair_russian(i), *en = lang_pair_english(i);
        char a[32], b[32];
        if (!ru || !en || !ru[0] || !en[0]) {
            empty++;
            continue;
        }
        if (has_cyrillic(en)) {
            printf("  Russian letters left: pair %d\n", i);
            cyrillic++;
        }
        specs(ru, a, sizeof a);
        specs(en, b, sizeof b);
        if (strcmp(a, b)) {
            printf("  inserts differ: pair %d, '%s' vs '%s'\n", i, a, b);
            inserts++;
        }
    }
    CHECK(count > 200, "the table is there");
    CHECK(empty == 0, "no empty texts in the table");
    CHECK(cyrillic == 0, "no Russian letters left in English texts");
    CHECK(inserts == 0, "inserts (%s, %d) are the same and in the same order in both languages");
    CHECK(lang_pair_russian(-1) == NULL && lang_pair_english(count) == NULL, "out-of-range pair -> nothing");
}

/* Надписи, которые лежат в таблицах модулей, тоже переводятся — там, где их отдают. */
static void test_modules(void)
{
    lang_set(LANG_RU);
    CHECK(same(group_name(GROUP_GAMES), L"Игры") && same(hotkey_label(1), L"Ctrl+Alt+Пробел") &&
          same(search_section_title(SEC_FILES), L"Файлы и папки"), "Russian: group, hotkey, search section");
    lang_set(LANG_EN);
    CHECK(same(group_name(GROUP_GAMES), L"Games") && same(group_name(GROUP_CODE), L"Code") &&
          same(group_name(GROUP_OTHER), L"Other"), "English: group names");
    CHECK(same(hotkey_label(1), L"Ctrl+Alt+Space") && same(hotkey_label(3), L"No hotkey"), "English: hotkey names");
    CHECK(same(hotkey_label(0), L"Alt+`"), "a name with nothing to translate stays");
    CHECK(same(search_section_title(SEC_FILES), L"Files and folders") &&
          same(search_section_title(SEC_SETTINGS), L"Windows settings"), "English: search sections");
    lang_set(LANG_RU);
}

/* Первая строка «Настройки Windows» в поиске: как называется. */
static const wchar_t *first_setting(Search *s, const wchar_t *query)
{
    static ItemList items;
    static AppList apps;
    search_build(s, query, &items, &apps, NULL, FALSE);
    for (int i = 0; i < s->count; i++)
        if (s->rows[i].kind == ROW_SETTING)
            return s->rows[i].name;
    return L"";
}

static void test_windows_settings(void)
{
    int count, unnamed = 0;
    const WinSetting *all = winsettings_all(&count);
    static Search s;
    for (int i = 0; i < count; i++)
        if (!all[i].name[0] || !all[i].name_en[0] || has_cyrillic(all[i].name_en) || !all[i].words || !all[i].target[0])
            unnamed++;
    CHECK(count > 40 && unnamed == 0, "every Windows setting has a Russian and an English name");

    lang_set(LANG_RU);
    CHECK(same(first_setting(&s, L"звук"), L"Звук"), "Russian: 'звук' finds 'Звук'");
    CHECK(same(first_setting(&s, L"sound"), L"Звук"), "Russian: the English name finds it too");
    lang_set(LANG_EN);
    CHECK(same(first_setting(&s, L"sound"), L"Sound"), "English: 'sound' finds 'Sound'");
    CHECK(same(first_setting(&s, L"звук"), L"Sound"), "English: the Russian name finds it too");
    CHECK(same(first_setting(&s, L"task man"), L"Task Manager"), "English: 'task man' finds 'Task Manager'");
    lang_set(LANG_RU);
    search_free(&s);
}

static void test_choice(void)
{
    CHECK(lang_of_windows_id(MAKELANGID(LANG_RUSSIAN, SUBLANG_DEFAULT)) == LANG_RU, "Russian Windows -> Russian");
    CHECK(lang_of_windows_id(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US)) == LANG_EN, "English Windows -> English");
    CHECK(lang_of_windows_id(MAKELANGID(LANG_HEBREW, SUBLANG_DEFAULT)) == LANG_EN &&
          lang_of_windows_id(MAKELANGID(LANG_GERMAN, SUBLANG_DEFAULT)) == LANG_EN, "any other Windows -> English");
    CHECK(lang_from_choice(LANG_CHOICE_RUSSIAN) == LANG_RU && lang_from_choice(LANG_CHOICE_ENGLISH) == LANG_EN,
          "a chosen language wins over the language of Windows");
    Lang windows = lang_of_windows_id(GetUserDefaultUILanguage());
    CHECK(lang_from_choice(LANG_CHOICE_WINDOWS) == windows && lang_from_choice(99) == windows,
          "'same as Windows' (and a strange number) -> the language of Windows");

    /* Настройка: пока её нет в реестре, это видно — так отличают новую установку от старой. */
    settings_use_root(L"Software\\Polka.Test.Lang");
    settings_delete_root();
    CHECK(!pref_is_set(PREF_LANGUAGE) && pref_get(PREF_LANGUAGE) == LANG_CHOICE_WINDOWS,
          "no setting yet: 'not set', and the default is 'same as Windows'");
    pref_set(PREF_LANGUAGE, LANG_CHOICE_WINDOWS);
    CHECK(pref_is_set(PREF_LANGUAGE), "a stored 'same as Windows' counts as set");
    pref_set(PREF_LANGUAGE, LANG_CHOICE_ENGLISH);
    CHECK(pref_is_set(PREF_LANGUAGE) && pref_get(PREF_LANGUAGE) == LANG_CHOICE_ENGLISH, "English is stored");
    CHECK(pref_step(PREF_LANGUAGE, 1) == LANG_CHOICE_WINDOWS && pref_step(PREF_LANGUAGE, -1) == LANG_CHOICE_ENGLISH,
          "the choice goes round in both directions");
    settings_delete_root();
}

static void test_notes(void)
{
    wchar_t out[128], tiny[4];
    const wchar_t *both = L"— Английский язык\n— Мелочи\n||\n— English language\n— Small things\n";

    lang_set(LANG_RU);
    lang_notes(both, out, ARRAYSIZE(out));
    CHECK(same(out, L"— Английский язык\n— Мелочи"), "notes in two languages: Russian half, trimmed");
    lang_notes(L"Только по-русски", out, ARRAYSIZE(out));
    CHECK(same(out, L"Только по-русски"), "notes without a separator: the whole text");
    lang_notes(L"  || English only", out, ARRAYSIZE(out));
    CHECK(same(out, L"English only"), "no Russian half: show the English one rather than nothing");

    lang_set(LANG_EN);
    lang_notes(both, out, ARRAYSIZE(out));
    CHECK(same(out, L"— English language\n— Small things"), "notes in two languages: English half, trimmed");
    lang_notes(L"Только по-русски", out, ARRAYSIZE(out));
    CHECK(same(out, L"Только по-русски"), "English, but the notes are Russian only: show them");
    lang_notes(L"Русская часть ||   ", out, ARRAYSIZE(out));
    CHECK(same(out, L"Русская часть"), "no English half: show the Russian one rather than nothing");
    lang_notes(L"", out, ARRAYSIZE(out));
    CHECK(out[0] == 0, "empty notes stay empty");
    lang_notes(both, tiny, ARRAYSIZE(tiny));
    CHECK(lstrlenW(tiny) == 3, "a small buffer is not overrun");
    lang_set(LANG_RU);
}

int main(void)
{
    test_lookup();
    test_table();
    test_modules();
    test_windows_settings();
    test_choice();
    test_notes();
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
