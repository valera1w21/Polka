/* Вид DOS: экран как у Norton Commander — ровно 80x25 символов, 16 цветов VGA,
   растровый шрифт VGA 8x16 с кириллицей (vga_font.c).
   Всё как в настоящем текстовом режиме: сначала заполняем «видеопамять» 80x25
   (символ + цвет текста + цвет фона в каждой клетке), потом «знакогенератор»
   рисует каждую клетку точка за точкой в картинку 640x400, и она выводится
   на экран как есть или увеличенной ровно в 2 раза. */
#include <windows.h>
#include <strsafe.h>
#include "view.h"
#include "groups.h"
#include "vga_font.h"

enum { COLS = 80, LINES = 25, ITEM_ROW = 3, ITEMS = 17, KIND_W = 7 };
enum { BLACK = 0, BLUE = 1, CYAN = 3, MAGENTA = 5, GREY = 7, LGREEN = 10, BCYAN = 11, YELLOW = 14, WHITE = 15 };

static const COLORREF kVga[16] = {
    RGB(0, 0, 0), RGB(0, 0, 170), RGB(0, 170, 0), RGB(0, 170, 170),
    RGB(170, 0, 0), RGB(170, 0, 170), RGB(170, 85, 0), RGB(170, 170, 170),
    RGB(85, 85, 85), RGB(85, 85, 255), RGB(85, 255, 85), RGB(85, 255, 255),
    RGB(255, 85, 85), RGB(255, 85, 255), RGB(255, 255, 85), RGB(255, 255, 255),
};

static const int kPanelX[GROUP_COUNT] = { 0, 27, 53 };
static const int kPanelW[GROUP_COUNT] = { 27, 26, 27 };
static const wchar_t *const kPath[GROUP_COUNT] = { L"C:\\ПОЛКА\\ИГРЫ", L"C:\\ПОЛКА\\КОД", L"C:\\ПОЛКА\\ПРОЧЕЕ" };
static const wchar_t kMenu[] = L"  Полка    Вид    Группа    Поиск    Настройки";
static const wchar_t *const kKeys[10] = {
    L"Помощь", L"Вид", L"Поиск", L"Группа", L"Пуск", L"Папка", L"Добав", L"Убрать", L"Настр", L"Выход",
};

typedef struct {
    wchar_t ch[LINES][COLS];
    BYTE    fg[LINES][COLS], bg[LINES][COLS];
} Screen;

static void open_(View *v)
{
    vga_font_load();
    v->font[0] = v->font[1] = v->font[2] = v->font[3] = NULL;
}

static void close_(View *v) { (void)v; }
static SIZE size_(const View *v) { SIZE s = { COLS * VGA_W * v->scale, LINES * VGA_H * v->scale }; return s; }
static int per_row_(const View *v) { (void)v; return 1; }
static int rows_(const View *v) { (void)v; return ITEMS; }
static int result_rows_(const View *v) { (void)v; return ITEMS; }

static void put(Screen *s, int row, int col, const wchar_t *text, int width, int fg, int bg)
{
    /* width < 0 — сколько есть; иначе обрезаем/дополняем пробелами до width */
    int n = 0;
    for (; col < COLS && (width < 0 ? text[n] != 0 : n < width); n++, col++) {
        wchar_t c = (width >= 0 && n >= lstrlenW(text)) ? L' ' : text[n];
        s->ch[row][col] = c;
        s->fg[row][col] = (BYTE)fg;
        s->bg[row][col] = (BYTE)bg;
    }
}

static void put_center(Screen *s, int row, int col, const wchar_t *text, int width, int fg, int bg)
{
    int len = lstrlenW(text);
    if (len > width) len = width;
    put(s, row, col, L"", width, fg, bg);
    wchar_t buf[COLS + 1];
    StringCchCopyNW(buf, COLS + 1, text, (size_t)len);
    put(s, row, col + (width - len) / 2, buf, -1, fg, bg);
}

