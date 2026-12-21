#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <stdlib.h>
#include "items.h"
#include "groups.h"
#include "classify.h"
#include "settings.h"
#include "steam.h"

#define MAX_ITEMS 2000

static const wchar_t *extension_of(const wchar_t *path)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    const wchar_t *slash = wcsrchr(path, L'\\');
    return (dot && (!slash || dot > slash)) ? dot : L"";
}

/* Куда ведёт значок: адрес из .url или путь программы из .lnk.
   Ярлык только читается; Resolve() не вызываем — он может долго искать
   пропавший файл по всему диску. */
static void read_target(const wchar_t *path, wchar_t *out, int cap)
{
    const wchar_t *ext = extension_of(path);
    out[0] = 0;

    if (lstrcmpiW(ext, L".url") == 0) {
        GetPrivateProfileStringW(L"InternetShortcut", L"URL", L"", out, (DWORD)cap, path);
        return;
    }
    if (lstrcmpiW(ext, L".lnk") != 0) {
        StringCchCopyW(out, (size_t)cap, path);
        return;
    }

    IShellLinkW *link = NULL;
    IPersistFile *file = NULL;
    if (FAILED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IShellLinkW, (void **)&link)))
        return;
    if (SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file))) {
        if (SUCCEEDED(IPersistFile_Load(file, path, STGM_READ)))
            IShellLinkW_GetPath(link, out, cap, NULL, SLGP_RAWPATH);
        IPersistFile_Release(file);
    }
    IShellLinkW_Release(link);
}

/* Тип для вида DOS: папка — <DIR>, иначе расширение большими буквами. */
static void kind_of(const wchar_t *path, DWORD attrs, wchar_t *out)
{
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) {
        StringCchCopyW(out, 8, L"<DIR>");
        return;
    }
    const wchar_t *ext = extension_of(path);
    StringCchCopyW(out, 5, *ext ? ext + 1 : L"");
    CharUpperBuffW(out, (DWORD)lstrlenW(out));
    if (lstrcmpW(out, L"CMD") == 0)
        StringCchCopyW(out, 8, L"BAT");
}

static BOOL is_program_ext(const wchar_t *ext)
{
    return lstrcmpiW(ext, L".exe") == 0 || lstrcmpiW(ext, L".bat") == 0 ||
           lstrcmpiW(ext, L".cmd") == 0 || lstrcmpiW(ext, L".com") == 0;
}

/* Тип по самому файлу, а для ярлыка — по тому, куда он ведёт. */
static ItemType type_of(const wchar_t *path, DWORD attrs, const wchar_t *target, BOOL *shortcut)
{
    const wchar_t *ext = extension_of(path);
    *shortcut = lstrcmpiW(ext, L".lnk") == 0 || lstrcmpiW(ext, L".url") == 0;
    if (attrs & FILE_ATTRIBUTE_DIRECTORY)
        return TYPE_FOLDER;
    if (lstrcmpiW(ext, L".url") == 0)
        return TYPE_LINK;
    if (lstrcmpiW(ext, L".lnk") == 0) {
        if (!target[0])
            return TYPE_PROGRAM;               /* ярлык на «Этот компьютер» и т.п. */
        DWORD ta = GetFileAttributesW(target);
        if (ta != INVALID_FILE_ATTRIBUTES && (ta & FILE_ATTRIBUTE_DIRECTORY))
            return TYPE_FOLDER;
        return is_program_ext(extension_of(target)) ? TYPE_PROGRAM : TYPE_DOCUMENT;
    }
    return is_program_ext(ext) ? TYPE_PROGRAM : TYPE_DOCUMENT;
}

/* У ярлыка .url свой значок, если в нём указан IconFile и такой файл есть
   (Steam и Epic кладут туда значок игры). */
static BOOL url_has_icon(const wchar_t *path)
{
    wchar_t file[MAX_PATH];
    GetPrivateProfileStringW(L"InternetShortcut", L"IconFile", L"", file, MAX_PATH, path);
    return file[0] && GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES;
}

