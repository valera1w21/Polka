/* Настройки полки в реестре: HKCU\Software\Polka.
   Только раздел текущего пользователя — права администратора не нужны.

   Подразделы (значение — имя, обычно полный путь, и число):
     Groups — в какую группу пользователь сам перенёс значок;
     Pins   — свои файлы и папки, добавленные на полку (число — группа);
     Hidden — значки, убранные с полки (сами файлы не трогаются). */
#pragma once
#include <windows.h>

#define SUB_GROUPS L"Groups"
#define SUB_PINS   L"Pins"
#define SUB_HIDDEN L"Hidden"
#define SUB_SEARCH_DIRS L"SearchFolders"   /* свои папки для поиска файлов: путь = 1 */

/* Файл, из которого вид «Классика» берёт значки (например, shell32.dll от Windows 98). */
#define SET_CLASSIC_ICONS L"ClassicIconsFile"
#define SET_UPDATE_AUTO   L"UpdateCheck"      /* 1 — проверять обновления самой (по умолчанию) */
#define SET_UPDATE_SKIP   L"UpdateSkip"       /* версия, которую попросили пропустить */

DWORD settings_get(const wchar_t *name, DWORD fallback);
void  settings_set(const wchar_t *name, DWORD value);
BOOL  settings_get_text(const wchar_t *name, wchar_t *out, DWORD cap);   /* FALSE — нет или пусто */
void  settings_set_text(const wchar_t *name, const wchar_t *text);       /* NULL или «» — удалить */

DWORD settings_sub_get(const wchar_t *sub, const wchar_t *name, DWORD fallback);
void  settings_sub_set(const wchar_t *sub, const wchar_t *name, DWORD value);
void  settings_sub_delete(const wchar_t *sub, const wchar_t *name);
void  settings_sub_clear(const wchar_t *sub);

typedef void (*SettingsEnumFn)(const wchar_t *name, DWORD value, void *ctx);
void  settings_sub_enum(const wchar_t *sub, SettingsEnumFn fn, void *ctx);

/* Недавно запущенные: самые свежие первыми, не больше RECENT_MAX. */
#define RECENT_MAX 12
int   settings_recent_get(wchar_t out[][MAX_PATH], int cap);
void  settings_recent_push(const wchar_t *path);
void  settings_recent_remove(const wchar_t *path);

/* Автозапуск: HKCU\...\Run, значение «Polka». */
BOOL settings_autostart_get(void);
void settings_autostart_set(BOOL on);