static void repeat(Screen *s, int row, int col, wchar_t c, int count, int fg, int bg)
{
    for (int i = 0; i < count && col + i < COLS; i++) {
        s->ch[row][col + i] = c;
        s->fg[row][col + i] = (BYTE)fg;
        s->bg[row][col + i] = (BYTE)bg;
    }
}

static void build_panel(const View *v, Screen *s, int g)
{
    const Model *m = &v->model;
    int x = kPanelX[g], w = kPanelW[g], inner = w - 2, name_w = inner - KIND_W - 1;
    BOOL active = g == m->pane;

    /* рамка и путь в заголовке */
    put(s, 1, x, L"╔", 1, BCYAN, BLUE);
    repeat(s, 1, x + 1, L'═', inner, BCYAN, BLUE);
    put(s, 1, x + w - 1, L"╗", 1, BCYAN, BLUE);
    wchar_t title[40];
    StringCchPrintfW(title, 40, L" %s ", kPath[g]);
    int tl = lstrlenW(title);
    put(s, 1, x + 1 + (inner - tl) / 2, title, -1, active ? BLACK : BCYAN, active ? CYAN : BLUE);

    put(s, 2, x, L"║", 1, BCYAN, BLUE);
    put_center(s, 2, x + 1, L"Имя", name_w, YELLOW, BLUE);
    put(s, 2, x + 1 + name_w, L"│", 1, BCYAN, BLUE);
    put_center(s, 2, x + 2 + name_w, L"Тип", KIND_W, YELLOW, BLUE);
    put(s, 2, x + w - 1, L"║", 1, BCYAN, BLUE);

    for (int r = 0; r < ITEMS; r++) {
        int row = ITEM_ROW + r, k = m->scroll[g] + r;
        put(s, row, x, L"║", 1, BCYAN, BLUE);
        put(s, row, x + w - 1, L"║", 1, BCYAN, BLUE);
        if (k >= m->count[g]) {
            put(s, row, x + 1, L"", name_w, BCYAN, BLUE);
            put(s, row, x + 1 + name_w, L"│", 1, BCYAN, BLUE);
            put(s, row, x + 2 + name_w, L"", KIND_W, BCYAN, BLUE);
            continue;
        }
        const Item *it = &v->list->items[m->idx[g][k]];
        BOOL dir = lstrcmpW(it->kind, L"<DIR>") == 0;
        BOOL sel = active && k == m->pos;
        /* Щёлкнули — строка на миг вспыхивает жёлтым, как выбор в Norton Commander. */
        int fg = sel ? BLACK : (dir ? WHITE : BCYAN), bg = sel ? (pulse_level(v, HIT_ITEM, g, k) ? YELLOW : CYAN) : BLUE;
        put(s, row, x + 1, it->name, name_w, fg, bg);
        put(s, row, x + 1 + name_w, L"│", 1, sel ? BLACK : BCYAN, bg);
        put_center(s, row, x + 2 + name_w, it->kind, KIND_W, fg, bg);
    }

    put(s, 20, x, L"╟", 1, BCYAN, BLUE);
    repeat(s, 20, x + 1, L'─', name_w, BCYAN, BLUE);
    put(s, 20, x + 1 + name_w, L"┴", 1, BCYAN, BLUE);
    repeat(s, 20, x + 2 + name_w, L'─', KIND_W, BCYAN, BLUE);
    put(s, 20, x + w - 1, L"╢", 1, BCYAN, BLUE);

    /* строка состояния панели: текущий файл и сколько всего */
    put(s, 21, x, L"║", 1, BCYAN, BLUE);
    put(s, 21, x + 1, L"", inner, BCYAN, BLUE);
    int k = active ? m->pos : 0;
    if (k < m->count[g]) {
        const Item *it = &v->list->items[m->idx[g][k]];
        put(s, 21, x + 1, it->name, inner - 8, BCYAN, BLUE);
    }
    wchar_t cnt[16];
    StringCchPrintfW(cnt, 16, L"%d шт.", m->count[g]);
    put(s, 21, x + 1 + inner - lstrlenW(cnt), cnt, -1, BCYAN, BLUE);
    put(s, 21, x + w - 1, L"║", 1, BCYAN, BLUE);

    put(s, 22, x, L"╚", 1, BCYAN, BLUE);
    repeat(s, 22, x + 1, L'═', inner, BCYAN, BLUE);
    put(s, 22, x + w - 1, L"╝", 1, BCYAN, BLUE);
}

