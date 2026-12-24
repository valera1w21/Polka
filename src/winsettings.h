/* Настройки Windows для поиска: название, слова, по которым искать
   (по-русски и по-английски), и что открыть. Просто таблица. */
#pragma once
#include <windows.h>

typedef struct {
    const wchar_t *name;     /* как показать: «Звук» */
    const wchar_t *words;    /* по чему ещё искать: «громкость динамики sound volume» */
    const wchar_t *target;   /* что запустить: «ms-settings:sound», «devmgmt.msc» */
} WinSetting;

const WinSetting *winsettings_all(int *count);

/* Значок настройки с таким номером (в системном списке значков): у страниц
   «Параметров» — их окно, у остального — сама программа из System32 (mmc.exe,
   control.exe, regedit.exe…). Значки берутся из файлов на диске, поэтому
   читаются один раз, заранее и в фоне; пока не прочитаны — -1 (без значка). */
void winsettings_load_icons(void);   /* звать из фонового потока; второй раз ничего не делает */
int  winsettings_icon(int index);
