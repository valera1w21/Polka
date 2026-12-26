/* Вид «Классика»: серое окно как в Windows 98 — синий заголовок, объёмные
   рамки, три группы в рамках с подписями, строка состояния внизу. */
#include <windows.h>
#include <strsafe.h>
#include "view.h"
#include "groups.h"
#include "prefs.h"
#include "lang.h"

enum {
    W = 900, H = 500, TITLE_H = 24, SEARCH_Y = 34, SEARCH_H = 22, BOX_Y = 74,
    STATUS_H = 22, CELL_H = 72, PER_ROW = 3, GAP = 10, MARGIN = 10,
};

#define C_FACE    RGB(192, 192, 192)
#define C_LIGHT   RGB(255, 255, 255)
#define C_SHADOW  RGB(128, 128, 128)
#define C_DARK    RGB(64, 64, 64)
#define C_NAVY    RGB(0, 0, 128)
#define C_TEXT    RGB(0, 0, 0)
#define C_WHITE   RGB(255, 255, 255)

enum { F_TEXT, F_BOLD };

/* Значки в стиле Windows 95. Свои лежат в ресурсах exe (10..15, см. res/make_icons.py).
   Если в меню выбран файл со значками (shell32.dll от Windows 95/98), папка,
   документ, программа и стрелка ярлыка берутся из него — номера значков в
   shell32 у всех версий Windows одинаковые. Ничего не копируется в проект. */
enum { I_FOLDER, I_DOC, I_GLOBE, I_GAME, I_PROGRAM, I_ARROW, I_COUNT };
static HICON g_icon[I_COUNT];

static void load_icons(void)
{
    for (int i = 0; i < I_COUNT; i++)
        g_icon[i] = (HICON)LoadImageW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(10 + i), IMAGE_ICON, 32, 32, 0);

    wchar_t file[MAX_PATH];
    if (!pref_text(TEXT_CLASSIC_ICONS, file, MAX_PATH))
        return;
    static const struct { int slot, index; } kShell32[] = {
        { I_DOC, 0 }, { I_PROGRAM, 2 }, { I_FOLDER, 3 }, { I_ARROW, 29 },
    };
    for (size_t i = 0; i < ARRAYSIZE(kShell32); i++) {
        HICON big = NULL;
        if (ExtractIconExW(file, kShell32[i].index, &big, NULL, 1) == 1 && big) {
            if (g_icon[kShell32[i].slot])
                DestroyIcon(g_icon[kShell32[i].slot]);
            g_icon[kShell32[i].slot] = big;
        }
    }
}

static void free_icons(void)
{
    for (int i = 0; i < I_COUNT; i++) {
        if (g_icon[i])
            DestroyIcon(g_icon[i]);
        g_icon[i] = NULL;
    }
}

/* Папки, документы и ссылки — значками 95-го; программы — своими значками
   (в Windows 95 у программ они тоже были свои). У игры — её картинка или её
   значок, если они есть; джойстик — только когда у игры нет ничего своего. */
static void classic_icon(const View *v, HDC dc, const Item *it, int x, int y)
{
    HICON icon = NULL;
    switch (it->type) {
    case TYPE_FOLDER:   icon = g_icon[I_FOLDER]; break;
    case TYPE_DOCUMENT: icon = g_icon[I_DOC]; break;
    case TYPE_GAME:     icon = (it->picture || it->own_icon) ? NULL : g_icon[I_GAME]; break;
    case TYPE_LINK:     /* ссылка на игру (например, из Epic) — как игра, остальные — глобус */
        icon = it->group != GROUP_GAMES ? g_icon[I_GLOBE] : (it->own_icon ? NULL : g_icon[I_GAME]);
        break;
    default:            break;
    }
    if (icon)
        DrawIconEx(dc, x, y, icon, 32, 32, 0, NULL, DI_NORMAL);
    else
        draw_item_icon(v, dc, it, x, y, 32);
    if (it->shortcut && g_icon[I_ARROW])
        DrawIconEx(dc, x, y, g_icon[I_ARROW], 32, 32, 0, NULL, DI_NORMAL);
}

