/* Окно «Есть обновление»: что нового, кнопки «Обновить» / «Позже» /
   «Пропустить эту версию», полоска загрузки. Выглядит так же, как полка:
   основной вид, «Классика» (Windows 95) или DOS — и меняется вместе с ней.
   Само окно ничего не качает — только показывает и сообщает главному окну,
   что выбрал человек. */
#pragma once
#include <windows.h>
#include "update.h"

enum {
    UW_UPDATE = 1,      /* нажали «Обновить» */
    UW_LATER,           /* «Позже» или закрыли */
    UW_SKIP,            /* «Пропустить эту версию» */
    UW_RESTART,         /* после установки: «Перезапустить» */
};

enum { UW_STYLE_MAIN, UW_STYLE_CLASSIC, UW_STYLE_DOS };

/* Показать окно. Выбор приходит главному окну: PostMessage(owner, msg, UW_*, 0). */
/* activate: TRUE — окно сразу в руках (нажал сам); FALSE — появляется поверх
   всех, но фокус не забирает: что печатал — то и печатаешь. */
void update_window_show(HINSTANCE inst, HWND owner, UINT msg, const UpdateInfo *info, int dpi, int style,
                        BOOL activate);
void update_window_set_style(int style);          /* сменили вид полки — окно тоже */
void update_window_refresh(void);                 /* сменили язык — надписи заново */
void update_window_progress(int percent);         /* 0..100 — идёт установка */
void update_window_finished(BOOL ok, const wchar_t *error);
void update_window_close(void);
BOOL update_window_open(void);
