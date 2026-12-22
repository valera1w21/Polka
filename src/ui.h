/* Общие рисовалки для отдельных окон Полки (обновление, настройки) в трёх
   видах: основной (тёмный, гладкий), «Классика» (Windows 95) и DOS (клетки 8x16).
   Сама полка рисуется своими видами (theme_*.c), а тут — то, что нужно окнам. */
#pragma once
#include <windows.h>

enum { UI_STYLE_MAIN, UI_STYLE_CLASSIC, UI_STYLE_DOS };

/* ---- Основной вид ---- */
#define UI_BG       RGB(23, 24, 29)
#define UI_PANEL    RGB(31, 33, 40)
#define UI_TEXT     RGB(230, 231, 236)
#define UI_MUTED    RGB(141, 146, 160)
#define UI_ACCENT   RGB(74, 136, 232)
#define UI_ACCENT2  RGB(96, 156, 245)
#define UI_BUTTON   RGB(42, 45, 54)
#define UI_BUTTON2  RGB(54, 58, 70)
#define UI_HOVER    RGB(35, 37, 45)
#define UI_GOOD     RGB(110, 200, 140)
#define UI_BAD      RGB(232, 110, 100)

/* ---- Классика ---- */
#define UI95_FACE   RGB(192, 192, 192)
#define UI95_LIGHT  RGB(255, 255, 255)
#define UI95_SHADOW RGB(128, 128, 128)
#define UI95_DARK   RGB(0, 0, 0)
#define UI95_NAVY   RGB(0, 0, 128)
#define UI95_TEAL   RGB(0, 128, 128)

/* WM_PAINT без мигания: draw рисует в память (rc — вся клиентская часть),
   потом картинка разом выводится на экран. */
void  ui_paint_buffered(HWND hwnd, void (*draw)(HDC dc, const RECT *rc, void *ctx), void *ctx);
/* Класс окна Полки (свой значок, обычная стрелка); второй раз — ничего не делает. */
void  ui_register_class(HINSTANCE inst, const wchar_t *name, WNDPROC proc);

HFONT ui_font(int px_height, int weight, const wchar_t *face, DWORD quality);
void  ui_fill(HDC dc, RECT r, COLORREF c);
void  ui_text(HDC dc, HFONT f, COLORREF c, const wchar_t *s, RECT r, UINT flags);
void  ui_bevel(HDC dc, RECT r, BOOL raised, int thickness);            /* рамка 95-го: выпуклая или вдавленная */
void  ui_etched(HDC dc, RECT r, int thickness);                        /* «вырезанная» рамка, как у group box */
void  ui_button95(HDC dc, HFONT f, RECT r, const wchar_t *label, BOOL pressed, BOOL is_default, int thickness);

/* ---- DOS: экран из клеток ---- */
enum { UI_VGA_BLACK = 0, UI_VGA_BLUE = 1, UI_VGA_CYAN = 3, UI_VGA_RED = 4, UI_VGA_MAGENTA = 5, UI_VGA_GREY = 7,
       UI_VGA_DGREY = 8, UI_VGA_LGREEN = 10, UI_VGA_BCYAN = 11, UI_VGA_YELLOW = 14, UI_VGA_WHITE = 15 };

#define UI_CELLS_MAX_COLS 80
#define UI_CELLS_MAX_ROWS 30

typedef struct {
    int     cols, rows;
    wchar_t ch[UI_CELLS_MAX_ROWS][UI_CELLS_MAX_COLS];
    BYTE    fg[UI_CELLS_MAX_ROWS][UI_CELLS_MAX_COLS], bg[UI_CELLS_MAX_ROWS][UI_CELLS_MAX_COLS];
} UiCells;

void ui_cells_clear(UiCells *c, int cols, int rows, int fg, int bg);
/* Текст с клетки (row, col). width < 0 — сколько есть, иначе добить пробелами/обрезать. */
void ui_cells_put(UiCells *c, int row, int col, const wchar_t *s, int width, int fg, int bg);
void ui_cells_center(UiCells *c, int row, int col, const wchar_t *s, int width, int fg, int bg);  /* по середине width */
void ui_cells_repeat(UiCells *c, int row, int col, wchar_t ch, int count, int fg, int bg);         /* ch count раз */
void ui_cells_frame(UiCells *c, int top, int left, int bottom, int right, int fg, int bg);  /* двойная рамка */
void ui_cells_hline(UiCells *c, int row, int left, int right, int fg, int bg);             /* ╟────╢ */
/* Разбить текст по словам на строки шириной width; вернёт, сколько строк заняло. */
int  ui_cells_wrap(UiCells *c, int row, int col, int width, int max_rows, const wchar_t *s, int fg, int bg);
void ui_cells_paint(HDC dc, const UiCells *c, int scale);
int  ui_dos_scale(void);                                                 /* 2 на больших экранах, иначе 1 */
