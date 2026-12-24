/* Что сейчас показывает полка: какие значки в какой колонке (вкладке),
   что выбрано, что набрано в поиске. Чистая логика без рисования —
   одна на все три вида, поэтому клавиатура везде работает одинаково. */
#pragma once
#include <windows.h>
#include "items.h"

/* Вкладки основного вида. В видах «Классика» и DOS колонки — это сами
   группы (0 Игры, 1 Код, 2 Остальное); свежее из Загрузок («Новое») там
   стоит первым в «Остальном». */
enum { TAB_NEW, TAB_RECENT, TAB_GAMES, TAB_CODE, TAB_OTHER, TAB_ALL, TAB_COUNT };
#define PANE_MAX TAB_COUNT

typedef enum { PANES_TABS, PANES_GROUPS } PaneMode;

typedef struct {
    PaneMode mode;
    int      pane_count;
    int     *idx[PANE_MAX];     /* номера значков из ItemList в каждой колонке */
    int      count[PANE_MAX];
    int      cap;
    int      pane;              /* текущая колонка/вкладка */
    int      pos;               /* выбранный значок в ней */
    int      scroll[PANE_MAX];  /* первый видимый ряд */
    wchar_t  query[64];         /* то, что набрано в поиске */
} Model;

void model_init(Model *m);
void model_free(Model *m);
void model_set_mode(Model *m, PaneMode mode);

/* Пересобрать колонки по списку, «недавним» и строке поиска.
   Выбор по возможности остаётся на том же значке. */
void model_build(Model *m, const ItemList *list, wchar_t recent[][MAX_PATH], int recent_count);

/* Выбрать в текущей колонке значок с таким путём. FALSE — его там нет (выбор не меняется).
   Нужно, когда список значков заменили целиком: номера сдвинулись, а путь тот же. */
BOOL model_select_path(Model *m, const ItemList *list, const wchar_t *path);

int  model_selected(const Model *m);                 /* номер в ItemList или -1 */
int  model_item(const Model *m, int pane, int pos);  /* номер в ItemList или -1 */
const wchar_t *model_pane_title(const Model *m, int pane);

/* Клавиатура. per_row — сколько значков в ряду у текущего вида. */
void model_move(Model *m, int dx, int dy, int per_row);
void model_home_end(Model *m, BOOL end);
void model_next_pane(Model *m, int dir);
void model_select(Model *m, int pane, int pos);
void model_ensure_visible(Model *m, int per_row, int rows);
BOOL model_scroll(Model *m, int pane, int rows_delta, int per_row, int rows);

/* Поиск. TRUE, если строка изменилась (тогда нужен model_build). */
BOOL model_type(Model *m, wchar_t ch);
BOOL model_backspace(Model *m);
BOOL model_clear_query(Model *m);

/* Подходит ли подпись под поиск: без учёта регистра, кусок в любом месте.
   2 — с начала слова, 1 — где-то внутри, 0 — нет. */
int  model_match(const wchar_t *name, const wchar_t *query);