static void open_(View *v)
{
    /* Шрифт без сглаживания — как было в Windows 98. */
    v->font[F_TEXT] = make_font(px(v, 11), FW_NORMAL, L"Tahoma", NONANTIALIASED_QUALITY);
    v->font[F_BOLD] = make_font(px(v, 11), FW_BOLD, L"Tahoma", NONANTIALIASED_QUALITY);
    v->font[2] = v->font[3] = NULL;
    load_icons();
}

static void close_(View *v)
{
    DeleteObject(v->font[F_TEXT]);
    DeleteObject(v->font[F_BOLD]);
    free_icons();
}

static SIZE size_(const View *v) { SIZE s = { px(v, W), px(v, H) }; return s; }
static int per_row_(const View *v) { (void)v; return PER_ROW; }

static RECT box_rect(const View *v, int g)
{
    int w = (px(v, W) - 2 * px(v, MARGIN) - 2 * px(v, GAP)) / 3;
    RECT r = { px(v, MARGIN) + g * (w + px(v, GAP)), px(v, BOX_Y), 0, px(v, H - STATUS_H - 8) };
    r.right = r.left + w;
    return r;
}

static RECT cells_rect(const View *v, int g)
{
    RECT r = box_rect(v, g);
    InflateRect(&r, -px(v, 8), 0);
    r.top += px(v, 14);
    r.bottom -= px(v, 6);
    return r;
}

static int rows_(const View *v)
{
    RECT c = cells_rect(v, 0);
    return (c.bottom - c.top) / px(v, CELL_H);
}

/* Объёмная рамка: raised — кнопка, иначе вдавленная (поле ввода). */
static void bevel(const View *v, HDC dc, RECT r, BOOL raised)
{
    int w = px(v, 1);
    COLORREF tl = raised ? C_LIGHT : C_SHADOW, br = raised ? C_DARK : C_LIGHT;
    RECT t = { r.left, r.top, r.right, r.top + w }, l = { r.left, r.top, r.left + w, r.bottom };
    RECT b = { r.left, r.bottom - w, r.right, r.bottom }, rr = { r.right - w, r.top, r.right, r.bottom };
    fill_rect(dc, &t, tl); fill_rect(dc, &l, tl); fill_rect(dc, &b, br); fill_rect(dc, &rr, br);
}

static RECT close_button(const View *v)
{
    RECT r = { px(v, W - 4 - 18), px(v, 4), px(v, W - 4), px(v, 4 + 16) };
    return r;
}

static RECT view_button(const View *v)
{
    RECT r = { px(v, W - 4 - 18 - 6 - 70), px(v, 4), px(v, W - 4 - 18 - 6), px(v, 4 + 16) };
    return r;
}

static RECT settings_button(const View *v)
{
    RECT r = { px(v, W - 4 - 18 - 6 - 70 - 4 - 80), px(v, 4), px(v, W - 4 - 18 - 6 - 70 - 4), px(v, 4 + 16) };
    return r;
}

