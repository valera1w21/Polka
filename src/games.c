#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wctype.h>
#include <stdlib.h>
#include "games.h"
#include "groups.h"
#include "json.h"
#include "settings.h"
#include "filetext.h"
#include "fileicon.h"
#include "text.h"
#include "lang.h"

#define MAX_PER_LAUNCHER 300          /* больше игр у одного лаунчера не читаем */
#define MANIFEST_MAX     (1u << 20)   /* запись Epic об одной игре — килобайты; мегабайт — с запасом */
#define EPIC_SCHEME      L"com.epicgames.launcher://"
#define UBISOFT_SCHEME   L"uplay://launch/"

static volatile LONG g_enabled = 1;   /* меняет поток окна, читает перечитывание в фоне */

void games_set_enabled(BOOL on) { InterlockedExchange(&g_enabled, on != 0); }

const wchar_t *games_launcher(const Item *item)
{
    static const struct { const wchar_t *kind, *name; } kLaunchers[] = {
        { L"EPIC", L"Epic Games" }, { L"GOG", L"GOG" }, { L"UBI", L"Ubisoft Connect" }, { L"RIOT", L"Riot Games" },
    };
    for (size_t i = 0; i < ARRAYSIZE(kLaunchers); i++)
        if (lstrcmpW(item->kind, kLaunchers[i].kind) == 0)
            return kLaunchers[i].name;
    return TR(L"Игра");
}

/* ---------- Общее: та же ли это игра, добавить игру ---------- */

/* Только буквы и цифры, маленькими: так сравниваются названия. */
static void plain_name(const wchar_t *name, wchar_t *out, size_t cap)
{
    size_t n = 0;
    for (; *name && n + 1 < cap; name++)
        if (IsCharAlphaNumericW(*name))
            out[n++] = *name;
    out[n] = 0;
    CharLowerBuffW(out, (DWORD)n);
}

BOOL games_same_name(const wchar_t *a, const wchar_t *b)
{
    wchar_t pa[128], pb[128];
    plain_name(a, pa, ARRAYSIZE(pa));
    plain_name(b, pb, ARRAYSIZE(pb));
    return pa[0] && lstrcmpW(pa, pb) == 0;
}

static BOOL same_text(const wchar_t *a, const wchar_t *b) { return a[0] && b[0] && lstrcmpiW(a, b) == 0; }

/* Ярлык ведёт на эту игру через её лаунчер: адрес того же лаунчера с номером этой
   игры. Номер должен стоять в адресе целиком — после «/» или «:» («%3A»), а не
   быть хвостом чужого номера. */
static BOOL launcher_link(const wchar_t *target, const GameFound *g)
{
    if (!g->scheme || !g->needle[0] || !StrStrIW(target, g->scheme))
        return FALSE;
    for (const wchar_t *at = target; (at = StrStrIW(at, g->needle)) != NULL; at++)
        if (at > target && (at[-1] == L'/' || at[-1] == L':' || (at - target >= 3 && StrCmpNIW(at - 3, L"%3A", 3) == 0)))
            return TRUE;
    return FALSE;
}

BOOL games_listed(const ItemList *list, const GameFound *g)
{
    for (int i = 0; i < list->count; i++) {
        const Item *it = &list->items[i];
        if (same_text(it->path, g->launch))
            return TRUE;                          /* ровно это уже есть */
        if (it->source == SRC_GAME && games_same_name(it->name, g->name))
            return TRUE;                          /* та же игра уже найдена у другого лаунчера */
        if (it->source != SRC_DESKTOP && it->source != SRC_PIN)
            continue;                             /* игры Steam и свежее из Загрузок по имени не сравниваем */
        /* Папка или документ с таким же именем — не ярлык игры. */
        BOOL launchable = it->type != TYPE_FOLDER && it->type != TYPE_DOCUMENT;
        if ((launchable && games_same_name(it->name, g->name)) || same_text(it->target, g->launch) ||
            same_text(it->target, g->exe) || same_text(it->path, g->exe) || launcher_link(it->target, g))
            return TRUE;                          /* на полке уже лежит её ярлык */
    }
    return FALSE;
}

