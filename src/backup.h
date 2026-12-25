/* Сохранить полку в файл и вернуть из файла — чтобы после переустановки Windows
   (или на другом компьютере) не собирать её заново.

   В файле — то же, что Полка хранит в реестре: настройки, кто в какой группе,
   свой порядок значков, свои файлы и папки, убранные значки, свои папки для
   поиска, «Недавние». Это обычный текст — его можно открыть Блокнотом.
   Самих программ, игр и файлов в нём нет: только пути к ним.

   Пути внутри твоей папки пользователя пишутся как %USERPROFILE%\… — если на
   новой Windows тебя зовут иначе, они всё равно совпадут.

   Загрузка заменяет нынешние группы, порядок и свои значки теми, что в файле.
   Файл мог прислать кто угодно, поэтому из него берётся только понятное и
   безопасное: числа — в своих пределах, пути — на своих дисках (сетевые
   «\\сервер\…» пропускаются), ничего не запускается. */
#pragma once
#include <windows.h>

typedef enum {
    BACKUP_OK,
    BACKUP_CANT_READ,      /* файла нет, он не читается или слишком большой */
    BACKUP_NOT_OURS,       /* это не сохранённая полка */
    BACKUP_NEWER,          /* файл от более новой Полки — сначала обновись */
} BackupResult;

typedef struct {
    int settings;          /* настроек */
    int pins;              /* своих файлов и папок */
    int groups;            /* переносов между группами */
    int ordered;           /* значков со своим местом */
    int hidden;            /* убранных значков */
    int folders;           /* своих папок для поиска */
    int skipped;           /* строк, которые не взяли (сетевые пути, непонятное) */
} BackupReport;

BOOL backup_save(const wchar_t *file);                              /* FALSE — не получилось записать */
BackupResult backup_load(const wchar_t *file, BackupReport *report);

/* ---- Чистые функции (для проверок) ---- */

/* C:\Users\ivan\Desktop\x.lnk → %USERPROFILE%\Desktop\x.lnk и обратно.
   profile — папка пользователя без «\» на конце. */
void backup_pack_path(const wchar_t *path, const wchar_t *profile, wchar_t *out, size_t cap);
void backup_unpack_path(const wchar_t *text, const wchar_t *profile, wchar_t *out, size_t cap);

/* Годится ли путь из файла: «C:\…» на своём диске; если allow_address — ещё и
   адрес игры вроде steam://rungameid/620. Сетевые пути не годятся никогда. */
BOOL backup_path_ok(const wchar_t *path, BOOL allow_address);
