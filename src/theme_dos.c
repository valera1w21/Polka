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
#include "ui.h"
#include "lang.h"

enum { COLS = 80, LINES = 25, ITEM_ROW = 3, ITEMS = 17, KIND_W = 7 };
enum { BLACK = 0, BLUE = 1, CYAN = 3, MAGENTA = 5, GREY = 7, LGREEN = 10, BCYAN = 11, YELLOW = 14, WHITE = 15 };

static const int kPanelX[GROUP_COUNT] = { 0, 27, 53 };
static const int kPanelW[GROUP_COUNT] = { 27, 26, 27 };
/* Надписи стоят по клеткам, поэтому и в переводе (lang_en.h) у них своя длина: подпись
   клавиши — не длиннее шести букв, слова меню — на тех же местах, что и в kMenuHits. */
static const wchar_t *const kPath[GROUP_COUNT] = {
    TR_LATER(L"C:\\ПОЛКА\\ИГРЫ"), TR_LATER(L"C:\\ПОЛКА\\КОД"), TR_LATER(L"C:\\ПОЛКА\\ПРОЧЕЕ"),
};
static const wchar_t kMenu[] = TR_LATER(L"  Полка    Вид    Группа    Поиск    Настройки");
static const wchar_t *const kKeys[10] = {
    TR_LATER(L"Помощь"), TR_LATER(L"Вид"), TR_LATER(L"Поиск"), TR_LATER(L"Группа"), TR_LATER(L"Пуск"),
    TR_LATER(L"Папка"), TR_LATER(L"Добав"), TR_LATER(L"Убрать"), TR_LATER(L"Настр"), TR_LATER(L"Выход"),
};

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

static void build_panel(const View *v, UiCells *s, int g)
{
    const Model *m = &v->model;
    int x = kPanelX[g], w = kPanelW[g], inner = w - 2, name_w = inner - KIND_W - 1;
    BOOL active = g == m->pane;
    BOOL target = v->drag.active && v->drag.pane == g;       /* сюда сейчас что-то тащат */
    int mark = target ? v->drag.pos - m->scroll[g] : -1;     /* на какой строке панели метка «встанет сюда» */

    /* рамка и путь в заголовке */
    ui_cells_put(s, 1, x, L"╔", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 1, x + 1, L'═', inner, BCYAN, BLUE);
    ui_cells_put(s, 1, x + w - 1, L"╗", 1, BCYAN, BLUE);
    wchar_t title[40];
    StringCchPrintfW(title, 40, L" %s ", TR(kPath[g]));
    int tl = lstrlenW(title);
    if (target && v->drag.pos < 0)                           /* «ляжет в эту панель» — заголовок жёлтым */
        ui_cells_put(s, 1, x + 1 + (inner - tl) / 2, title, -1, BLACK, YELLOW);
    else
        ui_cells_put(s, 1, x + 1 + (inner - tl) / 2, title, -1, active ? BLACK : BCYAN, active ? CYAN : BLUE);

    ui_cells_put(s, 2, x, L"║", 1, BCYAN, BLUE);
    ui_cells_center(s, 2, x + 1, TR(L"Имя"), name_w, YELLOW, BLUE);
    ui_cells_put(s, 2, x + 1 + name_w, L"│", 1, BCYAN, BLUE);
    ui_cells_center(s, 2, x + 2 + name_w, TR(L"Тип"), KIND_W, YELLOW, BLUE);
    ui_cells_put(s, 2, x + w - 1, L"║", 1, BCYAN, BLUE);

    for (int r = 0; r < ITEMS; r++) {
        int row = ITEM_ROW + r, k = m->scroll[g] + r;
        if (r == mark)                                       /* значок встанет перед этой строкой */
            ui_cells_put(s, row, x, L"▶", 1, YELLOW, BLUE);
        else
            ui_cells_put(s, row, x, L"║", 1, BCYAN, BLUE);
        ui_cells_put(s, row, x + w - 1, L"║", 1, BCYAN, BLUE);
        if (k >= m->count[g]) {
            ui_cells_put(s, row, x + 1, L"", name_w, BCYAN, BLUE);
            ui_cells_put(s, row, x + 1 + name_w, L"│", 1, BCYAN, BLUE);
            ui_cells_put(s, row, x + 2 + name_w, L"", KIND_W, BCYAN, BLUE);
            continue;
        }
        const Item *it = &v->list->items[m->idx[g][k]];
        BOOL dir = lstrcmpW(it->kind, L"<DIR>") == 0;
        BOOL sel = active && k == m->pos;
        /* Щёлкнули — строка на миг вспыхивает жёлтым, как выбор в Norton Commander. */
        int fg = sel ? BLACK : (dir ? WHITE : BCYAN), bg = sel ? (pulse_level(v, HIT_ITEM, g, k) ? YELLOW : CYAN) : BLUE;
        ui_cells_put(s, row, x + 1, it->name, name_w, fg, bg);
        ui_cells_put(s, row, x + 1 + name_w, L"│", 1, sel ? BLACK : BCYAN, bg);
        ui_cells_center(s, row, x + 2 + name_w, it->kind, KIND_W, fg, bg);
    }

    ui_cells_put(s, 20, x, L"╟", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 20, x + 1, L'─', name_w, BCYAN, BLUE);
    ui_cells_put(s, 20, x + 1 + name_w, L"┴", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 20, x + 2 + name_w, L'─', KIND_W, BCYAN, BLUE);
    ui_cells_put(s, 20, x + w - 1, L"╢", 1, BCYAN, BLUE);

    /* строка состояния панели: текущий файл и сколько всего */
    ui_cells_put(s, 21, x, L"║", 1, BCYAN, BLUE);
    ui_cells_put(s, 21, x + 1, L"", inner, BCYAN, BLUE);
    int k = active ? m->pos : 0;
    wchar_t cnt[16];
    StringCchPrintfW(cnt, 16, TR(L"%d шт."), m->count[g]);
    int cnt_len = lstrlenW(cnt);                             /* «8 шт.» и «8 items» разной длины */
    if (k < m->count[g]) {
        const Item *it = &v->list->items[m->idx[g][k]];
        ui_cells_put(s, 21, x + 1, it->name, inner - cnt_len - 2, BCYAN, BLUE);
    }
    ui_cells_put(s, 21, x + 1 + inner - cnt_len, cnt, -1, BCYAN, BLUE);
    ui_cells_put(s, 21, x + w - 1, L"║", 1, BCYAN, BLUE);

    ui_cells_put(s, 22, x, L"╚", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 22, x + 1, L'═', inner, BCYAN, BLUE);
    ui_cells_put(s, 22, x + w - 1, L"╝", 1, BCYAN, BLUE);
}