/* Поиск: одна панель во всю ширину. Разделы отбиты линиями; «Настройки Windows» —
   на малиновой полосе и зелёным текстом, чтобы не путались с твоими файлами. */
enum { RES_NAME_W = 44 };

static void build_results(const View *v, Screen *s)
{
    const Search *sr = v->search;
    int inner = COLS - 2, detail_w = inner - RES_NAME_W - 1;
    wchar_t title[COLS + 1];

    put(s, 1, 0, L"╔", 1, BCYAN, BLUE);
    repeat(s, 1, 1, L'═', inner, BCYAN, BLUE);
    put(s, 1, COLS - 1, L"╗", 1, BCYAN, BLUE);
    StringCchPrintfW(title, COLS + 1, L" Поиск: %s ", v->model.query);
    int tl = lstrlenW(title) > inner ? inner : lstrlenW(title);
    put(s, 1, 1 + (inner - tl) / 2, title, tl, BLACK, CYAN);

    put(s, 2, 0, L"║", 1, BCYAN, BLUE);
    put_center(s, 2, 1, L"Имя", RES_NAME_W, YELLOW, BLUE);
    put(s, 2, 1 + RES_NAME_W, L"│", 1, BCYAN, BLUE);
    put_center(s, 2, 2 + RES_NAME_W, L"Где / что это", detail_w, YELLOW, BLUE);
    put(s, 2, COLS - 1, L"║", 1, BCYAN, BLUE);

    for (int k = 0; k < ITEMS; k++) {
        int row = ITEM_ROW + k, i = sr->scroll + k;
        put(s, row, 0, L"║", 1, BCYAN, BLUE);
        put(s, row, COLS - 1, L"║", 1, BCYAN, BLUE);
        if (i >= sr->count) {
            put(s, row, 1, L"", RES_NAME_W, BCYAN, BLUE);
            put(s, row, 1 + RES_NAME_W, L"│", 1, BCYAN, BLUE);
            put(s, row, 2 + RES_NAME_W, L"", detail_w, BCYAN, BLUE);
            continue;
        }
        const Row *r = &sr->rows[i];
        BOOL windows = r->section == SEC_SETTINGS;
        if (r->kind == ROW_HEADER) {
            wchar_t text[COLS + 1];
            StringCchPrintfW(text, COLS + 1, r->detail[0] ? L" %s — %s " : L" %s ", r->name, r->detail);
            if (windows) {
                CharUpperBuffW(text, (DWORD)lstrlenW(text));
                repeat(s, row, 1, L'═', inner, WHITE, MAGENTA);
                int len = lstrlenW(text);
                put(s, row, 1 + (inner - len) / 2, text, -1, WHITE, MAGENTA);
            } else {
                repeat(s, row, 1, L'─', inner, BCYAN, BLUE);
                int len = lstrlenW(text);
                put(s, row, 1 + (inner - len) / 2, text, -1, YELLOW, BLUE);
            }
            continue;
        }
        BOOL sel = i == sr->sel;
        int fg = sel ? BLACK : windows ? LGREEN : r->kind == ROW_CALC ? YELLOW : r->folder ? WHITE : BCYAN;
        int bg = sel ? (pulse_level(v, HIT_ROW, 0, i) ? YELLOW : CYAN) : BLUE;
        put(s, row, 1, r->name, RES_NAME_W, fg, bg);
        put(s, row, 1 + RES_NAME_W, L"│", 1, sel ? BLACK : BCYAN, bg);
        /* длинный путь — показываем его конец: «…\Documents\projects» */
        const wchar_t *d = r->detail;
        int dl = lstrlenW(d);
        wchar_t cut[COLS + 1];
        if (dl > detail_w && r->kind == ROW_FILE) {
            StringCchPrintfW(cut, COLS + 1, L"…%s", d + dl - (detail_w - 1));
            d = cut;
        }
        put(s, row, 2 + RES_NAME_W, d, detail_w, sel ? BLACK : (windows ? LGREEN : GREY), bg);
    }

    put(s, 20, 0, L"╟", 1, BCYAN, BLUE);
    repeat(s, 20, 1, L'─', RES_NAME_W, BCYAN, BLUE);
    put(s, 20, 1 + RES_NAME_W, L"┴", 1, BCYAN, BLUE);
    repeat(s, 20, 2 + RES_NAME_W, L'─', detail_w, BCYAN, BLUE);
    put(s, 20, COLS - 1, L"╢", 1, BCYAN, BLUE);

    put(s, 21, 0, L"║", 1, BCYAN, BLUE);
    const Row *cur = search_selected(sr);
    put(s, 21, 1, cur ? (cur->path[0] ? cur->path : cur->section == SEC_SETTINGS ? cur->target : cur->detail) : L"Ничего не найдено", inner, BCYAN, BLUE);
    put(s, 21, COLS - 1, L"║", 1, BCYAN, BLUE);

    put(s, 22, 0, L"╚", 1, BCYAN, BLUE);
    repeat(s, 22, 1, L'═', inner, BCYAN, BLUE);
    put(s, 22, COLS - 1, L"╝", 1, BCYAN, BLUE);
}

