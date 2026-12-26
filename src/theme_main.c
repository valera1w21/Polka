/* Основной вид (вариант 6 с холста): слева группы, справа поиск и сетка
   крупных значков выбранной группы, внизу подсказки по клавишам. */
#include <windows.h>
#include <strsafe.h>
#include "view.h"
#include "groups.h"
#include "lang.h"

enum {
    W = 900, H = 540, SIDEBAR = 200, PAD = 18,
    SEARCH_H = 38, TITLE_Y = 70, GRID_Y = 100,
    TAB_H = 38, TABS_Y = 58, GRID_H = 400,
    STATS_Y = 318, STATS_H = 132,     /* плашка «Компьютер» в левой колонке */
};

#define C_BG       RGB(23, 24, 29)
#define C_SIDE     RGB(29, 31, 37)
#define C_ACTIVE   RGB(42, 45, 54)
#define C_HOVER    RGB(35, 37, 45)
#define C_FIELD    RGB(34, 36, 43)
#define C_BORDER   RGB(47, 50, 60)
#define C_TEXT     RGB(230, 231, 236)
#define C_MUTED    RGB(141, 146, 160)
#define C_SCROLL   RGB(70, 74, 88)

enum { F_LABEL, F_HEAD, F_SMALL, F_TITLE };

static COLORREF tab_color(int tab)
{
    static const COLORREF c[TAB_COUNT] = {
        RGB(110, 170, 240),                                   /* Новое */
        RGB(141, 146, 160), RGB(208, 138, 69), RGB(70, 170, 150), RGB(147, 130, 196), RGB(201, 204, 214),
    };
    return c[tab];
}

static COLORREF group_color(int group) { return tab_color(TAB_GAMES + group); }

