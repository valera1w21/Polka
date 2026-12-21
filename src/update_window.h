/* Окно «Есть обновление»: что нового, кнопки «Обновить» / «Позже» /
   «Пропустить эту версию», полоска загрузки. Само окно ничего не качает —
   оно только показывает и сообщает главному окну, что выбрал человек. */
#pragma once
#include <windows.h>
#include "update.h"

enum {
    UW_UPDATE = 1,      /* нажали «Обновить» */
    UW_LATER,           /* «Позже» или закрыли */
    UW_SKIP,            /* «Пропустить эту версию» */
    UW_RESTART,         /* после установки: «Перезапустить» */
};

/* Показать окно. Выбор приходит главному окну: PostMessage(owner, msg, UW_*, 0). */
void update_window_show(HINSTANCE inst, HWND owner, UINT msg, const UpdateInfo *info, int dpi);
void update_window_progress(int percent);         /* 0..100 — идёт установка */
void update_window_finished(BOOL ok, const wchar_t *error);
void update_window_close(void);
BOOL update_window_open(void);
