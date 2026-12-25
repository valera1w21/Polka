/* Небольшой файл целиком: прочитать в память и записать из памяти.
   Так читаются записи Steam и Epic и файл сохранённой полки. */
#pragma once
#include <windows.h>

/* Весь файл, с нулём в конце (память — free). NULL — файла нет, он не читается
   или больше max_bytes. size (можно NULL) — сколько байт прочитано. */
char *filetext_read(const wchar_t *path, DWORD max_bytes, DWORD *size);

/* Записать файл целиком (старый с таким именем заменяется). FALSE — не вышло. */
BOOL filetext_write(const wchar_t *path, const char *bytes, DWORD size);
