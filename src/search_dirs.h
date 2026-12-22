/* Свои папки для поиска файлов (диск D:, папка с проектами…) — кроме тех,
   где поиск смотрит всегда (Загрузки, рабочий стол, Документы).
   Хранятся в реестре: HKCU\Software\Polka\SearchFolders. */
#pragma once
#include <windows.h>
#include "filesearch.h"

typedef struct {
    int     count;
    wchar_t path[FILESEARCH_DIRS_MAX][MAX_PATH];
} SearchDirs;

void search_dirs_load(SearchDirs *dirs);
void search_dirs_add(const wchar_t *path);
void search_dirs_remove(const wchar_t *path);
