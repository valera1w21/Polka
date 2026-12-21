/* Системные DLL, которых нет в «известных» (KnownDLLs) списках Windows, Полка
   грузит сама и только из System32: winhttp, bcrypt, dwmapi, msimg32.
   Зачем: если такую DLL просто «подключить» при сборке, Windows при запуске
   сначала ищет её в папке рядом с exe. Лежит Polka.exe в Загрузках, а рядом
   кто-то положил свою winhttp.dll — и чужой код запущен под видом Полки.
   С этим модулем такая подмена не срабатывает. */
#pragma once
#include <windows.h>

/* Найти функцию name в System32\dll. NULL — нет такой (старая Windows). */
FARPROC sysdll_proc(const wchar_t *dll, const char *name);

/* Обёртки для двух функций, которые нужны в рисовании и окнах. */
BOOL    sys_alpha_blend(HDC dst, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, BLENDFUNCTION blend);
HRESULT sys_dwm_set_attribute(HWND hwnd, DWORD attribute, const void *value, DWORD size);