static unsigned steam_id_of(const wchar_t *target)
{
    static const wchar_t prefix[] = L"steam://rungameid/";
    if (StrCmpNIW(target, prefix, (int)(ARRAYSIZE(prefix) - 1)) != 0)
        return 0;
    return (unsigned)wcstoul(target + ARRAYSIZE(prefix) - 1, NULL, 10);
}

Item *items_push(ItemList *list)
{
    if (list->count >= MAX_ITEMS)
        return NULL;
    if (list->count == list->cap) {
        int cap = list->cap ? list->cap * 2 : 64;
        Item *grown = realloc(list->items, (size_t)cap * sizeof *grown);
        if (!grown)
            return NULL;
        list->items = grown;
        list->cap = cap;
    }
    Item *item = &list->items[list->count++];
    ZeroMemory(item, sizeof *item);
    return item;
}

/* Общая часть для файлов со стола и своих: подпись, значок, тип, группа. */
static void add_path(ItemList *list, const wchar_t *path, ItemSource source, int pin_group)
{
    SHFILEINFOW info;
    wchar_t target[1024];
    DWORD attrs = GetFileAttributesW(path);
    Item *item;

    if (attrs == INVALID_FILE_ATTRIBUTES || settings_sub_get(SUB_HIDDEN, path, 0))
        return;
    if (!(item = items_push(list)))
        return;
    StringCchCopyW(item->path, MAX_PATH, path);
    item->source = source;

    ZeroMemory(&info, sizeof info);
    if (SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_DISPLAYNAME | SHGFI_SYSICONINDEX)) {
        StringCchCopyW(item->name, 128, info.szDisplayName);
        item->icon = info.iIcon;
    } else {
        const wchar_t *slash = wcsrchr(path, L'\\');
        StringCchCopyW(item->name, 128, slash ? slash + 1 : path);
    }

    read_target(path, target, 1024);
    item->steam_id = steam_id_of(target);
    item->type = item->steam_id ? TYPE_GAME : type_of(path, attrs, target, &item->shortcut);
    if (item->steam_id)
        item->shortcut = TRUE;
    item->own_icon = lstrcmpiW(extension_of(path), L".url") == 0 ? url_has_icon(path)
                                                               : item->type == TYPE_PROGRAM;
    kind_of(path, attrs, item->kind);
    if (item->steam_id)
        StringCchCopyW(item->kind, 8, L"STEAM");

    DWORD saved = settings_sub_get(SUB_GROUPS, path, (DWORD)-1);
    if (saved < GROUP_COUNT)
        item->group = (int)saved;
    else if (source == SRC_PIN && pin_group >= 0 && pin_group < GROUP_COUNT)
        item->group = pin_group;
    else
        item->group = item->steam_id ? GROUP_GAMES : classify_guess(item->name, target);
}

