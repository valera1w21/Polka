/* Настройки Windows для поиска: название (по-русски и по-английски), что открыть
   и слова, по которым её ещё находят. Просто таблица. */
#pragma once
#include <windows.h>

typedef struct {
    const wchar_t *name;     /* как показать по-русски: «Звук» */
    const wchar_t *name_en;  /* и по-английски: «Sound» */
    const wchar_t *target;   /* что открыть: «ms-settings:sound», «devmgmt.msc», «taskmgr» */
    const wchar_t *words;    /* по чему ещё искать: «громкость динамики sound volume» */
} WinSetting;

const WinSetting *winsettings_all(int *count);

/* Название на нынешнем языке Полки (lang.h). Ищут настройку по обоим названиям сразу:
   кто привык к «sound», найдёт её и в русской Полке. */
const wchar_t *winsettings_name(const WinSetting *setting);

/* Что на самом деле запустить для такого target: адрес «Параметров» — как есть,
   файл Windows — полным путём («C:\Windows\System32\devmgmt.msc»), чтобы не
   запустился чужой файл с таким же именем из другой папки. Диск не читает. */
void winsettings_launch(const wchar_t *target, wchar_t *out, size_t cap);

/* Значок настройки с таким номером (в системном списке значков): у страниц
   «Параметров» — их окно, у остального — сама программа из System32 (mmc.exe,
   control.exe, regedit.exe…). Значки берутся из файлов на диске, поэтому
   читаются один раз, заранее и в фоне; пока не прочитаны — -1 (без значка). */
void winsettings_load_icons(void);   /* звать из фонового потока; второй раз ничего не делает */
int  winsettings_icon(int index);
