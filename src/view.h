/* Вид полки: как нарисовать модель и куда попала мышь.
   Видов три (theme_main.c, theme_classic.c, theme_dos.c), у всех одна модель
   (model.h), поэтому переключение вида не теряет выбор и поиск. */
#pragma once
#include <windows.h>
#include <commctrl.h>
#include "items.h"
#include "model.h"
#include "search.h"
#include "sysstat.h"

typedef enum { HIT_NONE, HIT_ITEM, HIT_PANE, HIT_VIEW, HIT_KEY, HIT_CLOSE, HIT_BACKGROUND, HIT_ROW, HIT_SETTINGS, HIT_STATS } HitKind;

typedef struct {
    HitKind kind;
    int     pane, pos;     /* для HIT_ITEM и HIT_PANE; для HIT_ROW pos — строка поиска */
    int     key;           /* для HIT_KEY: номер F-клавиши 1..10 */
} Hit;

/* Короткая «вспышка» после щелчка или Enter: что нажали и насколько ярко.
   level идёт от 255 до 0 примерно за десятую долю секунды. */
typedef struct {
    HitKind kind;          /* HIT_ITEM, HIT_ROW, HIT_PANE, HIT_VIEW, HIT_SETTINGS */
    int     pane, pos;
    int     level;
} Pulse;

/* Куда попадёт то, что тащат мышью (значок полки или файлы из Проводника). */
typedef struct {
    int pane;      /* колонка или вкладка под мышью; -1 — мимо всех */
    int pos;       /* перед каким по счёту значком встанет: 0…count (count — в конец);
                      -1 — мышь не над значками, а на заголовке колонки или на вкладке */
} DropSpot;

/* Что нарисовать, пока тащат: метку «встанет сюда» или подсветку группы. */
typedef struct {
    BOOL active;
    int  pane;     /* -1 — подсвечивать нечего */
    int  pos;      /* >= 0 — метка перед этим местом; -1 — подсветить колонку (вкладку) целиком */
} DragMark;

typedef struct View View;

typedef struct {
    const wchar_t *name;
    PaneMode       mode;
    void (*open)(View *v);                         /* шрифты и прочее */
    void (*close)(View *v);
    SIZE (*size)(const View *v);
    void (*paint)(const View *v, HDC dc, const RECT *rc);
    Hit  (*hit)(const View *v, POINT pt);
    DropSpot (*drop)(const View *v, POINT pt);     /* куда встанет то, что тащат */
    int  (*per_row)(const View *v);                /* значков в ряду */
    int  (*rows)(const View *v);                   /* видимых рядов */
    int  (*result_rows)(const View *v);            /* видимых строк в результатах поиска */
} Theme;

struct View {
    Model           model;
    const ItemList *list;
    const Theme    *theme;
    int             dpi;
    int             scale;          /* вид DOS: 1 или 2 (одна точка шрифта = scale пикселей) */
    int             hover;          /* значок под мышью (номер в ItemList) или -1 */
    wchar_t         hotkey[40];     /* подпись горячей клавиши, «» — нет */
    BOOL            hotkey_busy;    /* выбранное сочетание занято другой программой */
    wchar_t         status[128];    /* короткое сообщение внизу («Убрано с полки…») */
    const Search   *search;         /* идёт поиск — показываем результаты по разделам, иначе NULL */
    HIMAGELIST      icons256, icons48, icons32, icons16;   /* системные значки разных размеров */
    HFONT           font[4];        /* у каждого вида свои */
    Pulse           pulse;          /* вспышка после щелчка (level 0 — нет) */
    int             icon_size;      /* основной вид: 0 — маленькие, 1 — обычные, 2 — крупные */
    const SysStat  *stats;          /* загрузка компьютера; NULL — выключено в настройках */
    DragMark        drag;           /* что-то тащат над полкой (drag.c) */
};

extern const Theme THEME_MAIN, THEME_CLASSIC, THEME_DOS;

/* ---- общие помощники рисования (draw.c) ---- */
int  px(const View *v, int value);                       /* размер под масштаб экрана */
HFONT make_font(int pixel_height, int weight, const wchar_t *face, DWORD quality);
void fill_rect(HDC dc, const RECT *r, COLORREF color);
COLORREF mix_color(COLORREF a, COLORREF b, int level);    /* level 0 — a, 255 — b */
void     stat_text(int percent, wchar_t *out, size_t cap); /* «12%» или «—», если неизвестно */
COLORREF load_color(int percent);                          /* зелёный → оранжевый → красный */
int  pulse_level(const View *v, HitKind kind, int pane, int pos);  /* 0 — эта штука не вспыхивает */
void fill_round(HDC dc, const RECT *r, COLORREF color, int radius);
void frame_rect(HDC dc, const RECT *r, COLORREF color, int width);
void text_out(HDC dc, HFONT font, COLORREF color, const wchar_t *text, RECT *r, UINT flags);
/* Значок элемента: картинка Steam или системный значок (size — 48, 32 или 16). */
void draw_item_icon(const View *v, HDC dc, const Item *item, int x, int y, int size);
/* Значок строки поиска (size — 32 или 16). */
void draw_row_icon(const View *v, HDC dc, const Row *row, int x, int y, int size);