/* Свой диск: «C:\…». Сетевые пути («\\сервер\…») не трогаем вовсе: даже простая
   проверка такого файла отдаёт чужому серверу имя пользователя Windows. */
static BOOL local_path(const wchar_t *path)
{
    return iswalpha(path[0]) && path[0] < 128 && path[1] == L':' && path[2] == L'\\' && !PathIsNetworkPathW(path);
}

static BOOL exists(const wchar_t *path)
{
    return path[0] && local_path(path) && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static BOOL is_folder(const wchar_t *path)
{
    DWORD attrs = local_path(path) ? GetFileAttributesW(path) : INVALID_FILE_ATTRIBUTES;
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

static void to_backslashes(wchar_t *path)
{
    for (; *path; path++)
        if (*path == L'/')
            *path = L'\\';
}

static int own_icon_of(const wchar_t *file)
{
    SHFILEINFOW info;
    ZeroMemory(&info, sizeof info);
    return exists(file) && SHGetFileInfoW(file, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : -1;
}

static BOOL add_game(ItemList *list, const GameFound *g)
{
    if (!g->name[0] || !g->launch[0] || settings_sub_get(SUB_HIDDEN, g->launch, 0) || games_listed(list, g))
        return FALSE;
    Item *item = items_push(list);
    if (!item)
        return FALSE;
    StringCchCopyW(item->path, MAX_PATH, g->launch);
    StringCchCopyW(item->name, ARRAYSIZE(item->name), g->name);
    text_strip_bidi(item->name);
    StringCchCopyW(item->kind, ARRAYSIZE(item->kind), g->kind);
    item->source = SRC_GAME;
    item->type = TYPE_GAME;

    /* Значок — программы игры; нет её — ярлыка, которым игра запускается; нет и его — общий. */
    int icon = own_icon_of(g->exe);
    if (icon < 0 && !wcsstr(g->launch, L"://"))
        icon = own_icon_of(g->launch);
    item->own_icon = icon >= 0;
    item->icon = icon >= 0 ? icon : fileicon_by_type(L"game.exe", FILE_ATTRIBUTE_NORMAL);

    DWORD saved = settings_sub_get(SUB_GROUPS, item->path, (DWORD)-1);
    item->group = saved < GROUP_COUNT ? (int)saved : GROUP_GAMES;
    return TRUE;
}

/* ---------- Реестр HKLM: лаунчеры пишут в 32-битную часть, но смотрим обе ---------- */

static const REGSAM kViews[] = { KEY_WOW64_32KEY, KEY_WOW64_64KEY };

static BOOL key_text(HKEY key, const wchar_t *value, wchar_t *out, DWORD cap)
{
    DWORD size = cap * (DWORD)sizeof(wchar_t);
    out[0] = 0;
    /* RRF_RT_REG_SZ берёт и строки с переменными вроде %ProgramFiles% — Windows сама их раскрывает. */
    return RegGetValueW(key, NULL, value, RRF_RT_REG_SZ, NULL, out, &size) == ERROR_SUCCESS && out[0];
}

static BOOL hklm_text(const wchar_t *path, const wchar_t *value, wchar_t *out, DWORD cap)
{
    out[0] = 0;
    for (size_t v = 0; v < ARRAYSIZE(kViews); v++) {
        HKEY key;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_QUERY_VALUE | kViews[v], &key) != ERROR_SUCCESS)
            continue;
        BOOL found = key_text(key, value, out, cap);
        RegCloseKey(key);
        if (found)
            return TRUE;
    }
    return FALSE;
}

typedef void (*SubkeyFn)(ItemList *list, HKEY key, const wchar_t *name);

/* Позвать fn для каждого подраздела: у GOG и Ubisoft на каждую игру — свой подраздел. */
static void each_subkey(const wchar_t *path, SubkeyFn fn, ItemList *list)
{
    for (size_t v = 0; v < ARRAYSIZE(kViews); v++) {
        HKEY root;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, path, 0, KEY_ENUMERATE_SUB_KEYS | kViews[v], &root) != ERROR_SUCCESS)
            continue;
        for (DWORD i = 0; i < MAX_PER_LAUNCHER; i++) {
            wchar_t name[128];
            DWORD len = ARRAYSIZE(name);
            HKEY sub;
            LONG r = RegEnumKeyExW(root, i, name, &len, NULL, NULL, NULL, NULL);
            if (r == ERROR_NO_MORE_ITEMS)
                break;
            if (r != ERROR_SUCCESS ||
                RegOpenKeyExW(root, name, 0, KEY_QUERY_VALUE | kViews[v], &sub) != ERROR_SUCCESS)
                continue;
            fn(list, sub, name);
            RegCloseKey(sub);
        }
        RegCloseKey(root);
    }
}

