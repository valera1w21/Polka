#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <wctype.h>
#include <stdlib.h>
#include <string.h>
#include "steam.h"
#include "groups.h"
#include "picture.h"
#include "settings.h"
#include "filetext.h"

#define ICON_PX     96    /* грузим вдвое крупнее, чем рисуем, — чётко и на экранах с масштабом 150–200% */
#define SHARP_MIN   64    /* значок меньше 64 точек растянутым выглядит мылом */
#define MAX_LIBS    16
#define MAX_ICONS   1000

/* Картинки игр грузятся один раз за запуск Полки: декодировать сотню jpg при
   каждом перечитывании было бы заметно. Картинка живёт, пока Полка работает:
   на неё ссылаются значки уже показанного списка. Для двух вариантов настройки
   «Картинки игр» (чёткие обложки / значки Steam) картинки хранятся отдельно,
   поэтому после переключения старые никуда не пропадают из-под рук. */
static struct { unsigned appid; BOOL prefer_icon; HBITMAP bmp; } g_icons[MAX_ICONS];
static int g_icon_count;
static SRWLOCK g_icons_lock = SRWLOCK_INIT;   /* перечитывают из фонового потока — по одному */

BOOL steam_vdf_value(const char *text, const char *key, char *out, size_t cap)
{
    char pattern[64];
    if (FAILED(StringCchPrintfA(pattern, 64, "\"%s\"", key)))
        return FALSE;
    for (const char *p = text; (p = strstr(p, pattern)) != NULL; p += strlen(pattern)) {
        /* Ключ должен стоять в начале строки (после пробелов), иначе это значение. */
        const char *line = p;
        while (line > text && (line[-1] == ' ' || line[-1] == '\t'))
            line--;
        if (line != text && line[-1] != '\n')
            continue;
        const char *q = p + strlen(pattern);
        while (*q == ' ' || *q == '\t')
            q++;
        if (*q != '"')
            continue;
        q++;
        size_t n = 0;
        while (*q && *q != '"' && n + 1 < cap) {
            if (q[0] == '\\' && q[1] == '\\')    /* в vdf путь записан как D:\\Games */
                q++;
            out[n++] = *q++;
        }
        out[n] = 0;
        return TRUE;
    }
    return FALSE;
}

BOOL steam_is_tool(const char *name, unsigned appid)
{
    static const char *const kTools[] = {
        "Proton", "Steamworks", "Redistributable", "Steam Linux Runtime", "SteamVR",
        "Dedicated Server", " SDK", "Steam Audio",
    };
    if (appid == 228980 || appid == 250820)   /* Common Redistributables, SteamVR */
        return TRUE;
    for (size_t i = 0; i < sizeof kTools / sizeof kTools[0]; i++)
        if (strstr(name, kTools[i]))
            return TRUE;
    return FALSE;
}

#define STEAM_FILE_MAX (4u << 20)   /* записи Steam — килобайты; 4 МБ — с большим запасом */

static char *read_text(const wchar_t *path) { return filetext_read(path, STEAM_FILE_MAX, NULL); }

static BOOL steam_root(wchar_t *out, size_t cap)
{
    DWORD size = (DWORD)(cap * sizeof(wchar_t));
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath",
                     RRF_RT_REG_SZ, NULL, out, &size) != ERROR_SUCCESS)
        return FALSE;
    for (wchar_t *p = out; *p; p++)
        if (*p == L'/')
            *p = L'\\';
    return TRUE;
}

/* Ищет в папке dir (и на уровень-два глубже — у Steam там бывают папки с хэшами)
   картинку, имя которой начинается с prefix: «library_600x900», «header»...
   hex40 — вместо префикса искать значок: имя из 40 шестнадцатеричных символов. */
static BOOL find_image(const wchar_t *dir, const wchar_t *prefix, BOOL hex40, int depth, wchar_t *out)
{
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    BOOL found = FALSE;

    if (FAILED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\*", dir)))
        return FALSE;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return FALSE;
    do {
        const wchar_t *name = fd.cFileName;
        if (name[0] == L'.')
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth > 0 && SUCCEEDED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\%s", dir, name)))
                found = find_image(pattern, prefix, hex40, depth - 1, out);
            continue;
        }
        const wchar_t *dot = wcsrchr(name, L'.');
        if (!dot || (lstrcmpiW(dot, L".jpg") != 0 && lstrcmpiW(dot, L".png") != 0))
            continue;
        BOOL match;
        if (hex40) {
            match = dot - name == 40;
            for (const wchar_t *c = name; match && c < dot; c++)
                match = iswxdigit(*c);
        } else {
            match = StrCmpNIW(name, prefix, lstrlenW(prefix)) == 0;
        }
        if (match)
            found = SUCCEEDED(StringCchPrintfW(out, MAX_PATH, L"%s\\%s", dir, name));
    } while (!found && FindNextFileW(h, &fd));
    FindClose(h);
    return found;
}