static void build(const View *v, Screen *s)
{
    for (int r = 0; r < LINES; r++)
        put(s, r, 0, L"", COLS, BCYAN, BLUE);

    /* меню сверху: справа горячая клавиша и часы */
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t right[64];
    StringCchPrintfW(right, 64, L"%s%s  %02u:%02u ", v->hotkey[0] ? v->hotkey : L"",
                     v->hotkey_busy ? L" занято" : L"", t.wHour, t.wMinute);
    put(s, 0, 0, kMenu, COLS, BLACK, CYAN);
    put(s, 0, COLS - lstrlenW(right), right, -1, BLACK, CYAN);

    if (v->search)
        build_results(v, s);
    else
        for (int g = 0; g < GROUP_COUNT; g++)
            build_panel(v, s, g);

    /* командная строка: тут виден поиск */
    wchar_t cmd[COLS + 1];
    put(s, 23, 0, L"", COLS, GREY, BLACK);
    if (v->status[0]) {
        put(s, 23, 0, v->status, COLS, WHITE, BLACK);
    } else {
        StringCchPrintfW(cmd, COLS + 1, L"C:\\ПОЛКА>%s", v->model.query);
        put(s, 23, 0, cmd, -1, GREY, BLACK);
        put(s, 23, lstrlenW(cmd), L"_", 1, WHITE, BLACK);
    }

    for (int i = 0; i < 10; i++) {
        wchar_t num[4];
        StringCchPrintfW(num, 4, L"%d", i + 1);
        int col = i * 8, nl = lstrlenW(num);
        put(s, 24, col, num, -1, GREY, BLACK);
        put(s, 24, col + nl, kKeys[i], 8 - nl, BLACK, CYAN);
    }
}

/* COLORREF (0x00BBGGRR) -> точка 32-битной картинки (0x00RRGGBB). */
static DWORD dib_color(COLORREF c)
{
    return ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | GetBValue(c);
}