/* ---------- Epic Games ---------- */

/* Имена и номера у Epic — латиница, цифры и немного знаков. Другое в адрес не подставляем. */
static BOOL epic_id(const wchar_t *s, size_t cap)
{
    size_t n = 0;
    for (; s[n]; n++)
        if (!((s[n] >= L'a' && s[n] <= L'z') || (s[n] >= L'A' && s[n] <= L'Z') || (s[n] >= L'0' && s[n] <= L'9') ||
              s[n] == L'_' || s[n] == L'-' || s[n] == L'.'))
            return FALSE;
    return n > 0 && n + 1 < cap;                  /* пустое и обрезанное не годится */
}

BOOL games_epic_parse(const char *manifest, GameFound *g)
{
    wchar_t app[72], space[72], id[72], main_app[72], exe[MAX_PATH];
    ZeroMemory(g, sizeof *g);
    g->kind = L"EPIC";
    g->scheme = EPIC_SCHEME;

    if (json_bool(manifest, "bIsIncompleteInstall", FALSE))
        return FALSE;                             /* ещё качается */
    if (!json_string(manifest, "DisplayName", g->name, ARRAYSIZE(g->name)) || !g->name[0] ||
        !json_string(manifest, "AppName", app, ARRAYSIZE(app)) || !epic_id(app, ARRAYSIZE(app)) ||
        !json_string(manifest, "InstallLocation", g->folder, MAX_PATH) || !g->folder[0])
        return FALSE;
    /* Дополнение к игре: у него «главная игра» — другая. */
    if (json_string(manifest, "MainGameAppName", main_app, ARRAYSIZE(main_app)) && main_app[0] &&
        lstrcmpiW(main_app, app) != 0)
        return FALSE;
    /* Движок Unreal и прочее, что не игра. */
    if (json_has(manifest, "AppCategories") && !json_array_has(manifest, "AppCategories", "games"))
        return FALSE;

    to_backslashes(g->folder);
    PathRemoveBackslashW(g->folder);
    if (json_string(manifest, "LaunchExecutable", exe, MAX_PATH) && exe[0] && !wcsstr(exe, L"..")) {
        to_backslashes(exe);
        StringCchPrintfW(g->exe, MAX_PATH, L"%s\\%s", g->folder, exe[0] == L'\\' ? exe + 1 : exe);
    }
    /* Так же выглядит адрес в ярлыке, который Epic сам кладёт на рабочий стол. */
    HRESULT fits;
    if (json_string(manifest, "CatalogNamespace", space, ARRAYSIZE(space)) && epic_id(space, ARRAYSIZE(space)) &&
        json_string(manifest, "CatalogItemId", id, ARRAYSIZE(id)) && epic_id(id, ARRAYSIZE(id)))
        fits = StringCchPrintfW(g->launch, MAX_PATH, EPIC_SCHEME L"apps/%s%%3A%s%%3A%s?action=launch&silent=true", space, id, app);
    else
        fits = StringCchPrintfW(g->launch, MAX_PATH, EPIC_SCHEME L"apps/%s?action=launch&silent=true", app);
    StringCchPrintfW(g->needle, ARRAYSIZE(g->needle), L"%s?", app);
    return SUCCEEDED(fits);                       /* обрезанный адрес ничего бы не запустил */
}

