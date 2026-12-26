#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <stdlib.h>
#include "apps.h"
#include "lang.h"

#define MAX_APPS 3000

static AppEntry *push(AppList *list)
{
    if (list->count >= MAX_APPS)
        return NULL;
    if (list->count == list->cap) {
        int cap = list->cap ? list->cap * 2 : 128;
        AppEntry *grown = realloc(list->apps, (size_t)cap * sizeof *grown);
        if (!grown)
            return NULL;
        list->apps = grown;
        list->cap = cap;
    }
    AppEntry *a = &list->apps[list->count++];
    ZeroMemory(a, sizeof *a);
    return a;
}

/* Деинсталляторы и справки в поиске программ только мешают. */
static BOOL is_noise(const wchar_t *name)
{
    static const wchar_t *const kNoise[] = {
        L"uninstall", NO_TR(L"удалить"), NO_TR(L"удаление"), NO_TR(L"деинсталл"), L"readme", L"release notes",
    };
    wchar_t low[128];
    StringCchCopyW(low, 128, name);
    CharLowerBuffW(low, (DWORD)lstrlenW(low));
    for (size_t i = 0; i < ARRAYSIZE(kNoise); i++)
        if (wcsstr(low, kNoise[i]))
            return TRUE;
    return FALSE;
}

static BOOL already(const AppList *list, const wchar_t *name)
{
    for (int i = 0; i < list->count; i++)
        if (lstrcmpiW(list->apps[i].name, name) == 0)
            return TRUE;
    return FALSE;
}

/* Системная папка «Приложения»: каждая вещь в ней — программа из «Пуска». */
static BOOL load_apps_folder(AppList *list)
{
    IShellItem *folder = NULL;
    IEnumShellItems *items = NULL;
    IShellItem *item = NULL;

    if (FAILED(SHGetKnownFolderItem(&FOLDERID_AppsFolder, KF_FLAG_DEFAULT, NULL, &IID_IShellItem, (void **)&folder)))
        return FALSE;
    if (FAILED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&items))) {
        IShellItem_Release(folder);
        return FALSE;
    }
    while (IEnumShellItems_Next(items, 1, &item, NULL) == S_OK) {
        PWSTR name = NULL, parsing = NULL, fs = NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name)) &&
            SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_PARENTRELATIVEPARSING, &parsing)) &&
            !is_noise(name) && !already(list, name)) {
            AppEntry *a = push(list);
            if (a) {
                StringCchCopyW(a->name, 128, name);
                StringCchPrintfW(a->launch, ARRAYSIZE(a->launch), L"shell:AppsFolder\\%s", parsing);
                if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &fs))) {
                    StringCchCopyW(a->path, MAX_PATH, fs);
                    CoTaskMemFree(fs);
                }
                PIDLIST_ABSOLUTE pidl = NULL;
                SHFILEINFOW info = { 0 };
                if (SUCCEEDED(SHGetIDListFromObject((IUnknown *)item, &pidl))) {
                    if (SHGetFileInfoW((LPCWSTR)pidl, 0, &info, sizeof info, SHGFI_PIDL | SHGFI_SYSICONINDEX))
                        a->icon = info.iIcon;
                    CoTaskMemFree(pidl);
                }
            }
        }
        CoTaskMemFree(name);
        CoTaskMemFree(parsing);
        IShellItem_Release(item);
    }
    IEnumShellItems_Release(items);
    IShellItem_Release(folder);
    return list->count > 0;
}

/* Запасной путь: ярлыки в папках меню «Пуск» (свой и общий), с подпапками. */
static void walk_start_menu(AppList *list, const wchar_t *dir, int depth)
{
    wchar_t pattern[MAX_PATH], path[MAX_PATH];
    WIN32_FIND_DATAW fd;
    if (depth > 4 || FAILED(StringCchPrintfW(pattern, MAX_PATH, L"%s\\*", dir)))
        return;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (fd.cFileName[0] == L'.' || FAILED(StringCchPrintfW(path, MAX_PATH, L"%s\\%s", dir, fd.cFileName)))
            continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            walk_start_menu(list, path, depth + 1);
            continue;
        }
        const wchar_t *ext = PathFindExtensionW(fd.cFileName);
        if (lstrcmpiW(ext, L".lnk") != 0 && lstrcmpiW(ext, L".url") != 0)
            continue;
        wchar_t name[128];
        StringCchCopyNW(name, 128, fd.cFileName, (size_t)(ext - fd.cFileName));
        if (is_noise(name) || already(list, name))
            continue;
        AppEntry *a = push(list);
        if (!a)
            break;
        StringCchCopyW(a->name, 128, name);
        StringCchCopyW(a->launch, ARRAYSIZE(a->launch), path);
        StringCchCopyW(a->path, MAX_PATH, path);
        SHFILEINFOW info = { 0 };
        if (SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_SYSICONINDEX))
            a->icon = info.iIcon;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void load_start_menu(AppList *list, REFKNOWNFOLDERID id)
{
    PWSTR dir = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, NULL, &dir)))
        walk_start_menu(list, dir, 0);
    CoTaskMemFree(dir);
}

void apps_load(AppList *list)
{
    list->count = 0;
    if (load_apps_folder(list))
        return;
    list->count = 0;
    load_start_menu(list, &FOLDERID_Programs);
    load_start_menu(list, &FOLDERID_CommonPrograms);
}

BOOL apps_same(const AppList *a, const AppList *b)
{
    if (a->count != b->count)
        return FALSE;
    for (int i = 0; i < a->count; i++) {
        const AppEntry *x = &a->apps[i], *y = &b->apps[i];
        if (x->icon != y->icon || wcscmp(x->name, y->name) || wcscmp(x->launch, y->launch) || wcscmp(x->path, y->path))
            return FALSE;
    }
    return TRUE;
}

void apps_free(AppList *list)
{
    free(list->apps);
    ZeroMemory(list, sizeof *list);
}