static void scan_folder(ItemList *list, REFKNOWNFOLDERID id)
{
    PWSTR dir = NULL;
    wchar_t pattern[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAW fd;

    if (FAILED(SHGetKnownFolderPath(id, 0, NULL, &dir)))
        return;
    if (SUCCEEDED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\*", dir))) {
        HANDLE h = FindFirstFileW(pattern, &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                if (lstrcmpW(fd.cFileName, L".") == 0 || lstrcmpW(fd.cFileName, L"..") == 0)
                    continue;
                /* desktop.ini и прочие скрытые/системные файлы Проводник тоже не показывает. */
                if (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))
                    continue;
                if (lstrcmpiW(fd.cFileName, L"desktop.ini") == 0)  /* на случай, если атрибуты сбиты */
                    continue;
                if (SUCCEEDED(StringCchPrintfW(path, MAX_PATH, L"%s\\%s", dir, fd.cFileName)))
                    add_path(list, path, SRC_DESKTOP, -1);
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    CoTaskMemFree(dir);
}

static BOOL listed(const ItemList *list, const wchar_t *path)
{
    for (int i = 0; i < list->count; i++)
        if (lstrcmpiW(list->items[i].path, path) == 0)
            return TRUE;
    return FALSE;
}

static void add_pin(const wchar_t *path, DWORD group, void *ctx)
{
    ItemList *list = ctx;
    if (!listed(list, path))             /* уже лежит на рабочем столе — второй раз не нужен */
        add_path(list, path, SRC_PIN, (int)group);
}

static Item *library_game(ItemList *list, unsigned steam_id)
{
    for (int j = 0; j < list->count; j++)
        if (list->items[j].source == SRC_STEAM && list->items[j].steam_id == steam_id)
            return &list->items[j];
    return NULL;
}

/* Ярлык игры на столе (steam://rungameid/N) и та же игра из библиотеки Steam —
   оставляем одну, из библиотеки. Но если у неё нет картинки, а у ярлыка есть
   свой значок, — забираем значок ярлыка. */
static void drop_steam_duplicates(ItemList *list)
{
    for (int i = 0; i < list->count; i++) {
        const Item *it = &list->items[i];
        Item *game = (it->source != SRC_STEAM && it->steam_id) ? library_game(list, it->steam_id) : NULL;
        if (game && !game->picture && !game->own_icon && it->own_icon) {
            game->icon = it->icon;
            game->own_icon = TRUE;
        }
    }
    int kept = 0;
    for (int i = 0; i < list->count; i++) {
        const Item *it = &list->items[i];
        if (it->source == SRC_STEAM || !it->steam_id || !library_game(list, it->steam_id))
            list->items[kept++] = *it;
    }
    list->count = kept;
}

static void drop_hidden_steam(ItemList *list)
{
    int kept = 0;
    for (int i = 0; i < list->count; i++)
        if (list->items[i].source != SRC_STEAM || !settings_sub_get(SUB_HIDDEN, list->items[i].path, 0))
            list->items[kept++] = list->items[i];
    list->count = kept;
}

static int compare_items(const void *a, const void *b)
{
    const Item *x = a, *y = b;
    if (x->group != y->group)
        return x->group - y->group;
    return StrCmpLogicalW(x->name, y->name);  /* как Проводник: «2» раньше «10» */
}

void items_scan(ItemList *list)
{
    list->count = 0;
    scan_folder(list, &FOLDERID_Desktop);
    scan_folder(list, &FOLDERID_PublicDesktop);
    settings_sub_enum(SUB_PINS, add_pin, list);
    steam_scan(list);
    drop_hidden_steam(list);
    drop_steam_duplicates(list);
    if (list->count > 1)
        qsort(list->items, (size_t)list->count, sizeof list->items[0], compare_items);
}

void items_free(ItemList *list)
{
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}

int items_group_start(const ItemList *list, int group, int *count)
{
    int start = 0;
    while (start < list->count && list->items[start].group < group)
        start++;
    int end = start;
    while (end < list->count && list->items[end].group == group)
        end++;
    *count = end - start;
    return start;
}

void items_set_group(const wchar_t *path, int group)
{
    if (group >= 0 && group < GROUP_COUNT)
        settings_sub_set(SUB_GROUPS, path, (DWORD)group);
}

void items_pin(const wchar_t *path, int group)
{
    settings_sub_delete(SUB_HIDDEN, path);
    settings_sub_set(SUB_PINS, path, (DWORD)group);
    items_set_group(path, group);
}

void items_remove(const Item *item)
{
    if (item->source == SRC_PIN)
        settings_sub_delete(SUB_PINS, item->path);
    else
        settings_sub_set(SUB_HIDDEN, item->path, 1);
    settings_recent_remove(item->path);
}

void items_unhide_all(void)
{
    settings_sub_clear(SUB_HIDDEN);
}

static void count_one(const wchar_t *name, DWORD value, void *ctx)
{
    (void)name;
    if (value)
        (*(int *)ctx)++;
}

int items_hidden_count(void)
{
    int n = 0;
    settings_sub_enum(SUB_HIDDEN, count_one, &n);
    return n;
}