/* Кнопка 95-го; нажатая — «вдавлена», и надпись съезжает на точку, как в настоящей. */
static void button_pressed(const View *v, HDC dc, RECT r, const wchar_t *text, BOOL pressed)
{
    fill_rect(dc, &r, C_FACE);
    bevel(v, dc, r, !pressed);
    if (pressed)
        OffsetRect(&r, px(v, 1), px(v, 1));
    text_out(dc, v->font[F_BOLD], C_TEXT, text, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* Окошко i (0..2) в строке состояния справа. */
static RECT stat_pane(const View *v, int i)
{
    int w = px(v, 92), right = px(v, W - 4) - (2 - i) * (w + px(v, 3));
    RECT r = { right - w, px(v, H - STATUS_H - 2), right, px(v, H - 4) };
    return r;
}

static void button(const View *v, HDC dc, RECT r, const wchar_t *text)
{
    button_pressed(v, dc, r, text, FALSE);
}

static void paint_box(const View *v, HDC dc, int g)
{
    const Model *m = &v->model;
    RECT box = box_rect(v, g);
    /* «Вырезанная» рамка группы: светлая линия, сдвинутая на точку, под тёмной. */
    RECT outer = box;
    outer.top += px(v, 7);
    RECT hi = { outer.left + px(v, 1), outer.top + px(v, 1), outer.right + px(v, 1), outer.bottom + px(v, 1) };
    frame_rect(dc, &hi, C_LIGHT, px(v, 1));
    frame_rect(dc, &outer, C_SHADOW, px(v, 1));
    BOOL target = v->drag.active && v->drag.pane == g;       /* сюда сейчас что-то тащат */
    if (target && (v->drag.pos < 0 || m->count[g] == 0))
        frame_rect(dc, &outer, C_NAVY, px(v, 2));            /* «ляжет в эту группу» — синяя рамка */

    wchar_t title[48];
    StringCchPrintfW(title, 48, L" %s (%d) ", model_pane_title(m, g), m->count[g]);
    SIZE ts;
    SelectObject(dc, v->font[g == m->pane ? F_BOLD : F_TEXT]);
    GetTextExtentPoint32W(dc, title, lstrlenW(title), &ts);
    RECT tr = { box.left + px(v, 10), box.top, box.left + px(v, 10) + ts.cx, box.top + px(v, 14) };
    fill_rect(dc, &tr, C_FACE);
    text_out(dc, v->font[g == m->pane ? F_BOLD : F_TEXT], C_TEXT, title, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT c = cells_rect(v, g);
    int cw = (c.right - c.left - px(v, 14)) / PER_ROW, ch = px(v, CELL_H), rows = rows_(v);
    int first = m->scroll[g] * PER_ROW;
    for (int k = first; k < m->count[g] && k < first + rows * PER_ROW; k++) {
        const Item *it = &v->list->items[m->idx[g][k]];
        int x = c.left + (k % PER_ROW) * cw, y = c.top + (k / PER_ROW - m->scroll[g]) * ch;
        /* Щёлкнули — значок на миг «вдавлен» в рамку, как кнопка 95-го. */
        int flash = pulse_level(v, HIT_ITEM, g, k);
        if (flash) {
            RECT well = { x + (cw - 32) / 2 - px(v, 3), y + px(v, 1), x + (cw - 32) / 2 + 32 + px(v, 3), y + px(v, 4) + 32 + px(v, 3) };
            bevel(v, dc, well, FALSE);
        }
        classic_icon(v, dc, it, x + (cw - 32) / 2 + (flash ? px(v, 1) : 0), y + px(v, 4) + (flash ? px(v, 1) : 0));
        RECT label = { x + px(v, 3), y + px(v, 4) + 32 + px(v, 3), x + cw - px(v, 3), y + ch - px(v, 2) };
        RECT need = label;
        SelectObject(dc, v->font[F_TEXT]);
        DrawTextW(dc, it->name, -1, &need, DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_CALCRECT | DT_NOPREFIX);
        BOOL selected = g == m->pane && k == m->pos;
        if (selected) {
            int w = need.right - need.left + px(v, 4);
            if (w > label.right - label.left) w = label.right - label.left;
            RECT sel = { (label.left + label.right - w) / 2, label.top, 0, label.top + (need.bottom - need.top) + px(v, 1) };
            sel.right = sel.left + w;
            if (sel.bottom > label.bottom) sel.bottom = label.bottom;
            fill_rect(dc, &sel, C_NAVY);
            /* пунктирная рамка фокуса, как у выделенного значка в Windows 98 */
            DrawFocusRect(dc, &sel);
        }
        text_out(dc, v->font[F_TEXT], selected ? C_WHITE : C_TEXT, it->name, &label,
                 DT_CENTER | DT_WORDBREAK | DT_EDITCONTROL | DT_END_ELLIPSIS);
    }
    /* Пока значок тащат: синяя черта там, куда он встанет. */
    if (target && v->drag.pos >= 0 && m->count[g] > 0) {
        BOOL at_end = v->drag.pos >= m->count[g];             /* в конец: справа от последнего */
        int cell = at_end ? m->count[g] - 1 : v->drag.pos, row = cell / PER_ROW - m->scroll[g];
        if (row >= 0 && row < rows) {
            int x = c.left + (cell % PER_ROW) * cw + (at_end ? cw : 0);
            RECT bar = { x - px(v, 1), c.top + row * ch + px(v, 2), x + px(v, 1), c.top + row * ch + px(v, 4) + 32 + px(v, 4) };
            fill_rect(dc, &bar, C_NAVY);
        }
    }
    /* Полоса прокрутки в стиле Windows 98: вдавленная дорожка и выпуклый ползунок. */
    int total = (m->count[g] + PER_ROW - 1) / PER_ROW;
    if (total > rows) {
        RECT track = { c.right - px(v, 12), c.top, c.right, c.top + rows * ch };
        fill_rect(dc, &track, RGB(224, 224, 224));
        bevel(v, dc, track, FALSE);
        int h = track.bottom - track.top;
        RECT thumb = { track.left, track.top + h * m->scroll[g] / total, track.right, 0 };
        thumb.bottom = thumb.top + h * rows / total;
        fill_rect(dc, &thumb, C_FACE);
        bevel(v, dc, thumb, TRUE);
    }
    if (m->count[g] == 0) {
        RECT msg = c;
        msg.top += px(v, 20);
        text_out(dc, v->font[F_TEXT], C_SHADOW, m->query[0] ? TR(L"Ничего не найдено") : TR(L"Пусто"), &msg, DT_CENTER | DT_TOP | DT_SINGLELINE);
    }
}

/* ---- Результаты поиска: белый список с колонками, как окно «Найти» в Windows 95 ---- */

enum { LIST_ROW_H = 20, LIST_HEAD_H = 18, NAME_COL = 330 };
#define C_LIST   RGB(255, 255, 255)
#define C_TEAL   RGB(0, 128, 128)

static RECT list_rect(const View *v)
{
    RECT r = { px(v, MARGIN), px(v, BOX_Y - 8), px(v, W - MARGIN), px(v, H - STATUS_H - 8) };
    return r;
}

static int result_rows_(const View *v)
{
    RECT r = list_rect(v);
    return (r.bottom - r.top - px(v, LIST_HEAD_H) - px(v, 4)) / px(v, LIST_ROW_H);
}

static void paint_results(const View *v, HDC dc)
{
    const Search *s = v->search;
    RECT box = list_rect(v);
    fill_rect(dc, &box, C_LIST);
    bevel(v, dc, box, FALSE);

    /* шапка колонок — серые «кнопки» */
    int x0 = box.left + px(v, 2), y0 = box.top + px(v, 2), xcol = x0 + px(v, NAME_COL);
    RECT h1 = { x0, y0, xcol, y0 + px(v, LIST_HEAD_H) }, h2 = { xcol, y0, box.right - px(v, 2), h1.bottom };
    button(v, dc, h1, TR(L"Имя"));
    button(v, dc, h2, TR(L"В папке / что это"));

    int rows = result_rows_(v), rh = px(v, LIST_ROW_H);
    for (int k = 0; k < rows && s->scroll + k < s->count; k++) {
        int i = s->scroll + k;
        const Row *row = &s->rows[i];
        RECT r = { x0, h1.bottom + px(v, 2) + k * rh, box.right - px(v, 2), 0 };
        r.bottom = r.top + rh;
        if (row->kind == ROW_HEADER) {
            /* Заголовок раздела — серая полоса; у «Настроек Windows» — бирюзовая,
               чтобы её нельзя было спутать с твоими файлами. */
            BOOL windows = row->section == SEC_SETTINGS;
            fill_rect(dc, &r, windows ? C_TEAL : C_FACE);
            RECT t = r;
            t.left += px(v, 6);
            wchar_t text[200];
            StringCchPrintfW(text, 200, row->detail[0] ? L"%s  (%s)" : L"%s", row->name, row->detail);
            text_out(dc, v->font[F_BOLD], windows ? C_WHITE : C_TEXT, text, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }
        BOOL sel = i == s->sel;
        /* Найденные папки и документы — тоже значками в стиле 95, программы — своими. */
        const wchar_t *ext = wcsrchr(row->path, L'.');
        BOOL program = ext && (!lstrcmpiW(ext, L".exe") || !lstrcmpiW(ext, L".lnk") || !lstrcmpiW(ext, L".bat"));
        HICON own = row->kind == ROW_FILE ? (row->folder ? g_icon[I_FOLDER] : program ? NULL : g_icon[I_DOC]) : NULL;
        if (own)
            DrawIconEx(dc, r.left + px(v, 3), r.top + (rh - 16) / 2, own, 16, 16, 0, NULL, DI_NORMAL);
        else
            draw_row_icon(v, dc, row, r.left + px(v, 3), r.top + (rh - 16) / 2, 16);
        RECT name = { r.left + px(v, 24), r.top, xcol - px(v, 4), r.bottom };
        if (sel) {
            SIZE size;
            SelectObject(dc, v->font[F_TEXT]);
            GetTextExtentPoint32W(dc, row->name, lstrlenW(row->name), &size);
            RECT hl = { name.left - px(v, 2), r.top + px(v, 2), name.left + size.cx + px(v, 2), r.bottom - px(v, 2) };
            if (hl.right > name.right) hl.right = name.right;
            fill_rect(dc, &hl, pulse_level(v, HIT_ROW, 0, i) ? C_TEAL : C_NAVY);
            DrawFocusRect(dc, &hl);
        }
        text_out(dc, v->font[F_TEXT], sel ? C_WHITE : C_TEXT, row->name, &name, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        RECT detail = { xcol + px(v, 4), r.top, r.right - px(v, 16), r.bottom };
        text_out(dc, v->font[F_TEXT], row->section == SEC_SETTINGS ? C_TEAL : C_SHADOW, row->detail, &detail,
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
    }

    if (s->count > rows) {
        RECT track = { box.right - px(v, 14), h1.bottom + px(v, 2), box.right - px(v, 2), box.bottom - px(v, 2) };
        fill_rect(dc, &track, RGB(224, 224, 224));
        bevel(v, dc, track, FALSE);
        int h = track.bottom - track.top;
        RECT thumb = { track.left, track.top + h * s->scroll / s->count, track.right, 0 };
        thumb.bottom = thumb.top + h * rows / s->count;
        fill_rect(dc, &thumb, C_FACE);
        bevel(v, dc, thumb, TRUE);
    }
}

static void paint_(const View *v, HDC dc, const RECT *rc)
{
    const Model *m = &v->model;
    fill_rect(dc, rc, C_FACE);
    RECT outer = *rc;
    bevel(v, dc, outer, TRUE);

    RECT title = { px(v, 3), px(v, 3), px(v, W - 3), px(v, 3 + TITLE_H - 3) };
    fill_rect(dc, &title, C_NAVY);
    RECT tt = { title.left + px(v, 6), title.top, title.right, title.bottom };
    text_out(dc, v->font[F_BOLD], C_WHITE, TR(L"Полка"), &tt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    button_pressed(v, dc, settings_button(v), TR(L"Настройки"), pulse_level(v, HIT_SETTINGS, 0, 0) > 0);
    button_pressed(v, dc, view_button(v), TR(L"Вид (F2)"), pulse_level(v, HIT_VIEW, 0, 0) > 0);
    button(v, dc, close_button(v), L"×");

    RECT label = { px(v, MARGIN), px(v, SEARCH_Y), px(v, MARGIN + 50), px(v, SEARCH_Y + SEARCH_H) };
    text_out(dc, v->font[F_TEXT], C_TEXT, TR(L"Поиск:"), &label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT field = { px(v, MARGIN + 52), px(v, SEARCH_Y), px(v, W / 2), px(v, SEARCH_Y + SEARCH_H) };
    fill_rect(dc, &field, C_WHITE);
    bevel(v, dc, field, FALSE);
    RECT ft = field;
    InflateRect(&ft, -px(v, 4), 0);
    wchar_t q[80];
    StringCchPrintfW(q, 80, L"%s|", m->query);
    text_out(dc, v->font[F_TEXT], C_TEXT, q, &ft, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (v->hotkey[0]) {
        wchar_t hk[64];
        StringCchPrintfW(hk, 64, v->hotkey_busy ? TR(L"%s — занято другой программой") : TR(L"Открыть: %s"), v->hotkey);
        RECT hr = { px(v, W / 2 + 10), px(v, SEARCH_Y), px(v, W - MARGIN), px(v, SEARCH_Y + SEARCH_H) };
        text_out(dc, v->font[F_TEXT], C_TEXT, hk, &hr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }

    if (v->search)
        paint_results(v, dc);
    else
        for (int g = 0; g < GROUP_COUNT; g++)
            paint_box(v, dc, g);

    RECT status = { px(v, 4), px(v, H - STATUS_H - 2), px(v, W - 4), px(v, H - 4) };
    if (v->stats) {
        /* Справа в строке состояния — три окошка: ЦП, Память, Видео (щелчок — «Глазок»). */
        static const wchar_t *const kNames[3] = { TR_LATER(L"ЦП"), TR_LATER(L"Память"), TR_LATER(L"Видео") };
        int values[3] = { v->stats->cpu, v->stats->ram, v->stats->gpu };
        for (int i = 0; i < 3; i++) {
            RECT pane = stat_pane(v, i);
            bevel(v, dc, pane, FALSE);
            wchar_t value[16], text[40];
            stat_text(values[i], value, 16);
            StringCchPrintfW(text, 40, L"%s: %s", TR(kNames[i]), value);
            RECT pt = pane;
            InflateRect(&pt, -px(v, 4), 0);
            text_out(dc, v->font[F_TEXT], C_TEXT, text, &pt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        status.right = stat_pane(v, 0).left - px(v, 3);
    }
    bevel(v, dc, status, FALSE);
    RECT st = status;
    InflateRect(&st, -px(v, 6), 0);
    text_out(dc, v->font[F_TEXT], C_TEXT,
             v->status[0] ? v->status
             : v->search ? TR(L"Стрелки — выбор    Enter — открыть    Tab — следующий раздел    Правая кнопка — на полку    Esc — стереть поиск")
                         : TR(L"Стрелки — выбор    Enter — запуск    Tab — группа    Буквы — поиск    Del — убрать    Esc — закрыть"),
             &st, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static Hit hit_(const View *v, POINT pt)
{
    Hit h = { HIT_BACKGROUND, -1, -1, 0 };
    for (int i = 0; v->stats && i < 3; i++) {
        RECT pane = stat_pane(v, i);
        if (PtInRect(&pane, pt)) { h.kind = HIT_STATS; return h; }
    }
    RECT b = close_button(v);
    if (PtInRect(&b, pt)) { h.kind = HIT_CLOSE; return h; }
    b = view_button(v);
    if (PtInRect(&b, pt)) { h.kind = HIT_VIEW; return h; }
    b = settings_button(v);
    if (PtInRect(&b, pt)) { h.kind = HIT_SETTINGS; return h; }
    if (v->search) {
        RECT box = list_rect(v);
        int top = box.top + px(v, 2) + px(v, LIST_HEAD_H) + px(v, 2);
        if (!PtInRect(&box, pt) || pt.y < top)
            return h;
        int i = v->search->scroll + (pt.y - top) / px(v, LIST_ROW_H);
        if (i < v->search->count && v->search->rows[i].kind != ROW_HEADER) {
            h.kind = HIT_ROW;
            h.pos = i;
        }
        return h;
    }
    for (int g = 0; g < GROUP_COUNT; g++) {
        RECT box = box_rect(v, g);
        if (!PtInRect(&box, pt))
            continue;
        h.kind = HIT_PANE;
        h.pane = g;
        RECT c = cells_rect(v, g);
        if (!PtInRect(&c, pt))
            return h;
        int cw = (c.right - c.left - px(v, 14)) / PER_ROW;
        int col = (pt.x - c.left) / cw;
        int k = ((pt.y - c.top) / px(v, CELL_H) + v->model.scroll[g]) * PER_ROW + col;
        if (col < PER_ROW && k < v->model.count[g]) {
            h.kind = HIT_ITEM;
            h.pos = k;
        }
        return h;
    }
    return h;
}

/* Над значками колонки — место между ними (левая половина значка — перед ним,
   правая — после); над остальной рамкой группы — «в эту группу». */
static DropSpot drop_(const View *v, POINT pt)
{
    DropSpot s = { -1, -1 };
    for (int g = 0; !v->search && g < GROUP_COUNT; g++) {
        RECT box = box_rect(v, g), c = cells_rect(v, g);
        if (!PtInRect(&box, pt))
            continue;
        s.pane = g;
        if (PtInRect(&c, pt)) {
            int cw = (c.right - c.left - px(v, 14)) / PER_ROW, n = v->model.count[g];
            int col = (pt.x - c.left + cw / 2) / cw;
            int k = ((pt.y - c.top) / px(v, CELL_H) + v->model.scroll[g]) * PER_ROW + (col > PER_ROW ? PER_ROW : col);
            s.pos = k > n ? n : k;
        }
        break;
    }
    return s;
}

const Theme THEME_CLASSIC = { TR_LATER(L"Классика"), PANES_GROUPS, open_, close_, size_, paint_, hit_, drop_, per_row_, rows_, result_rows_ };
