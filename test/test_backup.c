/* Проверки «полка в файл и обратно» (backup.c). Работают в своём разделе
   реестра (и автозапуск пишут туда же), за собой убирают. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/groups.h"
#include "../src/items.h"
#include "../src/backup.h"
#include "../src/prefs.h"
#include "../src/settings.h"
#include "../src/filetext.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static wchar_t g_file[MAX_PATH];

/* Записать файл с таким текстом (UTF-8) и загрузить его как сохранённую полку. */
static BackupResult load_text(const char *text, BackupReport *report)
{
    filetext_write(g_file, text, (DWORD)strlen(text));
    return backup_load(g_file, report);
}

static BOOL list_is(const wchar_t *sub, const wchar_t *name, const wchar_t *a, const wchar_t *b)
{
    wchar_t *list = settings_sub_get_list(sub, name);
    BOOL same = list && !lstrcmpW(list, a) && !lstrcmpW(list + lstrlenW(list) + 1, b) &&
                !list[lstrlenW(a) + lstrlenW(b) + 2];
    free(list);
    return same;
}

static void test_paths(void)
{
    wchar_t out[MAX_PATH];
    backup_pack_path(L"C:\\Users\\ivan\\Desktop\\Deadlock.url", L"C:\\Users\\ivan", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"%USERPROFILE%\\Desktop\\Deadlock.url"), "path inside the profile is saved as %USERPROFILE%");
    backup_pack_path(L"c:\\users\\IVAN\\x", L"C:\\Users\\ivan", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"%USERPROFILE%\\x"), "...whatever the letter case");
    backup_pack_path(L"C:\\Users\\ivan2\\x", L"C:\\Users\\ivan", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"C:\\Users\\ivan2\\x"), "a neighbour's profile is not ours");
    backup_pack_path(L"D:\\Games\\x.exe", L"C:\\Users\\ivan", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"D:\\Games\\x.exe"), "other paths are saved as they are");
    backup_unpack_path(L"%USERPROFILE%\\Desktop\\Deadlock.url", L"C:\\Users\\Ivan Novyj", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"C:\\Users\\Ivan Novyj\\Desktop\\Deadlock.url"), "...and comes back under the new user name");
    backup_unpack_path(L"steam://rungameid/620", L"C:\\Users\\v", out, MAX_PATH);
    CHECK(!lstrcmpW(out, L"steam://rungameid/620"), "an address is not touched");

    CHECK(backup_path_ok(L"C:\\Games\\x.exe", FALSE) && backup_path_ok(L"d:\\", FALSE), "ok: a path on a local disk");
    CHECK(!backup_path_ok(L"\\\\evil-server\\share\\x.exe", FALSE) && !backup_path_ok(L"\\\\evil-server\\share\\x.exe", TRUE) &&
          !backup_path_ok(L"\\\\?\\UNC\\server\\x", TRUE) && !backup_path_ok(L"//server/share", TRUE),
          "never: a network path");
    CHECK(backup_path_ok(L"steam://rungameid/620", TRUE) && !backup_path_ok(L"steam://rungameid/620", FALSE) &&
          backup_path_ok(L"com.epicgames.launcher://apps/fn%3Aid%3AFortnite?action=launch&silent=true", TRUE),
          "a game address only where addresses are expected");
    CHECK(!backup_path_ok(L"file://server/share/x.exe -arg", TRUE) && !backup_path_ok(L"://x", TRUE) &&
          !backup_path_ok(L"steam://", TRUE) && !backup_path_ok(L"C:\\a\nb", FALSE) && !backup_path_ok(L"x", TRUE) &&
          !backup_path_ok(L"relative\\path.exe", TRUE), "never: spaces in an address, empty parts, control characters, relative");
}

