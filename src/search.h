/* Результаты поиска, разложенные по разделам, как в «Пуске»:
     Калькулятор → На полке → Программы → Файлы и папки → Настройки Windows.
   Настройки Windows — последним отдельным разделом, чтобы не путались
   с твоими программами, играми и файлами. Чистая логика без рисования. */
#pragma once
#include <windows.h>
#include "items.h"
#include "apps.h"
#include "filesearch.h"

typedef enum { SEC_CALC, SEC_SHELF, SEC_APPS, SEC_FILES, SEC_SETTINGS, SEC_COUNT } Section;
typedef enum { ROW_HEADER, ROW_CALC, ROW_SHELF, ROW_APP, ROW_FILE, ROW_MORE, ROW_SETTING } RowKind;

typedef struct {
    RowKind kind;
    Section section;
    wchar_t name[160];
    wchar_t detail[MAX_PATH];        /* путь, пояснение; у заголовка — «ищу…» */
    wchar_t target[MAX_PATH * 2];    /* что запустить */
    wchar_t path[MAX_PATH];          /* файл на диске (для «Показать в папке», «На полку»), иначе «» */
    int     icon;                    /* системный значок или -1 */
    HBITMAP picture;                 /* картинка игры (для значков с полки) */
    int     item;                    /* номер в ItemList для ROW_SHELF, иначе -1 */
    BOOL    folder;
} Row;

typedef struct {
    Row *rows;
    int  count, cap;
    int  sel;        /* выбранная строка (никогда не заголовок), -1 — нечего выбрать */
    int  scroll;     /* первая видимая строка */
} Search;

/* Собрать заново. files — последний ответ поиска файлов (может быть NULL),
   files_pending — поиск файлов ещё идёт. Выбор по возможности остаётся на месте. */
void search_build(Search *s, const wchar_t *query, const ItemList *items, const AppList *apps,
                  const FileResults *files, BOOL files_pending);
void search_free(Search *s);

/* Что показывать в поиске (из настроек): калькулятор и раздел «Настройки Windows». */
void search_set_options(BOOL calculator, BOOL windows_settings);

const wchar_t *search_section_title(Section sec);
const Row     *search_selected(const Search *s);

void search_move(Search *s, int delta);          /* стрелки: через заголовки перескакиваем */
void search_next_section(Search *s, int dir);    /* Tab: к первой строке следующего раздела */
void search_select(Search *s, int row);
void search_ensure_visible(Search *s, int rows);
BOOL search_scroll(Search *s, int delta, int rows);
