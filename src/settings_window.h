/* Окно настроек Полки — в том же виде, что и полка (основной, Классика, DOS).
   Окно только показывает строки и сообщает, что нажали; что это значит и как
   это сделать — решает главное окно (main.c): оно же и строит список строк. */
#pragma once
#include <windows.h>

typedef enum {
    SR_HEADER,          /* заголовок раздела: «Внешний вид» */
    SR_TOGGLE,          /* вкл/выкл: on */
    SR_CHOICE,          /* выбор из нескольких: value, ←/→ листают */
    SR_BUTTON,          /* действие: «Вернуть убранные значки» (value — пояснение справа) */
} SettingKind;

typedef struct {
    int         id;             /* что это за строка — решает main.c */
    SettingKind kind;
    wchar_t     label[80];
    wchar_t     value[120];
    BOOL        on;             /* для SR_TOGGLE */
    BOOL        danger;         /* красная кнопка («Закрыть Полку») */
} SettingRow;

#define SETTINGS_ROWS_MAX 48

typedef struct {
    SettingRow rows[SETTINGS_ROWS_MAX];
    int        count;
} SettingRows;

/* Что нажали: PostMessage(owner, msg, id строки, шаг).
   Шаг: 0 — нажали (вкл/выкл, кнопка), -1/+1 — листнули выбор влево/вправо. */
void settings_window_show(HINSTANCE inst, HWND owner, UINT msg, int dpi, int style, const SettingRows *rows);
void settings_window_update(const SettingRows *rows, int style);   /* новые значения, выбор остаётся на месте */
void settings_window_close(void);
BOOL settings_window_open(void);
HWND settings_window_hwnd(void);