/* Поиск: одна панель во всю ширину. Разделы отбиты линиями; «Настройки Windows» —
   на малиновой полосе и зелёным текстом, чтобы не путались с твоими файлами. */
enum { RES_NAME_W = 44 };

static void build_results(const View *v, UiCells *s)
{
    const Search *sr = v->search;
    int inner = COLS - 2, detail_w = inner - RES_NAME_W - 1;
    wchar_t title[COLS + 1];

    ui_cells_put(s, 1, 0, L"╔", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 1, 1, L'═', inner, BCYAN, BLUE);
    ui_cells_put(s, 1, COLS - 1, L"╗", 1, BCYAN, BLUE);
    StringCchPrintfW(title, COLS + 1, TR(L" Поиск: %s "), v->model.query);
    int tl = lstrlenW(title) > inner ? inner : lstrlenW(title);
    ui_cells_put(s, 1, 1 + (inner - tl) / 2, title, tl, BLACK, CYAN);

    ui_cells_put(s, 2, 0, L"║", 1, BCYAN, BLUE);
    ui_cells_center(s, 2, 1, TR(L"Имя"), RES_NAME_W, YELLOW, BLUE);
    ui_cells_put(s, 2, 1 + RES_NAME_W, L"│", 1, BCYAN, BLUE);
    ui_cells_center(s, 2, 2 + RES_NAME_W, TR(L"Где / что это"), detail_w, YELLOW, BLUE);
    ui_cells_put(s, 2, COLS - 1, L"║", 1, BCYAN, BLUE);

    for (int k = 0; k < ITEMS; k++) {
        int row = ITEM_ROW + k, i = sr->scroll + k;
        ui_cells_put(s, row, 0, L"║", 1, BCYAN, BLUE);
        ui_cells_put(s, row, COLS - 1, L"║", 1, BCYAN, BLUE);
        if (i >= sr->count) {
            ui_cells_put(s, row, 1, L"", RES_NAME_W, BCYAN, BLUE);
            ui_cells_put(s, row, 1 + RES_NAME_W, L"│", 1, BCYAN, BLUE);
            ui_cells_put(s, row, 2 + RES_NAME_W, L"", detail_w, BCYAN, BLUE);
            continue;
        }
        const Row *r = &sr->rows[i];
        BOOL windows = r->section == SEC_SETTINGS;
        if (r->kind == ROW_HEADER) {
            wchar_t text[COLS + 1];
            StringCchPrintfW(text, COLS + 1, r->detail[0] ? L" %s — %s " : L" %s ", r->name, r->detail);
            if (windows) {
                CharUpperBuffW(text, (DWORD)lstrlenW(text));
                ui_cells_repeat(s, row, 1, L'═', inner, WHITE, MAGENTA);
                int len = lstrlenW(text);
                ui_cells_put(s, row, 1 + (inner - len) / 2, text, -1, WHITE, MAGENTA);
            } else {
                ui_cells_repeat(s, row, 1, L'─', inner, BCYAN, BLUE);
                int len = lstrlenW(text);
                ui_cells_put(s, row, 1 + (inner - len) / 2, text, -1, YELLOW, BLUE);
            }
            continue;
        }
        BOOL sel = i == sr->sel;
        int fg = sel ? BLACK : windows ? LGREEN : r->kind == ROW_CALC ? YELLOW : r->folder ? WHITE : BCYAN;
        int bg = sel ? (pulse_level(v, HIT_ROW, 0, i) ? YELLOW : CYAN) : BLUE;
        ui_cells_put(s, row, 1, r->name, RES_NAME_W, fg, bg);
        ui_cells_put(s, row, 1 + RES_NAME_W, L"│", 1, sel ? BLACK : BCYAN, bg);
        /* длинный путь — показываем его конец: «…\Documents\projects» */
        const wchar_t *d = r->detail;
        int dl = lstrlenW(d);
        wchar_t cut[COLS + 1];
        if (dl > detail_w && r->kind == ROW_FILE) {
            StringCchPrintfW(cut, COLS + 1, L"…%s", d + dl - (detail_w - 1));
            d = cut;
        }
        ui_cells_put(s, row, 2 + RES_NAME_W, d, detail_w, sel ? BLACK : (windows ? LGREEN : GREY), bg);
    }

    ui_cells_put(s, 20, 0, L"╟", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 20, 1, L'─', RES_NAME_W, BCYAN, BLUE);
    ui_cells_put(s, 20, 1 + RES_NAME_W, L"┴", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 20, 2 + RES_NAME_W, L'─', detail_w, BCYAN, BLUE);
    ui_cells_put(s, 20, COLS - 1, L"╢", 1, BCYAN, BLUE);

    ui_cells_put(s, 21, 0, L"║", 1, BCYAN, BLUE);
    const Row *cur = search_selected(sr);
    const wchar_t *about = !cur ? TR(L"Ничего не найдено")       /* внизу — где лежит выбранное */
                         : cur->path[0] ? cur->path
                         : cur->section == SEC_SETTINGS ? cur->target : cur->detail;
    ui_cells_put(s, 21, 1, about, inner, BCYAN, BLUE);
    ui_cells_put(s, 21, COLS - 1, L"║", 1, BCYAN, BLUE);

    ui_cells_put(s, 22, 0, L"╚", 1, BCYAN, BLUE);
    ui_cells_repeat(s, 22, 1, L'═', inner, BCYAN, BLUE);
    ui_cells_put(s, 22, COLS - 1, L"╝", 1, BCYAN, BLUE);
}

