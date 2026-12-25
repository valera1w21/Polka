/* Обычные окна Windows «Открыть файл» и «Выбрать папку». */
#pragma once
#include <windows.h>

/* out — буфер на MAX_PATH. filter — как у GetOpenFileName («Имя\0*.exe\0…\0»),
   NULL — все файлы. keep_shortcut: выбрали ярлык — вернуть сам ярлык, а не то,
   куда он ведёт. FALSE — передумали. */
BOOL pick_file(HWND owner, const wchar_t *title, const wchar_t *filter, BOOL keep_shortcut, wchar_t *out);
BOOL pick_folder(HWND owner, const wchar_t *title, wchar_t *out);

/* «Сохранить как». suggested — имя, которое предложить; ext — расширение без точки:
   допишется само, если его не набрали. Про замену существующего файла Windows спросит сама. */
BOOL pick_save_file(HWND owner, const wchar_t *title, const wchar_t *filter, const wchar_t *suggested,
                    const wchar_t *ext, wchar_t *out);