/* Где Epic держит записи об установленном: по реестру, иначе обычное место. */
static BOOL epic_manifests(wchar_t *out)
{
    wchar_t data[MAX_PATH];
    if (hklm_text(L"SOFTWARE\\Epic Games\\EpicGamesLauncher", L"AppDataPath", data, MAX_PATH)) {
        to_backslashes(data);
        PathRemoveBackslashW(data);
        if (SUCCEEDED(StringCchPrintfW(out, MAX_PATH, L"%s\\Manifests", data)) && is_folder(out))
            return TRUE;
    }
    PWSTR program_data = NULL;
    BOOL found = SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_ProgramData, 0, NULL, &program_data)) &&
                 SUCCEEDED(StringCchPrintfW(out, MAX_PATH, L"%s\\Epic\\EpicGamesLauncher\\Data\\Manifests", program_data)) &&
                 is_folder(out);
    CoTaskMemFree(program_data);
    return found;
}

static void scan_epic(ItemList *list)
{
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAW fd;
    if (!epic_manifests(dir) || FAILED(StringCchPrintfW(path, MAX_PATH, L"%s\\*.item", dir)))
        return;
    HANDLE h = FindFirstFileW(path, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    int seen = 0;
    do {
        GameFound g;
        char *text = SUCCEEDED(StringCchPrintfW(path, MAX_PATH, L"%s\\%s", dir, fd.cFileName))
                     ? filetext_read(path, MANIFEST_MAX, NULL) : NULL;
        /* Папки игры нет (диск отключён, игру стёрли руками) — не показываем. */
        if (text && games_epic_parse(text, &g) && is_folder(g.folder))
            add_game(list, &g);
        free(text);
    } while (++seen < MAX_PER_LAUNCHER && FindNextFileW(h, &fd));
    FindClose(h);
}

/* ---------- GOG ---------- */

static void gog_game(ItemList *list, HKEY key, const wchar_t *id)
{
    GameFound g;
    wchar_t skip[64], pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    (void)id;
    ZeroMemory(&g, sizeof g);
    g.kind = L"GOG";
    if (key_text(key, L"dependsOn", skip, ARRAYSIZE(skip)))            /* дополнение к другой игре */
        return;
    if (!key_text(key, L"gameName", g.name, ARRAYSIZE(g.name)) || !key_text(key, L"path", g.folder, MAX_PATH))
        return;
    to_backslashes(g.folder);
    PathRemoveBackslashW(g.folder);
    if (!is_folder(g.folder))
        return;
    if (key_text(key, L"exe", g.exe, MAX_PATH))
        to_backslashes(g.exe);
    if (!local_path(g.exe))
        g.exe[0] = 0;

    /* В папке игры GOG сам кладёт ярлык «Launch …»: в нём и программа, и её
       параметры, и рабочая папка. Запускаем им; нет ярлыка — самой программой,
       но только если ей не нужны параметры (у игр через DOSBox они нужны). */
    HANDLE h = SUCCEEDED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\Launch *.lnk", g.folder))
               ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        StringCchPrintfW(g.launch, MAX_PATH, L"%s\\%s", g.folder, fd.cFileName);
        FindClose(h);
    } else if (exists(g.exe) && !key_text(key, L"launchParam", skip, ARRAYSIZE(skip))) {
        StringCchCopyW(g.launch, MAX_PATH, g.exe);
    }
    add_game(list, &g);                                                /* без launch — не добавится */
}

/* ---------- Ubisoft Connect ---------- */

static BOOL all_digits(const wchar_t *s)
{
    for (const wchar_t *p = s; *p; p++)
        if (*p < L'0' || *p > L'9')
            return FALSE;
    return s[0] != 0;
}