static void build(const View *v, UiCells *s)
{
    ui_cells_clear(s, COLS, LINES, BCYAN, BLUE);

    /* меню сверху: справа горячая клавиша и часы */
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t right[64];
    StringCchPrintfW(right, 64, L"%s%s  %02u:%02u ", v->hotkey[0] ? v->hotkey : L"",
                     v->hotkey_busy ? TR(L" занято") : L"", t.wHour, t.wMinute);
    ui_cells_put(s, 0, 0, TR(kMenu), COLS, BLACK, CYAN);
    ui_cells_put(s, 0, COLS - lstrlenW(right), right, -1, BLACK, CYAN);

    if (v->search)
        build_results(v, s);
    else
        for (int g = 0; g < GROUP_COUNT; g++)
            build_panel(v, s, g);

    /* командная строка: тут виден поиск */
    wchar_t cmd[COLS + 1];
    ui_cells_put(s, 23, 0, L"", COLS, GREY, BLACK);
    if (v->status[0]) {
        ui_cells_put(s, 23, 0, v->status, COLS, WHITE, BLACK);
    } else {
        StringCchPrintfW(cmd, COLS + 1, TR(L"C:\\ПОЛКА>%s"), v->model.query);
        ui_cells_put(s, 23, 0, cmd, -1, GREY, BLACK);
        ui_cells_put(s, 23, lstrlenW(cmd), L"_", 1, WHITE, BLACK);
    }

    if (v->stats) {                          /* справа в командной строке — загрузка компьютера */
        wchar_t c[8], r[8], g[8], line[48];
        stat_text(v->stats->cpu, c, 8);
        stat_text(v->stats->ram, r, 8);
        stat_text(v->stats->gpu, g, 8);
        StringCchPrintfW(line, 48, TR(L"ЦП %s  ОЗУ %s  ГП %s "), c, r, g);
        ui_cells_put(s, 23, COLS - lstrlenW(line), line, -1, BCYAN, BLACK);
    }

    for (int i = 0; i < 10; i++) {
        wchar_t num[4];
        StringCchPrintfW(num, 4, L"%d", i + 1);
        int col = i * 8, nl = lstrlenW(num);
        ui_cells_put(s, 24, col, num, -1, GREY, BLACK);
        ui_cells_put(s, 24, col + nl, TR(kKeys[i]), 8 - nl, BLACK, CYAN);
    }
}