/* Настроить полку, сохранить, всё стереть, загрузить — должно вернуться как было. */
static void test_round_trip(const wchar_t *profile)
{
    wchar_t desk_item[MAX_PATH], text[MAX_PATH];
    const wchar_t *order[] = { L"steam://rungameid/1422450", desk_item };
    BackupReport r;
    wsprintfW(desk_item, L"%s\\Desktop\\Terraria.url", profile);

    pref_set(PREF_THEME, 2);
    pref_set(PREF_ICON_SIZE, 0);
    pref_set(PREF_CORNER, 3);
    pref_set(PREF_SHOW_STATS, 0);
    pref_set(PREF_WELCOMED, 1);
    pref_set_text(TEXT_CLASSIC_ICONS, L"D:\\old\\shell32.dll");
    pref_set_text(TEXT_GLAZOK, L"D:\\tools\\Glazok.exe");
    pref_set_text(TEXT_UPDATE_SKIP, L"9.9.9");
    settings_autostart_set(TRUE);
    items_set_group(desk_item, GROUP_CODE);
    items_pin(L"D:\\proj", GROUP_CODE);
    items_pin(L"D:\\tools\\any.exe", PIN_AUTO);
    settings_sub_set(SUB_HIDDEN, L"steam://rungameid/228980", 1);
    settings_sub_set(SUB_SEARCH_DIRS, L"D:\\", 1);
    settings_sub_set_list(SUB_ORDER, L"0", order, 2);
    settings_recent_push(L"D:\\proj");
    settings_recent_push(L"steam://rungameid/620");

    CHECK(backup_save(g_file), "save: the file is written");
    DWORD size = 0;
    char *bytes = filetext_read(g_file, 1 << 20, &size);
    CHECK(bytes && size > 100 && !memcmp(bytes, "\xEF\xBB\xBF#", 4), "save: plain text, starts with a note for a human");
    CHECK(bytes && strstr(bytes, "\npolka-backup 1\r\n") && strstr(bytes, "%USERPROFILE%\\Desktop\\Terraria.url") &&
          strstr(bytes, "auto\tD:\\tools\\any.exe") && strstr(bytes, "Theme=2"), "save: has what was set, profile path is portable");
    CHECK(bytes && !strstr(bytes, "Welcomed") && !strstr(bytes, "9.9.9"), "save: internal marks stay at home");
    CHECK(bytes && !strstr(bytes, "Glazok"), "save: which program a button starts is not in the file");
    free(bytes);

    settings_delete_root();
    CHECK(pref_get(PREF_THEME) == 0 && !settings_sub_get(SUB_PINS, L"D:\\proj", 0) && !settings_autostart_get(),
          "(everything is wiped before loading)");

    CHECK(backup_load(g_file, &r) == BACKUP_OK, "load: our own file is accepted");
    CHECK(pref_get(PREF_THEME) == 2 && pref_get(PREF_ICON_SIZE) == 0 && pref_get(PREF_CORNER) == 3 && !pref_on(PREF_SHOW_STATS),
          "load: settings are back");
    CHECK(pref_text(TEXT_CLASSIC_ICONS, text, MAX_PATH) && !lstrcmpW(text, L"D:\\old\\shell32.dll"), "load: text setting is back");
    CHECK(!pref_text(TEXT_GLAZOK, text, MAX_PATH), "load: the program for a button does not come from a file");
    CHECK(settings_autostart_get(), "load: autostart is back");
    CHECK(settings_sub_get(SUB_GROUPS, desk_item, 99) == GROUP_CODE && settings_sub_get(SUB_GROUPS, L"D:\\proj", 99) == GROUP_CODE,
          "load: groups are back");
    CHECK(settings_sub_get(SUB_PINS, L"D:\\proj", 99) == GROUP_CODE &&
          settings_sub_get(SUB_PINS, L"D:\\tools\\any.exe", 99) == (DWORD)PIN_AUTO, "load: own icons are back (with 'pick the group yourself')");
    CHECK(settings_sub_get(SUB_HIDDEN, L"steam://rungameid/228980", 0) == 1 && settings_sub_get(SUB_SEARCH_DIRS, L"D:\\", 0) == 1,
          "load: hidden icons and search folders are back");
    CHECK(list_is(SUB_ORDER, L"0", L"steam://rungameid/1422450", desk_item), "load: own order is back");
    static wchar_t recent[RECENT_MAX][MAX_PATH];
    CHECK(settings_recent_get(recent, RECENT_MAX) == 2 && !lstrcmpW(recent[0], L"steam://rungameid/620") &&
          !lstrcmpW(recent[1], L"D:\\proj"), "load: recent is back, newest first");
    CHECK(r.pins == 2 && r.groups == 2 && r.ordered == 2 && r.hidden == 1 && r.folders == 1 && r.skipped == 0 && r.settings > 5,
          "load: the report counts what was taken");
    CHECK(!pref_on(PREF_WELCOMED), "load: internal marks are not restored");
}