static void paint_(const View *v, HDC dc, const RECT *rc)
{
    static Screen s;    /* 80x25 — немного, но на стеке незачем */
    enum { PX_W = COLS * VGA_W, PX_H = LINES * VGA_H };
    BITMAPINFO bi = { 0 };
    void *bits = NULL;

    build(v, &s);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = PX_W;
    bi.bmiHeader.biHeight = -PX_H;          /* строки сверху вниз */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HBITMAP screen = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!screen) {
        fill_rect(dc, rc, kVga[BLUE]);
        return;
    }

    /* Знакогенератор: каждая клетка — 8x16 точек, бит 1 — цвет текста, 0 — цвет фона. */
    DWORD *pixels = bits;
    for (int r = 0; r < LINES; r++)
        for (int c = 0; c < COLS; c++) {
            const BYTE *glyph = vga_glyph(s.ch[r][c]);
            DWORD fg = dib_color(kVga[s.fg[r][c]]), bg = dib_color(kVga[s.bg[r][c]]);
            for (int y = 0; y < VGA_H; y++) {
                DWORD *line = pixels + (size_t)(r * VGA_H + y) * PX_W + (size_t)c * VGA_W;
                for (int x = 0; x < VGA_W; x++)
                    line[x] = (glyph[y] & (0x80 >> x)) ? fg : bg;
            }
        }

    /* Увеличение без сглаживания: каждая точка становится квадратом scale x scale. */
    HDC mem = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(mem, screen);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, 0, 0, PX_W * v->scale, PX_H * v->scale, mem, 0, 0, PX_W, PX_H, SRCCOPY);
    SelectObject(mem, old);
    DeleteDC(mem);
    DeleteObject(screen);
}

static Hit hit_(const View *v, POINT pt)
{
    Hit h = { HIT_BACKGROUND, -1, -1, 0 };
    int col = pt.x / (VGA_W * v->scale), row = pt.y / (VGA_H * v->scale);

    if (row == 0) {
        static const struct { const wchar_t *word; HitKind kind; int key; } kMenuHits[] = {
            { L"Полка", HIT_KEY, 9 }, { L"Вид", HIT_VIEW, 0 }, { L"Группа", HIT_KEY, 4 },
            { L"Поиск", HIT_KEY, 3 }, { L"Настройки", HIT_SETTINGS, 0 },
        };
        for (size_t i = 0; i < ARRAYSIZE(kMenuHits); i++) {
            int at = (int)(wcsstr(kMenu, kMenuHits[i].word) - kMenu);
            if (col >= at && col < at + lstrlenW(kMenuHits[i].word)) {
                h.kind = kMenuHits[i].kind;
                h.key = kMenuHits[i].key;
            }
        }
        return h;
    }
    if (row == LINES - 1) {
        h.kind = HIT_KEY;
        h.key = col / 8 + 1;
        return h;
    }
    if (v->search) {
        int i = v->search->scroll + row - ITEM_ROW;
        if (row >= ITEM_ROW && row < ITEM_ROW + ITEMS && i < v->search->count &&
            v->search->rows[i].kind != ROW_HEADER) {
            h.kind = HIT_ROW;
            h.pos = i;
        }
        return h;
    }
    for (int g = 0; g < GROUP_COUNT; g++) {
        if (row < 1 || row > 22 || col < kPanelX[g] || col >= kPanelX[g] + kPanelW[g])
            continue;
        h.kind = HIT_PANE;
        h.pane = g;
        int k = v->model.scroll[g] + row - ITEM_ROW;
        if (row >= ITEM_ROW && row < ITEM_ROW + ITEMS && k < v->model.count[g]) {
            h.kind = HIT_ITEM;
            h.pos = k;
        }
    }
    return h;
}

const Theme THEME_DOS = { L"DOS", PANES_GROUPS, open_, close_, size_, paint_, hit_, per_row_, rows_, result_rows_ };