/* Как в текстовом режиме: сначала «видеопамять» 80x25, потом знакогенератор
   рисует её точка за точкой и увеличивает ровно в scale раз (ui.c). */
static void paint_(const View *v, HDC dc, const RECT *rc)
{
    static UiCells s;   /* 80x25 клеток — на стеке незачем */
    (void)rc;
    build(v, &s);
    ui_cells_paint(dc, &s, v->scale);
}

static Hit hit_(const View *v, POINT pt)
{
    Hit h = { HIT_BACKGROUND, -1, -1, 0 };
    int col = pt.x / (VGA_W * v->scale), row = pt.y / (VGA_H * v->scale);

    if (row == 0) {
        static const struct { const wchar_t *word; HitKind kind; int key; } kMenuHits[] = {
            { TR_LATER(L"Полка"), HIT_KEY, 9 }, { TR_LATER(L"Вид"), HIT_VIEW, 0 }, { TR_LATER(L"Группа"), HIT_KEY, 4 },
            { TR_LATER(L"Поиск"), HIT_KEY, 3 }, { TR_LATER(L"Настройки"), HIT_SETTINGS, 0 },
        };
        const wchar_t *menu = TR(kMenu);             /* слова ищем в той строке, что на экране */
        for (size_t i = 0; i < ARRAYSIZE(kMenuHits); i++) {
            const wchar_t *word = TR(kMenuHits[i].word), *found = wcsstr(menu, word);
            int at = found ? (int)(found - menu) : -1;
            if (at >= 0 && col >= at && col < at + lstrlenW(word)) {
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
    if (row == LINES - 2 && v->stats && col >= COLS - 24) {
        h.kind = HIT_STATS;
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

/* Над строками панели — место между ними (верхняя половина строки — перед ней,
   нижняя — после); над рамкой и заголовком панели — «в эту панель». */
static DropSpot drop_(const View *v, POINT pt)
{
    DropSpot s = { -1, -1 };
    int cell_h = VGA_H * v->scale, col = pt.x / (VGA_W * v->scale), row = pt.y / cell_h;
    for (int g = 0; !v->search && g < GROUP_COUNT; g++) {
        if (row < 1 || row > 22 || col < kPanelX[g] || col >= kPanelX[g] + kPanelW[g])
            continue;
        s.pane = g;
        if (row >= ITEM_ROW && row < ITEM_ROW + ITEMS) {
            int k = v->model.scroll[g] + (pt.y + cell_h / 2) / cell_h - ITEM_ROW, n = v->model.count[g];
            s.pos = k > n ? n : k;
        }
        break;
    }
    return s;
}

const Theme THEME_DOS = { L"DOS", PANES_GROUPS, open_, close_, size_, paint_, hit_, drop_, per_row_, rows_, result_rows_ };
