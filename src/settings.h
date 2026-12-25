/* Настройки полки в реестре: HKCU\Software\Polka.
   Только раздел текущего пользователя — права администратора не нужны.

   Подразделы (значение — имя, обычно полный путь, и число):
     Groups — в какую группу пользователь сам перенёс значок;
     Pins   — свои файлы и папки, добавленные на полку (число — группа);
     Hidden — значки, убранные с полки (сами файлы не трогаются);
     Order  — свой порядок значков: у каждой группы (значение «0», «1», «2») —
              список путей по порядку (order.h). */
#pragma once
#include <windows.h>

#define SUB_GROUPS L"Groups"
#define SUB_PINS   L"Pins"
#define SUB_HIDDEN L"Hidden"
#define SUB_SEARCH_DIRS L"SearchFolders"   /* свои папки для поиска файлов: путь = 1 */
#define SUB_ORDER  L"Order"

/* Отдельные настройки (вид, горячая клавиша…) — в prefs.h: там их имена,
   значения по умолчанию и проверка. Здесь — только как читать и писать реестр. */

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

/* Список строк одним значением. Он пишется и читается целиком, поэтому другой
   поток никогда не увидит его записанным наполовину.
   get: строки подряд, каждая кончается нулём, после последней — ещё один ноль
   (как REG_MULTI_SZ); память освобождает вызвавший (free). NULL — списка нет. */
wchar_t *settings_sub_get_list(const wchar_t *sub, const wchar_t *name);
void     settings_sub_set_list(const wchar_t *sub, const wchar_t *name, const wchar_t *const *lines, int count);

/* Недавно запущенные: самые свежие первыми, не больше RECENT_MAX. */
#define RECENT_MAX 12
int   settings_recent_get(wchar_t out[][MAX_PATH], int cap);
void  settings_recent_push(const wchar_t *path);
void  settings_recent_remove(const wchar_t *path);
void  settings_recent_clear(void);

/* Автозапуск: HKCU\...\Run, значение «Polka». */
BOOL settings_autostart_get(void);
void settings_autostart_set(BOOL on);

/* Для проверок: работать в другом разделе реестра (например, Software\Polka.Test),
   чтобы не трогать настоящие настройки, и убрать его за собой. Запись автозапуска
   тогда тоже пишется туда, а не в настоящий «Run». Удалить можно только такой,
   подменённый раздел — настоящие настройки settings_delete_root не тронет. */
void settings_use_root(const wchar_t *key);
void settings_delete_root(void);