/* Картинка игры из кэша библиотеки Steam (appcache\librarycache). Ищем самую чёткую:
     1. значок игры (<id>_icon.jpg или <id>\<40 hex>.jpg) — если он не меньше 64 точек;
     2. обложка library_600x900 — квадрат из середины;
     3. шапка header / library_header — квадрат из середины;
     4. значок любого размера (у Steam он часто 32x32 — лучше, чем ничего);
     5. library_capsule.
   Нет ничего — NULL (тогда в Классике будет джойстик). */
static volatile LONG g_prefer_icon;   /* меняет поток окна, читает перечитывание в фоне */

void steam_set_prefer_icon(BOOL prefer_icon) { InterlockedExchange(&g_prefer_icon, prefer_icon != 0); }

static HBITMAP load_icon(const wchar_t *root, unsigned appid, BOOL prefer_icon)
{
    static const struct { const wchar_t *flat; const wchar_t *prefix; BOOL crop; int min_side; } kOrder[] = {
        { L"icon",               NULL,               FALSE, SHARP_MIN },
        { L"library_600x900",    L"library_600x900", TRUE,  SHARP_MIN },
        { L"header",             L"header",          TRUE,  SHARP_MIN },
        { L"library_header",     L"library_header",  TRUE,  SHARP_MIN },
        { L"icon",               NULL,               FALSE, 0 },
        { NULL,                  L"library_capsule", TRUE,  0 },
    };
    wchar_t cache[MAX_PATH], dir[MAX_PATH], path[MAX_PATH];
    HBITMAP bmp = NULL;

    StringCchPrintfW(cache, MAX_PATH, L"%s\\appcache\\librarycache", root);
    StringCchPrintfW(dir, MAX_PATH, L"%s\\%u", cache, appid);
    for (size_t i = 0; i < ARRAYSIZE(kOrder) && !bmp; i++) {
        if (kOrder[i].flat) {
            StringCchPrintfW(path, MAX_PATH, L"%s\\%u_%s.jpg", cache, appid, kOrder[i].flat);
            bmp = picture_load_sharp(path, ICON_PX, kOrder[i].crop, prefer_icon ? 0 : kOrder[i].min_side);
        }
        if (!bmp && find_image(dir, kOrder[i].prefix, kOrder[i].prefix == NULL, kOrder[i].prefix ? 2 : 0, path))
            bmp = picture_load_sharp(path, ICON_PX, kOrder[i].crop, prefer_icon ? 0 : kOrder[i].min_side);
    }
    return bmp;
}

static HBITMAP cached_icon(const wchar_t *root, unsigned appid, BOOL prefer_icon)
{
    HBITMAP bmp = NULL;
    int i = 0;
    AcquireSRWLockExclusive(&g_icons_lock);
    while (i < g_icon_count && !(g_icons[i].appid == appid && g_icons[i].prefer_icon == prefer_icon))
        i++;
    if (i < g_icon_count) {
        bmp = g_icons[i].bmp;
    } else if (g_icon_count < MAX_ICONS) {    /* запоминаем и неудачу (NULL), чтобы не искать снова */
        bmp = load_icon(root, appid, prefer_icon);
        g_icons[i].appid = appid;
        g_icons[i].prefer_icon = prefer_icon;
        g_icons[i].bmp = bmp;
        g_icon_count++;
    }                                         /* места нет — без картинки, а не грузить её каждый раз заново */
    ReleaseSRWLockExclusive(&g_icons_lock);
    return bmp;
}