static void open_(View *v)
{
    v->font[F_LABEL] = make_font(px(v, 12), FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
    v->font[F_HEAD] = make_font(px(v, 14), FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
    v->font[F_SMALL] = make_font(px(v, 12), FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
    v->font[F_TITLE] = make_font(px(v, 17), FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
}

static void close_(View *v)
{
    for (int i = 0; i < 4; i++)
        DeleteObject(v->font[i]);
}

static SIZE size_(const View *v) { SIZE s = { px(v, W), px(v, H) }; return s; }
/* Размер значков (настройка): маленькие, обычные, крупные — сетка подстраивается. */
static const struct { int icon, cell_h, per_row, rows; } kSizes[3] = {
    { 36, 80, 7, 5 },       /* маленькие */
    { 48, 100, 6, 4 },      /* обычные */
    { 64, 133, 5, 3 },      /* крупные */
};

static int size_index(const View *v) { return v->icon_size >= 0 && v->icon_size < 3 ? v->icon_size : 1; }
static int per_row_(const View *v) { return kSizes[size_index(v)].per_row; }
static int rows_(const View *v) { return kSizes[size_index(v)].rows; }
static int cell_h(const View *v) { return px(v, kSizes[size_index(v)].cell_h); }
static int icon_px(const View *v) { return px(v, kSizes[size_index(v)].icon); }

static RECT tab_rect(const View *v, int tab)
{
    RECT r = { px(v, 12), px(v, TABS_Y + tab * (TAB_H + 4)), px(v, SIDEBAR - 12), 0 };
    r.bottom = r.top + px(v, TAB_H);
    return r;
}

/* Внизу слева две кнопки рядом: «Вид» и «Настройки». */
static RECT view_button(const View *v)
{
    RECT r = { px(v, 12), px(v, H - 16 - 34), px(v, SIDEBAR / 2 - 3), px(v, H - 16) };
    return r;
}

static RECT settings_button(const View *v)
{
    RECT r = { px(v, SIDEBAR / 2 + 3), px(v, H - 16 - 34), px(v, SIDEBAR - 12), px(v, H - 16) };
    return r;
}

static RECT grid_rect(const View *v)
{
    RECT r = { px(v, SIDEBAR + PAD), px(v, GRID_Y), px(v, W - PAD), px(v, GRID_Y + GRID_H) };
    return r;
}

static int cell_w(const View *v) { RECT g = grid_rect(v); return (g.right - g.left) / per_row_(v); }

static RECT stats_rect(const View *v)
{
    RECT r = { px(v, 12), px(v, STATS_Y), px(v, SIDEBAR - 12), px(v, STATS_Y + STATS_H) };
    return r;
}

/* «Компьютер»: сколько занято процессора, памяти и видеокарты — полосками.
   Щелчок по плашке открывает «Глазок» (подробно, по программам). */
static void paint_stats(const View *v, HDC dc)
{
    static const wchar_t *const kNames[3] = { TR_LATER(L"ЦП"), TR_LATER(L"Память"), TR_LATER(L"Видео") };
    if (!v->stats)
        return;
    RECT box = stats_rect(v);
    fill_round(dc, &box, mix_color(C_BG, C_SIDE, pulse_level(v, HIT_STATS, 0, 0) ? 0 : 128), px(v, 12));
    RECT head = { box.left + px(v, 12), box.top + px(v, 8), box.right - px(v, 10), box.top + px(v, 26) };
    text_out(dc, v->font[F_SMALL], C_MUTED, TR(L"Компьютер"), &head, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    int values[3] = { v->stats->cpu, v->stats->ram, v->stats->gpu };
    for (int i = 0; i < 3; i++) {
        int y = box.top + px(v, 30) + i * px(v, 24);
        RECT label = { box.left + px(v, 12), y, box.right - px(v, 12), y + px(v, 16) };
        wchar_t value[16];
        stat_text(values[i], value, 16);
        text_out(dc, v->font[F_SMALL], C_TEXT, TR(kNames[i]), &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        text_out(dc, v->font[F_SMALL], C_TEXT, value, &label, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        RECT track = { label.left, y + px(v, 18), label.right, y + px(v, 21) };
        fill_round(dc, &track, C_ACTIVE, px(v, 3));
        if (values[i] > 0) {
            RECT bar = track;
            bar.right = track.left + (track.right - track.left) * values[i] / 100;
            if (bar.right - bar.left >= px(v, 3))
                fill_round(dc, &bar, load_color(values[i]), px(v, 3));
        }
    }
    RECT more = { box.left + px(v, 12), box.bottom - px(v, 26), box.right - px(v, 10), box.bottom - px(v, 6) };
    text_out(dc, v->font[F_SMALL], RGB(110, 170, 240), TR(L"Посмотреть всё  ›"), &more, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static void paint_sidebar(const View *v, HDC dc)
{
    const Model *m = &v->model;
    RECT side = { 0, 0, px(v, SIDEBAR), px(v, H) };
    fill_rect(dc, &side, C_SIDE);

    RECT title = { px(v, 22), px(v, 16), side.right, px(v, 44) };
    text_out(dc, v->font[F_TITLE], C_TEXT, TR(L"Полка"), &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    for (int t = 0; t < TAB_COUNT; t++) {
        RECT r = tab_rect(v, t);
        int flash = pulse_level(v, HIT_PANE, t, 0);
        BOOL target = v->drag.active && v->drag.pane == t;   /* сюда сейчас что-то тащат */
        if (target)
            fill_round(dc, &r, mix_color(C_ACTIVE, tab_color(t), 96), px(v, 10));
        else if (t == m->pane || flash)
            fill_round(dc, &r, mix_color(t == m->pane ? C_ACTIVE : C_SIDE, tab_color(t), flash / 4), px(v, 10));
        RECT dot = { r.left + px(v, 12), (r.top + r.bottom) / 2 - px(v, 4), 0, 0 };
        dot.right = dot.left + px(v, 8);
        dot.bottom = dot.top + px(v, 8);
        fill_round(dc, &dot, tab_color(t), px(v, 8));
        RECT label = { r.left + px(v, 30), r.top, r.right - px(v, 10), r.bottom };
        text_out(dc, v->font[F_HEAD], C_TEXT, model_pane_title(m, t), &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        wchar_t n[16];
        StringCchPrintfW(n, 16, L"%d", m->count[t]);
        text_out(dc, v->font[F_SMALL], C_MUTED, n, &label, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    paint_stats(v, dc);

    /* Горячая клавиша и кнопка «Вид». */
    wchar_t hk[64];
    StringCchPrintfW(hk, 64, v->hotkey[0] ? (v->hotkey_busy ? TR(L"%s — занято") : TR(L"Открыть: %s")) : L"%s",
                     v->hotkey[0] ? v->hotkey : TR(L"Горячая клавиша выключена"));
    RECT hkr = { px(v, 22), px(v, H - 16 - 34 - 30), side.right - px(v, 8), px(v, H - 16 - 40) };
    text_out(dc, v->font[F_SMALL], v->hotkey_busy ? RGB(214, 120, 100) : C_MUTED, hk, &hkr,
             DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    RECT b = view_button(v);
    fill_rect(dc, &b, mix_color(C_SIDE, C_BORDER, pulse_level(v, HIT_VIEW, 0, 0)));
    frame_rect(dc, &b, C_BORDER, px(v, 1));
    text_out(dc, v->font[F_LABEL], C_TEXT, TR(L"Вид  F2"), &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    b = settings_button(v);
    fill_rect(dc, &b, mix_color(C_SIDE, C_BORDER, pulse_level(v, HIT_SETTINGS, 0, 0)));
    frame_rect(dc, &b, C_BORDER, px(v, 1));
    text_out(dc, v->font[F_LABEL], C_TEXT, TR(L"Настройки"), &b, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void paint_search(const View *v, HDC dc)
{
    const Model *m = &v->model;
    RECT box = { px(v, SIDEBAR + PAD), px(v, 16), px(v, W - PAD), px(v, 16 + SEARCH_H) };
    fill_round(dc, &box, C_BORDER, px(v, 10));
    RECT inner = box;
    InflateRect(&inner, -px(v, 1), -px(v, 1));
    fill_round(dc, &inner, C_FIELD, px(v, 10));
    RECT t = { box.left + px(v, 14), box.top, box.right - px(v, 14), box.bottom };
    if (m->query[0]) {
        text_out(dc, v->font[F_HEAD], C_TEXT, m->query, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SIZE ext;
        GetTextExtentPoint32W(dc, m->query, lstrlenW(m->query), &ext);
        RECT caret = { t.left + ext.cx + px(v, 2), box.top + px(v, 10), 0, box.bottom - px(v, 10) };
        caret.right = caret.left + px(v, 2);
        fill_rect(dc, &caret, C_TEXT);           /* курсор ввода — просто полоска */
    } else {
        text_out(dc, v->font[F_HEAD], C_MUTED, TR(L"Начни печатать, чтобы найти…"), &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
}

/* Пока тащат: полоска там, куда встанет значок, или рамка вокруг всей группы
   (когда на полку кладут файлы — они лягут в эту группу). */
static void paint_drag_mark(const View *v, HDC dc)
{
    const Model *m = &v->model;
    int pane = m->pane, n = m->count[pane];
    RECT g = grid_rect(v);
    if (!v->drag.active || v->drag.pane != pane)
        return;
    if (v->drag.pos < 0 || n == 0) {
        RECT frame = { g.left - px(v, 4), g.top - px(v, 4), g.right + px(v, 2), g.bottom };
        frame_rect(dc, &frame, tab_color(pane), px(v, 2));
        return;
    }
    int per_row = per_row_(v), cw = cell_w(v), ch = cell_h(v);
    BOOL at_end = v->drag.pos >= n;                  /* в конец: справа от последнего значка */
    int cell = at_end ? n - 1 : v->drag.pos;
    int row = cell / per_row - m->scroll[pane];
    if (row < 0 || row >= rows_(v))
        return;
    int x = g.left + (cell % per_row) * cw + (at_end ? cw : 0);
    RECT bar = { x - px(v, 2), g.top + row * ch + px(v, 8), x + px(v, 2), g.top + (row + 1) * ch - px(v, 8) };
    fill_round(dc, &bar, C_TEXT, px(v, 2));
}

static void paint_grid(const View *v, HDC dc)
{
    const Model *m = &v->model;
    int pane = m->pane, n = m->count[pane];
    RECT g = grid_rect(v);
    wchar_t title[80];

    StringCchPrintfW(title, 80, L"%s  ·  %d", model_pane_title(m, pane), n);
    RECT tr = { g.left + px(v, 4), px(v, TITLE_Y), g.right, px(v, TITLE_Y + 20) };
    text_out(dc, v->font[F_HEAD], C_MUTED, title, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (n == 0) {
        RECT msg = { g.left, g.top + px(v, 40), g.right, g.top + px(v, 120) };
        const wchar_t *text = m->query[0] ? TR(L"Ничего не найдено. Backspace — стереть, Esc — очистить поиск.")
                            : pane == TAB_RECENT ? TR(L"Здесь появится то, что ты запускал через полку.")
                            : pane == TAB_NEW ? TR(L"Здесь появится то, что ты скачаешь, — сразу, как только докачается.")
                            : TR(L"Пусто. Перетащи сюда файл или папку мышью — или правая кнопка → «Добавить файл».");
        text_out(dc, v->font[F_LABEL], C_MUTED, text, &msg, DT_CENTER | DT_WORDBREAK);
        return;
    }

    int per_row = per_row_(v), rows = rows_(v);
    int cw = cell_w(v), ch = cell_h(v), first = m->scroll[pane] * per_row;
    for (int k = first; k < n && k < first + rows * per_row; k++) {
        const Item *it = &v->list->items[m->idx[pane][k]];
        RECT cell = { g.left + (k % per_row) * cw, g.top + (k / per_row - m->scroll[pane]) * ch, 0, 0 };
        cell.right = cell.left + cw;
        cell.bottom = cell.top + ch;
        RECT bg = cell;
        InflateRect(&bg, -px(v, 3), -px(v, 3));
        /* Щёлкнули — плитка на миг подсвечивается цветом группы и «нажимается» на 2 точки. */
        int flash = pulse_level(v, HIT_ITEM, pane, k);
        if (k == m->pos) {
            fill_round(dc, &bg, group_color(it->group), px(v, 12));
            RECT in = bg;
            InflateRect(&in, -px(v, 2), -px(v, 2));
            fill_round(dc, &in, mix_color(C_ACTIVE, group_color(it->group), flash / 3), px(v, 10));
        } else if (m->idx[pane][k] == v->hover) {
            fill_round(dc, &bg, C_HOVER, px(v, 12));
        }
        /* Значок растёт вместе с масштабом экрана (125%, 150%...) — картинки грузятся крупными, поэтому не мылятся. */
        int isz = icon_px(v);
        draw_item_icon(v, dc, it, cell.left + (cw - isz) / 2, cell.top + px(v, 10) + px(v, 2) * flash / 255, isz);
        RECT label = { cell.left + px(v, 6), cell.top + px(v, 10) + isz + px(v, 6), cell.right - px(v, 6), cell.bottom - px(v, 4) };
        text_out(dc, v->font[F_LABEL], C_TEXT, it->name, &label,
                 DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    }

    int rows_total = (n + per_row - 1) / per_row;
    if (rows_total > rows) {
        int h = g.bottom - g.top;
        RECT bar = { g.right + px(v, 4), g.top + h * m->scroll[pane] / rows_total, g.right + px(v, 8), 0 };
        bar.bottom = bar.top + h * rows / rows_total;
        fill_round(dc, &bar, C_SCROLL, px(v, 4));
    }
}

/* ---- Результаты поиска: список по разделам, как в «Пуске» ---- */

enum { LIST_Y = 66, ROW_H = 40 };
#define C_WIN_BAND  RGB(27, 35, 50)     /* фон раздела «Настройки Windows» — синеватый */
#define C_WIN_TEXT  RGB(110, 170, 240)  /* его заголовок */
#define C_WIN_SEL   RGB(40, 54, 78)

static RECT list_rect(const View *v)
{
    RECT r = { px(v, SIDEBAR + PAD), px(v, LIST_Y), px(v, W - PAD), px(v, H - 40) };
    return r;
}

static int result_rows_(const View *v)
{
    RECT r = list_rect(v);
    return (r.bottom - r.top) / px(v, ROW_H);
}

static void paint_results(const View *v, HDC dc)
{
    const Search *s = v->search;
    RECT area = list_rect(v);
    int rows = result_rows_(v), rh = px(v, ROW_H);

    for (int k = 0; k < rows && s->scroll + k < s->count; k++) {
        int i = s->scroll + k;
        const Row *row = &s->rows[i];
        BOOL windows = row->section == SEC_SETTINGS;
        RECT r = { area.left, area.top + k * rh, area.right - px(v, 10), area.top + (k + 1) * rh };

        /* Раздел «Настройки Windows» лежит на своей синеватой подложке —
           сразу видно, что это уже не твои файлы и игры, а сама Windows. */
        if (windows) {
            RECT band = r;
            if (row->kind == ROW_HEADER)
                band.top += px(v, 6);
            fill_rect(dc, &band, C_WIN_BAND);
        }
        if (row->kind == ROW_HEADER) {
            RECT t = { r.left + px(v, 10), r.top + px(v, 14), r.right - px(v, 10), r.bottom };
            text_out(dc, v->font[F_TITLE], windows ? C_WIN_TEXT : C_TEXT, row->name, &t,
                     DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if (row->detail[0])
                text_out(dc, v->font[F_SMALL], C_MUTED, row->detail, &t, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }
        int flash = pulse_level(v, HIT_ROW, 0, i);
        if (i == s->sel) {
            RECT sel = r;
            InflateRect(&sel, 0, -px(v, 2));
            fill_round(dc, &sel, mix_color(windows ? C_WIN_SEL : C_ACTIVE, C_WIN_TEXT, flash / 3), px(v, 10));
        }
        int isz = px(v, 32);
        draw_row_icon(v, dc, row, r.left + px(v, 10) + px(v, 2) * flash / 255, r.top + (rh - isz) / 2, isz);
        RECT name = { r.left + px(v, 10) + isz + px(v, 12), r.top + px(v, 3), r.right - px(v, 10), r.top + rh / 2 + px(v, 2) };
        RECT detail = { name.left, r.top + rh / 2, name.right, r.bottom - px(v, 3) };
        text_out(dc, v->font[F_HEAD], C_TEXT, row->name, &name, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);
        text_out(dc, v->font[F_SMALL], windows ? C_WIN_TEXT : C_MUTED, row->detail, &detail,
                 DT_LEFT | DT_TOP | DT_SINGLELINE | DT_PATH_ELLIPSIS);
    }

    if (s->count > rows) {
        int h = area.bottom - area.top;
        RECT bar = { area.right - px(v, 4), area.top + h * s->scroll / s->count, area.right, 0 };
        bar.bottom = bar.top + h * rows / s->count;
        fill_round(dc, &bar, C_SCROLL, px(v, 4));
    }
}

static void paint_(const View *v, HDC dc, const RECT *rc)
{
    fill_rect(dc, rc, C_BG);
    paint_sidebar(v, dc);
    paint_search(v, dc);
    if (v->search) {
        paint_results(v, dc);
    } else {
        paint_grid(v, dc);
        paint_drag_mark(v, dc);
    }

    RECT foot = { px(v, SIDEBAR + PAD + 4), px(v, H - 32), px(v, W - PAD), px(v, H - 12) };
    text_out(dc, v->font[F_SMALL], v->status[0] ? C_TEXT : C_MUTED,
             v->status[0] ? v->status
             : v->search ? TR(L"↑↓ выбор  ·  Enter открыть  ·  Tab следующий раздел  ·  правая кнопка — на полку  ·  Esc стереть поиск")
                         : TR(L"↑↓←→ выбор  ·  Enter запуск  ·  Tab группа  ·  печатай — поиск  ·  Del убрать  ·  Esc закрыть"),
             &foot, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

/* Кнопки слева внизу и плашка «Компьютер» — они есть и при поиске, и без него. */
static BOOL sidebar_hit(const View *v, POINT pt, Hit *h)
{
    RECT view = view_button(v), settings = settings_button(v), stats = stats_rect(v);
    if (PtInRect(&view, pt))
        h->kind = HIT_VIEW;
    else if (PtInRect(&settings, pt))
        h->kind = HIT_SETTINGS;
    else if (v->stats && PtInRect(&stats, pt))
        h->kind = HIT_STATS;
    else
        return FALSE;
    return TRUE;
}

static Hit hit_(const View *v, POINT pt)
{
    Hit h = { HIT_BACKGROUND, -1, -1, 0 };
    if (sidebar_hit(v, pt, &h))
        return h;
    if (v->search) {
        RECT area = list_rect(v);
        if (!PtInRect(&area, pt))
            return h;
        int i = v->search->scroll + (pt.y - area.top) / px(v, ROW_H);
        if (i < v->search->count && v->search->rows[i].kind != ROW_HEADER) {
            h.kind = HIT_ROW;
            h.pos = i;
        }
        return h;
    }
    for (int t = 0; t < TAB_COUNT; t++) {
        RECT r = tab_rect(v, t);
        if (PtInRect(&r, pt)) { h.kind = HIT_PANE; h.pane = t; return h; }
    }
    RECT g = grid_rect(v);
    if (!PtInRect(&g, pt))
        return h;
    int col = (pt.x - g.left) / cell_w(v);
    int row = (pt.y - g.top) / cell_h(v) + v->model.scroll[v->model.pane];
    int k = row * per_row_(v) + col;
    if (col < per_row_(v) && k < v->model.count[v->model.pane]) {
        h.kind = HIT_ITEM;
        h.pane = v->model.pane;
        h.pos = k;
    }
    return h;
}

/* Над вкладкой слева — «в эту группу»; над сеткой — место между значками:
   левая половина плитки — перед ней, правая — после. */
static DropSpot drop_(const View *v, POINT pt)
{
    DropSpot s = { -1, -1 };
    for (int t = 0; t < TAB_COUNT; t++) {
        RECT r = tab_rect(v, t);
        if (PtInRect(&r, pt)) { s.pane = t; return s; }
    }
    RECT g = grid_rect(v);
    if (v->search || !PtInRect(&g, pt))
        return s;
    int pane = v->model.pane, n = v->model.count[pane], per_row = per_row_(v), cw = cell_w(v);
    int col = (pt.x - g.left + cw / 2) / cw;
    int row = (pt.y - g.top) / cell_h(v) + v->model.scroll[pane];
    int k = row * per_row + (col > per_row ? per_row : col);
    s.pane = pane;
    s.pos = k > n ? n : k;
    return s;
}

const Theme THEME_MAIN = { TR_LATER(L"Основной"), PANES_TABS, open_, close_, size_, paint_, hit_, drop_, per_row_, rows_, result_rows_ };
