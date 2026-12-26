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
#include "games.h"
#include "order.h"
#include "text.h"
#include "fileicon.h"
#include "lang.h"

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
        /* Куда ведёт ярлык, проверяем только на своих дисках. Проверка файла на
           чужом компьютере в сети («\\сервер\…») отдаёт ему имя пользователя Windows,
           а если он не отвечает — ещё и долго ждёт. Про такой ярлык судим по имени:
           без расширения — скорее всего папка. */
        BOOL remote = (target[0] == L'\\' && target[1] == L'\\') || PathIsNetworkPathW(target);
        if (remote && !*extension_of(target))
            return TYPE_FOLDER;
        DWORD ta = remote ? INVALID_FILE_ATTRIBUTES : GetFileAttributesW(target);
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
    /* Значок на чужом компьютере в сети («\\сервер\…») не проверяем: такое
       обращение отдаёт серверу имя пользователя Windows. Свои значки игр —
       всегда на своём диске. */
    if (!file[0] || PathIsNetworkPathW(file) || PathIsURLW(file) || (file[0] == L'\\' && file[1] == L'\\'))
        return FALSE;
    return GetFileAttributesW(file) != INVALID_FILE_ATTRIBUTES;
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
    item->order = ORDER_NONE;
    return item;
}

BOOL items_is_file(const Item *item) { return wcsstr(item->path, L"://") == NULL; }

/* Общая часть для файлов со стола и своих: подпись, значок, тип, группа. */
static void add_path(ItemList *list, const wchar_t *path, ItemSource source, int pin_group)
{
    SHFILEINFOW info;
    wchar_t target[1024];
    DWORD attrs = GetFileAttributesW(path);
    Item *item;

    if (attrs == INVALID_FILE_ATTRIBUTES)
        return;
    if (!(item = items_push(list)))
        return;
    StringCchCopyW(item->path, MAX_PATH, path);
    item->source = source;
    /* Убранный с полки (Del) значок в список всё равно попадает — до конца
       перечитывания: по нему видно, что эту игру убрали, и её же из библиотеки
       лаунчера добавлять не надо (items_merge_steam, games.c). */
    item->removed = settings_sub_get(SUB_HIDDEN, path, 0) != 0;

    ZeroMemory(&info, sizeof info);
    if (!item->removed && SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_DISPLAYNAME | SHGFI_SYSICONINDEX)) {
        StringCchCopyW(item->name, 128, info.szDisplayName);
        item->icon = info.iIcon;
    } else {
        const wchar_t *slash = wcsrchr(path, L'\\');
        StringCchCopyW(item->name, 128, slash ? slash + 1 : path);
        /* Убранному значок не нужен, а имя — как показал бы Проводник: ярлык без «.lnk». */
        if (item->removed && (!lstrcmpiW(extension_of(item->name), L".lnk") || !lstrcmpiW(extension_of(item->name), L".url")))
            PathRemoveExtensionW(item->name);
    }
    text_strip_bidi(item->name);

    read_target(path, target, 1024);
    item->steam_id = steam_id_of(target);
    item->type = item->steam_id ? TYPE_GAME : type_of(path, attrs, target, &item->shortcut);
    if (item->steam_id)
        item->shortcut = TRUE;
    if (item->shortcut)                        /* по цели узнаём ту же игру из библиотеки лаунчера (games.c) */
        StringCchCopyW(item->target, MAX_PATH, target);
    item->own_icon = item->removed ? FALSE
                   : lstrcmpiW(extension_of(path), L".url") == 0 ? url_has_icon(path) : item->type == TYPE_PROGRAM;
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

const Item *items_find(const ItemList *list, const wchar_t *path)
{
    for (int i = 0; i < list->count; i++)
        if (lstrcmpiW(list->items[i].path, path) == 0)
            return &list->items[i];
    return NULL;
}

/* ---------- «Новое»: свежее из Загрузок ---------- */

#define NEW_DAYS 7          /* что появилось за последнюю неделю */
#define NEW_MAX  30         /* и не больше 30 штук — самые свежие */

