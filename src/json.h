/* Самое простое чтение JSON: достать значение ключа верхнего уровня.
   Нужно для файлов Epic Games (games.c) — там один плоский объект.
   Текст — в UTF-8, как лежит в файле. Чистые функции, без обращений к системе. */
#pragma once
#include <windows.h>

/* Строка по ключу: "DisplayName": "Fortnite". FALSE — ключа нет или там не строка. */
BOOL json_string(const char *text, const char *key, wchar_t *out, size_t cap);

/* true/false по ключу; ключа нет или там что-то другое — fallback. */
BOOL json_bool(const char *text, const char *key, BOOL fallback);

/* Есть ли в массиве по ключу такая строка: "AppCategories": ["public", "games"].
   FALSE — и когда ключа нет, и когда там не массив. */
BOOL json_array_has(const char *text, const char *key, const char *value);

/* Есть ли такой ключ вообще. */
BOOL json_has(const char *text, const char *key);