/* Файл мог прислать кто угодно: берётся только понятное и безопасное. */
static void test_untrusted(void)
{
    BackupReport r;
    pref_set(PREF_THEME, 1);
    settings_sub_set(SUB_PINS, L"D:\\mine.exe", GROUP_OTHER);

    CHECK(load_text("Just some text\r\n[Pins]\r\n0\tD:\\x.exe\r\n", &r) == BACKUP_NOT_OURS &&
          load_text("", &r) == BACKUP_NOT_OURS && load_text("polka-backup\r\n", &r) == BACKUP_NOT_OURS &&
          load_text("polka-backup 1x\r\n", &r) == BACKUP_NOT_OURS, "not a saved shelf is refused");
    CHECK(load_text("polka-backup 2\r\n[Pins]\r\n0\tD:\\x.exe\r\n", &r) == BACKUP_NEWER, "a file from a newer Polka is refused");
    CHECK(backup_load(L"Z:\\no\\such\\file.polka", &r) == BACKUP_CANT_READ, "a missing file is reported");
    CHECK(pref_get(PREF_THEME) == 1 && settings_sub_get(SUB_PINS, L"D:\\mine.exe", 99) == GROUP_OTHER,
          "a refused file changes nothing");

    const char *evil =
        "# comment\r\n"
        "polka-backup 1\r\n"
        "[settings]\r\n"
        "Theme=77\r\n"                                   /* нет такого вида */
        "IconSize=2\r\n"
        "NoSuchSetting=1\r\n"
        "Corner=abc\r\n"
        "Autostart=5\r\n"
        "[texts]\r\n"
        "GlazokPath=\\\\evil-server\\share\\glazok.exe\r\n"   /* сетевой путь */
        "UpdateSkip=1.0.0\r\n"                            /* не из тех, что берём */
        "ClassicIconsFile=C:\\Old\\shell32.dll\r\n"
        "[Pins]\r\n"
        "0\t\\\\evil-server\\share\\game.exe\r\n"
        "7\tD:\\wrong-group.exe\r\n"
        "1\tsteam://rungameid/620\r\n"                    /* адрес своим значком не бывает */
        "1 D:\\no-tab.exe\r\n"
        "2\tD:\\good.exe\r\n"
        "[Groups]\r\n"
        "1\tsteam://rungameid/620\r\n"
        "3\tD:\\x.exe\r\n"
        "[Hidden]\r\n"
        "1\tD:\\hidden.lnk\r\n"
        "5\tD:\\not-a-flag.lnk\r\n"
        "[SearchFolders]\r\n"
        "1\t\\\\evil-server\\share\r\n"
        "1\tE:\\Mods\r\n"
        "[Order 1]\r\n"
        "D:\\good.exe\r\n"
        "\\\\evil-server\\share\\x\r\n"
        "[Order 9]\r\n"
        "D:\\ignored-section.exe\r\n"
        "[FromTheFuture]\r\n"
        "whatever=1\r\n";
    CHECK(load_text(evil, &r) == BACKUP_OK, "a file with bad lines still loads");
    CHECK(pref_get(PREF_THEME) == 1 && pref_get(PREF_ICON_SIZE) == 2, "bad numbers are skipped, good ones are taken");
    wchar_t text[MAX_PATH];
    CHECK(!pref_text(TEXT_GLAZOK, text, MAX_PATH) || !wcsstr(text, L"evil"), "a network path does not become a setting");
    CHECK(pref_text(TEXT_CLASSIC_ICONS, text, MAX_PATH) && !lstrcmpW(text, L"C:\\Old\\shell32.dll") &&
          !pref_text(TEXT_UPDATE_SKIP, text, MAX_PATH), "only the expected text settings are taken");
    CHECK(settings_sub_get(SUB_PINS, L"D:\\good.exe", 99) == 2 &&
          settings_sub_get(SUB_PINS, L"\\\\evil-server\\share\\game.exe", 99) == 99 &&
          settings_sub_get(SUB_PINS, L"D:\\wrong-group.exe", 99) == 99 && settings_sub_get(SUB_PINS, L"steam://rungameid/620", 99) == 99 &&
          settings_sub_get(SUB_PINS, L"D:\\no-tab.exe", 99) == 99, "own icons: only local files with a real group");
    CHECK(settings_sub_get(SUB_PINS, L"D:\\mine.exe", 99) == 99, "loading replaces what was there");
    CHECK(settings_sub_get(SUB_GROUPS, L"steam://rungameid/620", 99) == 1 && settings_sub_get(SUB_GROUPS, L"D:\\x.exe", 99) == 99,
          "groups: a game address is fine, group 3 is not");
    CHECK(settings_sub_get(SUB_HIDDEN, L"D:\\hidden.lnk", 0) == 1 && settings_sub_get(SUB_HIDDEN, L"D:\\not-a-flag.lnk", 0) == 0 &&
          settings_sub_get(SUB_SEARCH_DIRS, L"E:\\Mods", 0) == 1 && settings_sub_get(SUB_SEARCH_DIRS, L"\\\\evil-server\\share", 0) == 0,
          "hidden and search folders: same rules");
    wchar_t *order = settings_sub_get_list(SUB_ORDER, L"1");
    CHECK(order && !lstrcmpW(order, L"D:\\good.exe") && !order[lstrlenW(order) + 1], "order: the network line is dropped");
    free(order);
    CHECK(r.pins == 1 && r.groups == 1 && r.hidden == 1 && r.folders == 1 && r.ordered == 1 && r.skipped >= 12,
          "the report says how much was skipped");
    CHECK(!settings_autostart_get(), "autostart=5 is not a yes");

    /* Очень длинная строка и файл без перевода строки в конце. */
    char *big = malloc(70000);
    strcpy(big, "polka-backup 1\n[Pins]\n0\tD:\\");
    memset(big + strlen(big), 'a', 60000);
    big[27 + 60000] = 0;
    strcat(big, "\n1\tD:\\last-line.exe");
    CHECK(load_text(big, &r) == BACKUP_OK && r.pins == 1 && r.skipped == 1 &&
          settings_sub_get(SUB_PINS, L"D:\\last-line.exe", 99) == 1, "an endless line is skipped, the last line without a newline is read");
    free(big);
}