/* Ещё качается: такие файлы браузеры и торренты переименуют, когда докачают. */
static BOOL still_downloading(const wchar_t *name)
{
    static const wchar_t *const kParts[] = {
        L".crdownload", L".part", L".partial", L".opdownload", L".download", L".tmp", L".!qb", L".!ut",
    };
    const wchar_t *ext = extension_of(name);
    for (size_t i = 0; i < ARRAYSIZE(kParts); i++)
        if (lstrcmpiW(ext, kParts[i]) == 0)
            return TRUE;
    return FALSE;
}

static ULONGLONG filetime64(FILETIME t) { return ((ULONGLONG)t.dwHighDateTime << 32) | t.dwLowDateTime; }

typedef struct { ULONGLONG time; DWORD attrs; wchar_t path[MAX_PATH]; } Fresh;

static int newer_first(const void *a, const void *b)
{
    const Fresh *x = a, *y = b;
    return x->time < y->time ? 1 : x->time > y->time ? -1 : 0;
}

/* Скачанное — чужое, поэтому с ним осторожнее, чем со своим столом:
     — подпись — настоящее имя с расширением (Проводник обычно прячет
       расширение, и «счёт.pdf.exe» выглядит как «счёт.pdf»);
     — значок — общий по типу файла, а не свой: программа не притворится
       документом, нарисовав себе значок PDF;
     — внутрь ярлыков (.lnk, .url) не заглядываем: скачанный ярлык может
       указывать на чужой компьютер в сети.
   Сам файл не открывается и не читается. */
static BOOL add_download(ItemList *list, const Fresh *f)
{
    if (settings_sub_get(SUB_HIDDEN, f->path, 0))  /* убрали с полки (Del) */
        return FALSE;
    Item *item = items_push(list);
    if (!item)
        return FALSE;
    const wchar_t *file = wcsrchr(f->path, L'\\');
    file = file ? file + 1 : f->path;
    StringCchCopyW(item->path, MAX_PATH, f->path);
    StringCchCopyW(item->name, ARRAYSIZE(item->name), file);
    text_strip_bidi(item->name);
    item->icon = fileicon_by_type(file, f->attrs);
    item->type = type_of(file, f->attrs, L"", &item->shortcut);   /* пустая цель — в ярлык не смотрим */
    item->source = SRC_NEW;
    item->group = GROUP_OTHER;                   /* в Классике и DOS — сверху «Остального» */
    item->time = f->time;
    StringCchCopyW(item->kind, ARRAYSIZE(item->kind), TR(L"НОВОЕ"));
    return TRUE;
}

static void scan_downloads(ItemList *list)
{
    PWSTR dir = NULL;
    wchar_t pattern[MAX_PATH];
    WIN32_FIND_DATAW fd;
    FILETIME now_ft;
    Fresh *fresh = NULL;
    int count = 0, cap = 0;

    if (FAILED(SHGetKnownFolderPath(&FOLDERID_Downloads, 0, NULL, &dir)))
        return;
    GetSystemTimeAsFileTime(&now_ft);
    ULONGLONG since = filetime64(now_ft) - (ULONGLONG)NEW_DAYS * 24 * 3600 * 10000000ULL;
    HANDLE h = SUCCEEDED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\*", dir))
               ? FindFirstFileW(pattern, &fd) : INVALID_HANDLE_VALUE;
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L"..") ||
                (fd.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) ||
                !lstrcmpiW(fd.cFileName, L"desktop.ini") || still_downloading(fd.cFileName))
                continue;
            /* Когда файл появился: браузер иногда ставит дату с сервера (старую),
               поэтому берём позднюю из «создан» и «изменён». */
            ULONGLONG created = filetime64(fd.ftCreationTime), written = filetime64(fd.ftLastWriteTime);
            ULONGLONG when = created > written ? created : written;
            if (when < since)
                continue;
            if (count == cap) {
                int grown_cap = cap ? cap * 2 : 64;
                Fresh *grown = realloc(fresh, (size_t)grown_cap * sizeof *fresh);
                if (!grown)
                    break;
                fresh = grown;
                cap = grown_cap;
            }
            fresh[count].time = when;
            fresh[count].attrs = fd.dwFileAttributes;
            if (SUCCEEDED(StringCchPrintfW(fresh[count].path, MAX_PATH, L"%s\\%s", dir, fd.cFileName)))
                count++;
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    CoTaskMemFree(dir);

    if (count > 1)
        qsort(fresh, (size_t)count, sizeof *fresh, newer_first);
    for (int i = 0, added = 0; i < count && added < NEW_MAX; i++) {
        if (items_find(list, fresh[i].path))           /* уже на полке (закреплён) — второй раз не нужен */
            continue;
        if (add_download(list, &fresh[i]))
            added++;
    }
    free(fresh);
}