/* «"C:\Games\X\x.exe",0» → C:\Games\X\x.exe */
static void icon_file(wchar_t *text)
{
    wchar_t *comma = wcsrchr(text, L',');
    if (comma && all_digits(comma[1] == L'-' ? comma + 2 : comma + 1))
        *comma = 0;
    PathUnquoteSpacesW(text);
    to_backslashes(text);
}

static void ubisoft_game(ItemList *list, HKEY key, const wchar_t *id)
{
    GameFound g;
    wchar_t uninstall[128];
    ZeroMemory(&g, sizeof g);
    g.kind = L"UBI";
    g.scheme = UBISOFT_SCHEME;
    if (!all_digits(id) || lstrlenW(id) > 12 || !key_text(key, L"InstallDir", g.folder, MAX_PATH))
        return;
    to_backslashes(g.folder);
    PathRemoveBackslashW(g.folder);
    if (!is_folder(g.folder))
        return;
    /* Название и значок Ubisoft пишет туда же, где «Установка и удаление программ». */
    StringCchPrintfW(uninstall, ARRAYSIZE(uninstall),
                     L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\Uplay Install %s", id);
    if (!hklm_text(uninstall, L"DisplayName", g.name, ARRAYSIZE(g.name)))
        StringCchCopyW(g.name, ARRAYSIZE(g.name), PathFindFileNameW(g.folder));   /* хотя бы имя папки */
    if (hklm_text(uninstall, L"DisplayIcon", g.exe, MAX_PATH))
        icon_file(g.exe);
    if (!local_path(g.exe))
        g.exe[0] = 0;
    StringCchPrintfW(g.launch, MAX_PATH, UBISOFT_SCHEME L"%s/0", id);
    StringCchPrintfW(g.needle, ARRAYSIZE(g.needle), L"launch/%s/", id);
    add_game(list, &g);
}

/* ---------- Riot: ярлыки в «Пуске» ---------- */

static BOOL starts_with(const wchar_t *text, const wchar_t *prefix)
{
    return StrCmpNIW(text, prefix, lstrlenW(prefix)) == 0;
}

/* Игры Riot запускаются своим клиентом с параметрами — они записаны в ярлыках,
   которые Riot кладёт в «Пуск». Этими ярлыками и запускаем. */
static void scan_riot(ItemList *list, REFKNOWNFOLDERID programs)
{
    PWSTR start = NULL;
    wchar_t dir[MAX_PATH], pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (SUCCEEDED(SHGetKnownFolderPath(programs, 0, NULL, &start)) &&
        SUCCEEDED(StringCchPrintfW(dir, MAX_PATH, L"%s\\Riot Games", start)) &&
        SUCCEEDED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\*.lnk", dir)))
        h = FindFirstFileW(pattern, &fd);
    CoTaskMemFree(start);
    if (h == INVALID_HANDLE_VALUE)
        return;
    int seen = 0;
    do {
        GameFound g;
        ZeroMemory(&g, sizeof g);
        g.kind = L"RIOT";
        /* Сам клиент и «Удалить …» — не игры. */
        if (starts_with(fd.cFileName, L"Riot Client") || starts_with(fd.cFileName, L"Uninstall") ||
            FAILED(StringCchPrintfW(g.launch, MAX_PATH, L"%s\\%s", dir, fd.cFileName)))
            continue;
        StringCchCopyW(g.name, ARRAYSIZE(g.name), fd.cFileName);
        PathRemoveExtensionW(g.name);
        add_game(list, &g);
    } while (++seen < MAX_PER_LAUNCHER && FindNextFileW(h, &fd));
    FindClose(h);
}

/* ---------- Всё вместе ---------- */

int games_scan(ItemList *list)
{
    int before = list->count;
    if (!g_enabled)
        return 0;
    scan_epic(list);
    each_subkey(L"SOFTWARE\\GOG.com\\Games", gog_game, list);
    each_subkey(L"SOFTWARE\\Ubisoft\\Launcher\\Installs", ubisoft_game, list);
    scan_riot(list, &FOLDERID_CommonPrograms);
    scan_riot(list, &FOLDERID_Programs);
    return list->count - before;
}