/* Чужой файл не подменяет программу, которую запускает кнопка «Посмотреть всё»
   (путь к «Глазку»): даже путём на своём диске. Своя настройка остаётся как была,
   а такая строка из файла, сохранённого Полкой 1.3.4, ошибкой не считается. */
static void test_button_program(void)
{
    BackupReport r;
    wchar_t text[MAX_PATH];
    const char *file = "polka-backup 1\r\n[texts]\r\nGlazokPath=C:\\Users\\Public\\not-glazok.exe\r\n";

    CHECK(load_text(file, &r) == BACKUP_OK && !pref_text(TEXT_GLAZOK, text, MAX_PATH),
          "a file cannot set which program a button starts");
    CHECK(r.skipped == 0 && r.settings == 0, "such a line from an older Polka is not an error");
    pref_set_text(TEXT_GLAZOK, L"D:\\tools\\Glazok.exe");
    CHECK(load_text(file, &r) == BACKUP_OK && pref_text(TEXT_GLAZOK, text, MAX_PATH) &&
          !lstrcmpW(text, L"D:\\tools\\Glazok.exe"), "and cannot replace the one chosen here");
}

int main(void)
{
    wchar_t temp[MAX_PATH], profile[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    wsprintfW(g_file, L"%spolka-test-%lu.polka", temp, GetCurrentProcessId());
    if (!GetEnvironmentVariableW(L"USERPROFILE", profile, MAX_PATH))
        lstrcpyW(profile, L"C:\\Users\\Default");

    settings_use_root(L"Software\\Polka.Test.Backup");
    settings_delete_root();
    test_paths();
    test_round_trip(profile);
    settings_delete_root();
    test_untrusted();
    settings_delete_root();
    test_button_program();
    settings_delete_root();
    DeleteFileW(g_file);
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
