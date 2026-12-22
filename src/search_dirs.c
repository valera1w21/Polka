#include <strsafe.h>
#include "search_dirs.h"
#include "settings.h"

static void collect(const wchar_t *name, DWORD value, void *ctx)
{
    SearchDirs *dirs = ctx;
    (void)value;
    if (dirs->count < FILESEARCH_DIRS_MAX &&
        SUCCEEDED(StringCchCopyW(dirs->path[dirs->count], MAX_PATH, name)))
        dirs->count++;
}

void search_dirs_load(SearchDirs *dirs)
{
    dirs->count = 0;
    settings_sub_enum(SUB_SEARCH_DIRS, collect, dirs);
}

void search_dirs_add(const wchar_t *path)    { settings_sub_set(SUB_SEARCH_DIRS, path, 1); }
void search_dirs_remove(const wchar_t *path) { settings_sub_delete(SUB_SEARCH_DIRS, path); }