static void add_pin(const wchar_t *path, DWORD group, void *ctx)
{
    ItemList *list = ctx;
    const Item *there = items_find(list, path);
    if (!there || there->removed)            /* уже лежит на рабочем столе — второй раз не нужен */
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
   свой значок, — забираем значок ярлыка. А если ярлык убран с полки — убрана
   и игра: убирали-то игру, а не один из двух её значков. */
void items_merge_steam(ItemList *list)
{
    for (int i = 0; i < list->count; i++) {
        const Item *it = &list->items[i];
        Item *game = (it->source != SRC_STEAM && it->steam_id) ? library_game(list, it->steam_id) : NULL;
        if (!game)
            continue;
        if (it->removed) {
            game->removed = TRUE;
        } else if (!game->picture && !game->own_icon && it->own_icon) {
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

/* Игры Steam, убранные с полки: помечаем, а не выбрасываем — см. Item.removed. */
static void mark_removed_steam(ItemList *list)
{
    for (int i = 0; i < list->count; i++)
        if (list->items[i].source == SRC_STEAM && settings_sub_get(SUB_HIDDEN, list->items[i].path, 0))
            list->items[i].removed = TRUE;
}

void items_drop_removed(ItemList *list)
{
    int kept = 0;
    for (int i = 0; i < list->count; i++)
        if (!list->items[i].removed)
            list->items[kept++] = list->items[i];
    list->count = kept;
}

/* По группе; внутри группы сначала те, кого пользователь расставил сам (по его
   порядку), потом остальные по имени. */
static int compare_items(const void *a, const void *b)
{
    const Item *x = a, *y = b;
    if (x->group != y->group)
        return x->group - y->group;
    if (x->order != y->order)
        return x->order < y->order ? -1 : 1;
    int by_name = StrCmpLogicalW(x->name, y->name);  /* как Проводник: «2» раньше «10» */
    return by_name ? by_name : lstrcmpiW(x->path, y->path);   /* одинаковые имена — всегда в одном порядке */
}

void items_sort(ItemList *list)
{
    if (list->count > 1)
        qsort(list->items, (size_t)list->count, sizeof list->items[0], compare_items);
}

void items_scan(ItemList *list)
{
    list->count = 0;
    scan_folder(list, &FOLDERID_Desktop);
    scan_folder(list, &FOLDERID_PublicDesktop);
    settings_sub_enum(SUB_PINS, add_pin, list);
    steam_scan(list);
    mark_removed_steam(list);
    items_merge_steam(list);
    games_scan(list);                          /* после стола и Steam: добавляет только то, чего на полке ещё нет */
    items_drop_removed(list);                  /* убранное своё дело сделало: вместо него ничего не появилось */
    scan_downloads(list);
    order_apply(list);                         /* кому пользователь назначил своё место */
    items_sort(list);
}

static BOOL same_item(const Item *a, const Item *b)
{
    return a->icon == b->icon && a->picture == b->picture && a->group == b->group && a->order == b->order &&
           a->source == b->source && a->type == b->type && a->shortcut == b->shortcut &&
           a->own_icon == b->own_icon && a->steam_id == b->steam_id && a->time == b->time &&
           !wcscmp(a->path, b->path) && !wcscmp(a->name, b->name) && !wcscmp(a->kind, b->kind) &&
           !wcscmp(a->target, b->target);
}

BOOL items_same(const ItemList *a, const ItemList *b)
{
    if (a->count != b->count)
        return FALSE;
    for (int i = 0; i < a->count; i++)
        if (!same_item(&a->items[i], &b->items[i]))
            return FALSE;
    return TRUE;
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