static int library_folders(const wchar_t *root, wchar_t libs[][MAX_PATH], int cap)
{
    wchar_t path[MAX_PATH];
    int n = 0;
    StringCchCopyW(libs[n++], MAX_PATH, root);

    StringCchPrintfW(path, MAX_PATH, L"%s\\steamapps\\libraryfolders.vdf", root);
    char *text = read_text(path);
    if (!text)
        return n;
    /* Каждая библиотека: "path"  "D:\\SteamLibrary". Ищем ключ раз за разом. */
    for (const char *p = text; n < cap && (p = strstr(p, "\"path\"")) != NULL; p += 6) {
        char value[MAX_PATH];
        wchar_t wide[MAX_PATH];
        if (!steam_vdf_value(p, "path", value, MAX_PATH) ||
            !MultiByteToWideChar(CP_UTF8, 0, value, -1, wide, MAX_PATH))
            continue;
        /* Библиотеку на чужом компьютере в сети («\\сервер\…») не читаем: такое
           обращение отдаёт серверу имя пользователя Windows. Сетевой диск с буквой
           (Z:\…), который подключил сам хозяин, — читаем. */
        if (wide[0] == L'\\' && wide[1] == L'\\')
            continue;
        BOOL dup = FALSE;
        for (int i = 0; i < n; i++)
            dup |= lstrcmpiW(libs[i], wide) == 0;
        if (!dup)
            StringCchCopyW(libs[n++], MAX_PATH, wide);
    }
    free(text);
    return n;
}

static BOOL already_listed(const ItemList *list, unsigned appid)
{
    for (int i = 0; i < list->count; i++)
        if (list->items[i].source == SRC_STEAM && list->items[i].steam_id == appid)
            return TRUE;
    return FALSE;
}

void steam_game_name(const char *utf8, wchar_t *out, size_t cap)
{
    wchar_t wide[256];
    /* Сначала — в место с запасом, потом — сколько влезет в подпись. Напрямую
       нельзя: если название длиннее подписи, Windows заполняет её до краёв и не
       ставит в конце ноль — строка остаётся без конца. */
    if (!cap)
        return;
    out[0] = 0;
    if (lstrlenA(utf8) < (int)ARRAYSIZE(wide) &&       /* знаков не больше, чем байтов, — влезет */
        MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, ARRAYSIZE(wide)))
        StringCchCopyW(out, cap, wide);                /* длинное название обрезается */
}

static void add_game(ItemList *list, const wchar_t *root, int steam_icon, BOOL prefer_icon, const char *text)
{
    char id_s[16], name_s[256], flags_s[16];
    if (!steam_vdf_value(text, "appid", id_s, sizeof id_s) ||
        !steam_vdf_value(text, "name", name_s, sizeof name_s))
        return;
    unsigned appid = (unsigned)strtoul(id_s, NULL, 10);
    unsigned flags = steam_vdf_value(text, "StateFlags", flags_s, sizeof flags_s)
                         ? (unsigned)strtoul(flags_s, NULL, 10) : 4;
    if (!(flags & 4) || steam_is_tool(name_s, appid) || already_listed(list, appid))
        return;                               /* 4 = «полностью установлено» */

    Item *item = items_push(list);
    if (!item)
        return;
    StringCchPrintfW(item->path, MAX_PATH, L"steam://rungameid/%u", appid);
    steam_game_name(name_s, item->name, ARRAYSIZE(item->name));
    StringCchCopyW(item->kind, 8, L"STEAM");
    item->source = SRC_STEAM;
    item->type = TYPE_GAME;
    item->steam_id = appid;
    item->icon = steam_icon;
    item->picture = cached_icon(root, appid, prefer_icon);
    DWORD saved = settings_sub_get(SUB_GROUPS, item->path, (DWORD)-1);
    item->group = saved < GROUP_COUNT ? (int)saved : GROUP_GAMES;
}

int steam_scan(ItemList *list)
{
    wchar_t root[MAX_PATH], path[MAX_PATH];
    wchar_t libs[MAX_LIBS][MAX_PATH];
    SHFILEINFOW info;
    int before = list->count;
    BOOL prefer_icon = g_prefer_icon != 0;    /* один раз на всё перечитывание */

    if (!steam_root(root, MAX_PATH))
        return 0;
    StringCchPrintfW(path, MAX_PATH, L"%s\\steam.exe", root);
    ZeroMemory(&info, sizeof info);
    int steam_icon = SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : 0;

    int n = library_folders(root, libs, MAX_LIBS);
    for (int i = 0; i < n; i++) {
        WIN32_FIND_DATAW fd;
        StringCchPrintfW(path, MAX_PATH, L"%s\\steamapps\\appmanifest_*.acf", libs[i]);
        HANDLE h = FindFirstFileW(path, &fd);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        do {
            StringCchPrintfW(path, MAX_PATH, L"%s\\steamapps\\%s", libs[i], fd.cFileName);
            char *text = read_text(path);
            if (text) {
                add_game(list, root, steam_icon, prefer_icon, text);
                free(text);
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    return list->count - before;
}
