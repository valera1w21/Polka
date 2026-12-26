#include <windows.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#include "glazok.h"
#include "pick.h"
#include "prefs.h"
#include "winsettings.h"
#include "lang.h"

static BOOL looks_like_glazok(const Item *it)
{
    const wchar_t *file = wcsrchr(it->path, L'\\');
    file = file ? file + 1 : it->path;
    return StrStrIW(it->name, NO_TR(L"Глазок")) || StrStrIW(it->name, L"Glazok") || StrStrIW(file, L"glazok");
}

void glazok_find(const ItemList *shelf, wchar_t *out, size_t cap)
{
    if (pref_text(TEXT_GLAZOK, out, (DWORD)cap) && GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES)
        return;
    out[0] = 0;
    for (int i = 0; i < shelf->count; i++) {
        /* Только со стола и своё: «Новое» — это скачанное, мало ли что там так называется. */
        const Item *it = &shelf->items[i];
        if ((it->source == SRC_DESKTOP || it->source == SRC_PIN) && looks_like_glazok(it)) {
            StringCchCopyW(out, cap, it->path);
            return;
        }
    }
}

void glazok_open(const ItemList *shelf)
{
    wchar_t path[MAX_PATH];
    glazok_find(shelf, path, MAX_PATH);
    if (!path[0])                                    /* Глазка нет — Диспетчер задач, полным путём из папки Windows */
        winsettings_launch(L"taskmgr", path, MAX_PATH);
    ShellExecuteW(NULL, NULL, path, NULL, NULL, SW_SHOWNORMAL);
}

BOOL glazok_choose(HWND owner)
{
    wchar_t path[MAX_PATH];
    if (!pick_file(owner, TR(L"Где лежит «Глазок»"), TR(L"Программы (*.exe)\0*.exe\0Все файлы\0*.*\0"), FALSE, path))
        return FALSE;
    pref_set_text(TEXT_GLAZOK, path);
    return TRUE;
}
