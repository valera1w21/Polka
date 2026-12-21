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
