#include <windows.h>
#include <dwmapi.h>
#include <strsafe.h>
#include "settings_window.h"
#include "version.h"
#include "smooth.h"
#include "ui.h"
#include "vga_font.h"

/* Куда попала мышь в строке. */
enum { P_NONE, P_ROW, P_LEFT, P_RIGHT, P_CLOSE };

static struct {
    HWND        hwnd, owner;
    UINT        msg;
    SettingRows rows;
    int         style, dpi, scale;
    int         sel;                 /* выбранная строка (не заголовок) */
    int         top;                 /* первая видимая строка */
    int         hover, hover_part;
    HFONT       font[4];
} s;

static int px(int v) { return MulDiv(v, s.dpi, 96); }

/* ================= Размеры по видам ================= */

/* Основной */
enum { M_W = 540, M_H = 620, M_TOP = 76, M_FOOT = 44, M_HEAD_H = 36, M_ROW_H = 40, M_SIDE = 20 };
/* Классика */
enum { C_W = 460, C_H = 520, C_TITLE = 20, C_LIST_TOP = 32, C_FOOT = 40, C_HEAD_H = 22, C_ROW_H = 24 };
/* DOS (в клетках) */
enum { D_COLS = 62, D_ROWS = 26, D_LIST_TOP = 3, D_LIST_BOTTOM = 22 };

static int row_height(int i)
{
    BOOL head = s.rows.rows[i].kind == SR_HEADER;
    switch (s.style) {
    case UI_STYLE_CLASSIC: return px(head ? C_HEAD_H : C_ROW_H);
    case UI_STYLE_DOS:     return VGA_H * s.scale;
    default:               return px(head ? M_HEAD_H : M_ROW_H);
    }
}

/* Где список строк в окне (в пикселях). */
static RECT list_area(void)
{
    RECT r;
    switch (s.style) {
    case UI_STYLE_CLASSIC:
        SetRect(&r, px(10) + px(2), px(C_LIST_TOP) + px(2), px(C_W - 10) - px(2) - px(14), px(C_H - C_FOOT) - px(2));
        break;
    case UI_STYLE_DOS: {
        int cw = VGA_W * s.scale, ch = VGA_H * s.scale;
        SetRect(&r, cw, D_LIST_TOP * ch, (D_COLS - 1) * cw, (D_LIST_BOTTOM + 1) * ch);
        break;
    }
    default:
        SetRect(&r, px(M_SIDE), px(M_TOP), px(M_W - M_SIDE), px(M_H - M_FOOT));
        break;
    }
    return r;
}

/* Прямоугольник строки i, если она видна целиком; иначе FALSE. */
static BOOL row_rect(int i, RECT *out)
{
    RECT area = list_area();
    int y = area.top;
    if (i < s.top)
        return FALSE;
    for (int j = s.top; j < s.rows.count; j++) {
        int h = row_height(j);
        if (y + h > area.bottom)
            return FALSE;
        if (j == i) {
            SetRect(out, area.left, y, area.right, y + h);
            return TRUE;
        }
        y += h;
    }
    return FALSE;
}

static BOOL overflow(void)
{
    RECT area = list_area();
    int y = area.top;
    for (int j = 0; j < s.rows.count; j++)
        y += row_height(j);
    return y > area.bottom;
}

static void ensure_visible(void)
{
    if (s.sel < 0)
        return;
    if (s.sel < s.top)
        s.top = s.sel;
    if (s.top == s.sel && s.top > 0 && s.rows.rows[s.top - 1].kind == SR_HEADER)
        s.top--;                                    /* показать и заголовок раздела */
    RECT r;
    while (s.top < s.sel && !row_rect(s.sel, &r))
        s.top++;
}

static void select_row(int i)
{
    if (i < 0 || i >= s.rows.count || s.rows.rows[i].kind == SR_HEADER)
        return;
    s.sel = i;
    ensure_visible();
    InvalidateRect(s.hwnd, NULL, FALSE);
}

static void move(int delta)
{
    int i = s.sel;
    for (int step = 0; step < s.rows.count; step++) {
        i += delta > 0 ? 1 : -1;
        if (i < 0 || i >= s.rows.count)
            return;
        if (s.rows.rows[i].kind != SR_HEADER) {
            select_row(i);
            return;
        }
    }
}

/* Самая дальняя прокрутка, при которой последняя строка ещё видна. */
static int max_top(void)
{
    int keep = s.top, result = 0;
    for (int t = 0; t < s.rows.count; t++) {
        RECT r;
        s.top = t;
        if (row_rect(s.rows.count - 1, &r)) {
            result = t;
            break;
        }
    }
    s.top = keep;
    return result;
}

static void scroll(int delta)
{
    int limit = max_top();
    s.top += delta;
    if (s.top > limit) s.top = limit;
    if (s.top < 0) s.top = 0;
    InvalidateRect(s.hwnd, NULL, FALSE);
}

static void press(int i, int step)
{
    if (i < 0 || i >= s.rows.count || s.rows.rows[i].kind == SR_HEADER)
        return;
    const SettingRow *row = &s.rows.rows[i];
    if (row->kind == SR_CHOICE && step == 0)
        step = 1;                                   /* щелчок по выбору — следующий вариант */
    if (row->kind != SR_CHOICE)
        step = 0;
    PostMessageW(s.owner, s.msg, (WPARAM)row->id, (LPARAM)step);
}

/* ================= Основной вид ================= */

static RECT main_close(void)
{
    RECT r = { px(M_W - 24 - 30), px(20), px(M_W - 24), px(50) };
    return r;
}

/* Стрелки выбора «‹ значение ›»: где они в строке r. */
static void main_choice_parts(HDC dc, RECT r, const SettingRow *row, RECT *left, RECT *value, RECT *right)
{
    SIZE ext = { 0, 0 };
    SelectObject(dc, s.font[1]);
    GetTextExtentPoint32W(dc, row->value, lstrlenW(row->value), &ext);
    int aw = px(22);
    SetRect(right, r.right - px(10) - aw, r.top, r.right - px(10), r.bottom);
    SetRect(value, right->left - ext.cx - px(6), r.top, right->left - px(6), r.bottom);
    SetRect(left, value->left - aw, r.top, value->left, r.bottom);
}

static void main_paint(HDC dc)
{
    HFONT title = s.font[0], body = s.font[1], small = s.font[2], head = s.font[3];
    RECT all = { 0, 0, px(M_W), px(M_H) };
    ui_fill(dc, all, UI_BG);

    RECT t = { px(24), px(18), px(M_W - 60), px(46) };
    ui_text(dc, title, UI_TEXT, L"Настройки", t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    wchar_t ver[48];
    StringCchPrintfW(ver, 48, L"Полка %s", POLKA_VERSION);
    RECT v = { px(24), px(46), px(M_W - 60), px(64) };
    ui_text(dc, small, UI_MUTED, ver, v, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT x = main_close();
    if (s.hover_part == P_CLOSE)
        smooth_ellipse(dc, &x, UI_BUTTON2);
    smooth_cross(dc, &x, s.hover_part == P_CLOSE ? UI_TEXT : UI_MUTED, (float)px(2));

    RECT area = list_area();
    HRGN clip = CreateRectRgn(area.left, area.top, area.right, area.bottom);
    SelectClipRgn(dc, clip);
    for (int i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        const SettingRow *row = &s.rows.rows[i];
        if (row->kind == SR_HEADER) {
            RECT h = { r.left + px(12), r.top + px(12), r.right, r.bottom };
            ui_text(dc, head, UI_MUTED, row->label, h, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }
        RECT bg = r;
        InflateRect(&bg, 0, -px(2));
        if (i == s.sel)
            smooth_round_rect(dc, &bg, UI_BUTTON, px(10));
        else if (i == s.hover)
            smooth_round_rect(dc, &bg, UI_HOVER, px(10));

        RECT label = { r.left + px(12), r.top, r.right - px(12), r.bottom };
        COLORREF color = row->danger ? UI_BAD : UI_TEXT;
        int cy = (r.top + r.bottom) / 2;
        if (row->kind == SR_TOGGLE) {
            /* Переключатель-«таблетка»: синий — включено, серый — выключено. */
            RECT pill = { r.right - px(12) - px(40), cy - px(11), r.right - px(12), cy + px(11) };
            smooth_round_rect(dc, &pill, row->on ? UI_ACCENT : UI_BUTTON2, px(22));
            int k = px(18), kx = row->on ? pill.right - px(2) - k : pill.left + px(2);
            RECT knob = { kx, cy - k / 2, kx + k, cy - k / 2 + k };
            smooth_ellipse(dc, &knob, RGB(255, 255, 255));
            label.right = pill.left - px(10);
        } else if (row->kind == SR_CHOICE) {
            RECT left, value, right;
            main_choice_parts(dc, r, row, &left, &value, &right);
            BOOL hl = i == s.hover && s.hover_part == P_LEFT, hr = i == s.hover && s.hover_part == P_RIGHT;
            ui_text(dc, body, hl ? UI_TEXT : UI_MUTED, L"‹", left, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            ui_text(dc, body, UI_ACCENT2, row->value, value, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            ui_text(dc, body, hr ? UI_TEXT : UI_MUTED, L"›", right, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            label.right = left.left - px(6);
        } else {
            RECT chevron = { r.right - px(12) - px(14), r.top, r.right - px(12), r.bottom };
            ui_text(dc, body, UI_MUTED, L"›", chevron, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            if (row->value[0]) {
                RECT val = { (r.left + r.right) / 2, r.top, chevron.left - px(8), r.bottom };
                ui_text(dc, small, UI_MUTED, row->value, val, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
                label.right = val.left - px(6);
            }
        }
        ui_text(dc, body, color, row->label, label, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);

    if (overflow()) {                                 /* тонкая полоска прокрутки */
        int total = s.rows.count, h = area.bottom - area.top;
        RECT bar = { area.right + px(6), area.top + h * s.top / total, area.right + px(9), 0 };
        bar.bottom = bar.top + h * 2 / 5;
        if (bar.bottom > area.bottom) bar.bottom = area.bottom;
        smooth_round_rect(dc, &bar, UI_BUTTON2, px(3));
    }

    RECT foot = { px(24), px(M_H - M_FOOT), px(M_W - 24), px(M_H - 12) };
    ui_text(dc, small, UI_MUTED, L"↑↓ выбор  ·  ←→ изменить  ·  Enter — нажать  ·  Esc — закрыть", foot,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

static int main_hit_part(POINT pt, int i, RECT r)
{
    const SettingRow *row = &s.rows.rows[i];
    if (row->kind != SR_CHOICE)
        return P_ROW;
    HDC dc = GetDC(s.hwnd);
    RECT left, value, right;
    main_choice_parts(dc, r, row, &left, &value, &right);
    ReleaseDC(s.hwnd, dc);
    if (PtInRect(&left, pt)) return P_LEFT;
    if (PtInRect(&right, pt)) return P_RIGHT;
    return P_ROW;
}

/* ================= Классика ================= */

static RECT classic_close(void)
{
    RECT r = { px(C_W - 4 - 18), px(5), px(C_W - 4), px(5 + 14) };
    return r;
}

static RECT classic_ok(void)
{
    RECT r = { px(C_W - 12 - 86), px(C_H - 32), px(C_W - 12), px(C_H - 32 + 23) };
    return r;
}

/* Части строки выбора: [◄][  значение  ][►] справа. */
static void classic_choice_parts(RECT r, RECT *left, RECT *field, RECT *right)
{
    int h = r.bottom - r.top - px(4), bw = px(16), fw = px(150);
    SetRect(right, r.right - px(6) - bw, r.top + px(2), r.right - px(6), r.top + px(2) + h);
    SetRect(field, right->left - fw, right->top, right->left, right->bottom);
    SetRect(left, field->left - bw, right->top, field->left, right->bottom);
}

static void triangle(HDC dc, RECT r, BOOL to_left)
{
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, a = px(3);
    POINT p[3];
    if (to_left) {
        p[0].x = cx + a / 2 + 1; p[0].y = cy - a;
        p[1].x = cx + a / 2 + 1; p[1].y = cy + a;
        p[2].x = cx - a / 2 - 1; p[2].y = cy;
    } else {
        p[0].x = cx - a / 2 - 1; p[0].y = cy - a;
        p[1].x = cx - a / 2 - 1; p[1].y = cy + a;
        p[2].x = cx + a / 2 + 1; p[2].y = cy;
    }
    HGDIOBJ ob = SelectObject(dc, GetStockObject(BLACK_BRUSH)), op = SelectObject(dc, GetStockObject(BLACK_PEN));
    Polygon(dc, p, 3);
    SelectObject(dc, op);
    SelectObject(dc, ob);
}

static void classic_checkbox(HDC dc, RECT box, BOOL on)
{
    ui_fill(dc, box, UI95_LIGHT);
    ui_bevel(dc, box, FALSE, px(1));
    RECT inner = box;
    InflateRect(&inner, -px(1), -px(1));
    ui_bevel(dc, inner, FALSE, px(1));
    if (!on)
        return;
    /* Галочка 95-го: три толстые линии, без сглаживания. */
    HPEN pen = CreatePen(PS_SOLID, px(2), UI95_DARK);
    HGDIOBJ old = SelectObject(dc, pen);
    int l = box.left + px(3), t = box.top + px(3), w = box.right - box.left - px(6);
    MoveToEx(dc, l, t + w / 2, NULL);
    LineTo(dc, l + w / 3, t + w - px(1));
    LineTo(dc, l + w, t);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void classic_paint(HDC dc)
{
    HFONT bold = s.font[0], body = s.font[1];
    int t = px(1);
    RECT all = { 0, 0, px(C_W), px(C_H) };
    ui_fill(dc, all, UI95_FACE);
    ui_bevel(dc, all, TRUE, t);

    RECT title = { px(3), px(3), px(C_W - 3), px(3 + C_TITLE) };
    ui_fill(dc, title, UI95_NAVY);
    RECT tt = { title.left + px(6), title.top, title.right, title.bottom };
    ui_text(dc, bold, UI95_LIGHT, L"Настройки Полки", tt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    ui_button95(dc, bold, classic_close(), L"×", s.hover_part == P_CLOSE, FALSE, t);

    /* Список — белое вдавленное поле, как в свойствах Windows 95. */
    RECT list = { px(10), px(C_LIST_TOP), px(C_W - 10), px(C_H - C_FOOT) };
    ui_fill(dc, list, UI95_LIGHT);
    ui_bevel(dc, list, FALSE, t);
    RECT inner = list;
    InflateRect(&inner, -t, -t);
    ui_bevel(dc, inner, FALSE, t);

    RECT area = list_area();
    for (int i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        const SettingRow *row = &s.rows.rows[i];
        if (row->kind == SR_HEADER) {
            RECT band = r;
            InflateRect(&band, 0, -px(1));
            ui_fill(dc, band, UI95_FACE);
            RECT h = { band.left + px(6), band.top, band.right, band.bottom };
            ui_text(dc, bold, UI95_DARK, row->label, h, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            continue;
        }
        BOOL sel = i == s.sel;
        RECT label = { r.left + px(26), r.top, r.right - px(8), r.bottom };
        if (row->kind == SR_TOGGLE) {
            int cy = (r.top + r.bottom) / 2;
            RECT box = { r.left + px(6), cy - px(7), r.left + px(6) + px(13), cy - px(7) + px(13) };
            classic_checkbox(dc, box, row->on);
        } else if (row->kind == SR_CHOICE) {
            RECT left, field, right;
            classic_choice_parts(r, &left, &field, &right);
            ui_button95(dc, body, left, L"", i == s.hover && s.hover_part == P_LEFT, FALSE, t);
            triangle(dc, left, TRUE);
            ui_fill(dc, field, UI95_LIGHT);
            ui_bevel(dc, field, FALSE, t);
            RECT fv = field;
            InflateRect(&fv, -px(4), 0);
            ui_text(dc, body, UI95_DARK, row->value, fv, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            ui_button95(dc, body, right, L"", i == s.hover && s.hover_part == P_RIGHT, FALSE, t);
            triangle(dc, right, FALSE);
            label.right = left.left - px(6);
        } else {
            /* Кнопка 95-го по ширине надписи; пояснение — серым правее. */
            SIZE ext;
            SelectObject(dc, body);
            GetTextExtentPoint32W(dc, row->label, lstrlenW(row->label), &ext);
            RECT b = { r.left + px(26), r.top + px(2), r.left + px(26) + ext.cx + px(20), r.bottom - px(2) };
            if (b.right > r.right - px(8)) b.right = r.right - px(8);
            ui_button95(dc, body, b, row->label, i == s.hover, FALSE, t);
            if (sel) {
                RECT focus = b;
                InflateRect(&focus, -px(3), -px(3));
                DrawFocusRect(dc, &focus);
            }
            if (row->value[0]) {
                RECT val = { b.right + px(8), r.top, r.right - px(8), r.bottom };
                ui_text(dc, body, UI95_SHADOW, row->value, val, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);
            }
            continue;
        }
        if (sel) {                                     /* выбранная строка — синяя полоса, как в списках 95-го */
            SIZE ext;
            SelectObject(dc, body);
            GetTextExtentPoint32W(dc, row->label, lstrlenW(row->label), &ext);
            RECT hl = { label.left - px(2), r.top + px(3), label.left + ext.cx + px(2), r.bottom - px(3) };
            if (hl.right > label.right) hl.right = label.right;
            ui_fill(dc, hl, UI95_NAVY);
            DrawFocusRect(dc, &hl);
        }
        ui_text(dc, body, sel ? UI95_LIGHT : (row->danger ? RGB(128, 0, 0) : UI95_DARK), row->label, label,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    if (overflow()) {                                  /* полоса прокрутки 95-го */
        RECT track = { area.right, area.top, area.right + px(14), area.bottom };
        ui_fill(dc, track, RGB(224, 224, 224));
        int h = track.bottom - track.top;
        RECT thumb = { track.left, track.top + h * s.top / s.rows.count, track.right, 0 };
        thumb.bottom = thumb.top + h * 2 / 5;
        if (thumb.bottom > track.bottom) thumb.bottom = track.bottom;
        ui_fill(dc, thumb, UI95_FACE);
        ui_bevel(dc, thumb, TRUE, t);
    }

    RECT hint = { px(12), px(C_H - 32), px(C_W - 110), px(C_H - 9) };
    ui_text(dc, body, UI95_DARK, L"Стрелки — выбор и смена, Enter — нажать", hint,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    ui_button95(dc, body, classic_ok(), L"Закрыть", s.hover_part == P_CLOSE + 1, TRUE, t);
}

static int classic_hit_part(POINT pt, int i, RECT r)
{
    if (s.rows.rows[i].kind != SR_CHOICE)
        return P_ROW;
    RECT left, field, right;
    classic_choice_parts(r, &left, &field, &right);
    if (PtInRect(&left, pt)) return P_LEFT;
    if (PtInRect(&right, pt)) return P_RIGHT;
    return P_ROW;
}

/* ================= DOS ================= */

static void dos_build(UiCells *c)
{
    enum { BLUE = UI_VGA_BLUE, CYAN = UI_VGA_CYAN, BCYAN = UI_VGA_BCYAN, YELLOW = UI_VGA_YELLOW,
           WHITE = UI_VGA_WHITE, BLACK = UI_VGA_BLACK, GREY = UI_VGA_GREY, LGREEN = UI_VGA_LGREEN, RED = UI_VGA_RED };
    int inner = D_COLS - 2;
    ui_cells_clear(c, D_COLS, D_ROWS, BCYAN, BLUE);
    ui_cells_frame(c, 0, 0, D_ROWS - 1, D_COLS - 1, BCYAN, BLUE);
    const wchar_t *title = L" Настройки Полки ";
    ui_cells_put(c, 0, (D_COLS - lstrlenW(title)) / 2, title, -1, BLACK, CYAN);
    wchar_t ver[48];
    StringCchPrintfW(ver, 48, L"Версия %s", POLKA_VERSION);
    ui_cells_put(c, 1, 2, ver, -1, YELLOW, BLUE);
    ui_cells_put(c, 1, D_COLS - 6, L"[■]", -1, s.hover_part == P_CLOSE ? BLACK : WHITE, s.hover_part == P_CLOSE ? CYAN : BLUE);
    ui_cells_hline(c, 2, 0, D_COLS - 1, BCYAN, BLUE);

    for (int i = s.top, line = D_LIST_TOP; i < s.rows.count && line <= D_LIST_BOTTOM; i++, line++) {
        const SettingRow *row = &s.rows.rows[i];
        if (row->kind == SR_HEADER) {
            wchar_t head[UI_CELLS_MAX_COLS + 1];
            StringCchPrintfW(head, ARRAYSIZE(head), L" %s ", row->label);
            for (int col = 2; col < D_COLS - 2; col++)
                ui_cells_put(c, line, col, L"─", 1, BCYAN, BLUE);
            ui_cells_put(c, line, (D_COLS - lstrlenW(head)) / 2, head, -1, YELLOW, BLUE);
            continue;
        }
        BOOL sel = i == s.sel;
        int fg = sel ? BLACK : (row->danger ? RED + 8 : WHITE), bg = sel ? CYAN : BLUE;
        ui_cells_put(c, line, 1, L"", inner, fg, bg);
        wchar_t text[UI_CELLS_MAX_COLS + 1];
        if (row->kind == SR_TOGGLE) {
            StringCchPrintfW(text, ARRAYSIZE(text), L" [%s] %s", row->on ? L"√" : L" ", row->label);
            ui_cells_put(c, line, 1, text, -1, fg, bg);
        } else if (row->kind == SR_CHOICE) {
            StringCchPrintfW(text, ARRAYSIZE(text), L"     %s", row->label);
            ui_cells_put(c, line, 1, text, -1, fg, bg);
            wchar_t value[64];
            StringCchPrintfW(value, 64, L"< %s >", row->value);
            int len = lstrlenW(value);
            ui_cells_put(c, line, D_COLS - 2 - len, value, -1, sel ? BLACK : LGREEN, bg);
        } else {
            StringCchPrintfW(text, ARRAYSIZE(text), L"  » %s", row->label);
            ui_cells_put(c, line, 1, text, -1, fg, bg);
            if (row->value[0]) {
                int start = 1 + lstrlenW(text) + 2, room = D_COLS - 2 - start;
                if (room > 4) {
                    const wchar_t *v = row->value;
                    int vl = lstrlenW(v);
                    wchar_t cut[UI_CELLS_MAX_COLS + 1];
                    if (vl > room) {                   /* длинный путь — показываем конец */
                        StringCchPrintfW(cut, ARRAYSIZE(cut), L"…%s", v + vl - (room - 1));
                        v = cut;
                    }
                    ui_cells_put(c, line, D_COLS - 2 - lstrlenW(v), v, -1, sel ? BLACK : GREY, bg);
                }
            }
        }
    }
    if (overflow()) {                                  /* полоса прокрутки справа: ░ и █ */
        int h = D_LIST_BOTTOM - D_LIST_TOP + 1, pos = D_LIST_TOP + (h - 1) * s.top / (s.rows.count - 1);
        for (int line = D_LIST_TOP; line <= D_LIST_BOTTOM; line++)
            ui_cells_put(c, line, D_COLS - 1, line == pos ? L"█" : L"░", 1, BCYAN, BLUE);
    }
    ui_cells_hline(c, D_ROWS - 3, 0, D_COLS - 1, BCYAN, BLUE);
    ui_cells_put(c, D_ROWS - 2, 2, L"↑↓ выбор   ←→ менять   Enter нажать   Esc выход", -1, BCYAN, BLUE);
}

static void dos_paint(HDC dc)
{
    static UiCells cells;
    dos_build(&cells);
    ui_cells_paint(dc, &cells, s.scale);
}

/* ================= Общее: шрифты, размер, мышь, клавиши ================= */

static void free_fonts(void)
{
    for (int i = 0; i < 4; i++) {
        if (s.font[i])
            DeleteObject(s.font[i]);
        s.font[i] = NULL;
    }
}

static SIZE window_size(void)
{
    SIZE z;
    switch (s.style) {
    case UI_STYLE_CLASSIC: z.cx = px(C_W); z.cy = px(C_H); break;
    case UI_STYLE_DOS:     z.cx = D_COLS * VGA_W * s.scale; z.cy = D_ROWS * VGA_H * s.scale; break;
    default:               z.cx = px(M_W); z.cy = px(M_H); break;
    }
    return z;
}

static void apply_style(int style)
{
    s.style = style;
    free_fonts();
    if (style == UI_STYLE_CLASSIC) {
        s.font[0] = ui_font(px(11), FW_BOLD, L"Tahoma", NONANTIALIASED_QUALITY);
        s.font[1] = ui_font(px(11), FW_NORMAL, L"Tahoma", NONANTIALIASED_QUALITY);
    } else if (style == UI_STYLE_DOS) {
        s.scale = ui_dos_scale();
    } else {
        s.font[0] = ui_font(px(20), FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
        s.font[1] = ui_font(px(14), FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
        s.font[2] = ui_font(px(12), FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
        s.font[3] = ui_font(px(12), FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
    }
    if (!s.hwnd)
        return;
    DWORD corners = style == UI_STYLE_MAIN ? 2 : 1;   /* скруглить только основной вид */
    DwmSetWindowAttribute(s.hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corners, sizeof corners);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    SIZE z = window_size();
    SetWindowPos(s.hwnd, NULL, (work.left + work.right - z.cx) / 2, (work.top + work.bottom - z.cy) / 2,
                 z.cx, z.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    ensure_visible();
    InvalidateRect(s.hwnd, NULL, FALSE);
}

/* Что под мышью: номер строки (или -1) и часть строки. */
static int hit(POINT pt, int *part)
{
    *part = P_NONE;
    if (s.style == UI_STYLE_MAIN) {
        RECT x = main_close();
        if (PtInRect(&x, pt)) { *part = P_CLOSE; return -1; }
    } else if (s.style == UI_STYLE_CLASSIC) {
        RECT x = classic_close(), ok = classic_ok();
        if (PtInRect(&x, pt)) { *part = P_CLOSE; return -1; }
        if (PtInRect(&ok, pt)) { *part = P_CLOSE + 1; return -1; }
    } else {
        int cw = VGA_W * s.scale, ch = VGA_H * s.scale, col = pt.x / cw, line = pt.y / ch;
        if (line == 1 && col >= D_COLS - 6 && col < D_COLS - 3) { *part = P_CLOSE; return -1; }
        if (line < D_LIST_TOP || line > D_LIST_BOTTOM)
            return -1;
        int i = s.top + line - D_LIST_TOP;
        if (i >= s.rows.count || s.rows.rows[i].kind == SR_HEADER)
            return -1;
        *part = P_ROW;
        if (s.rows.rows[i].kind == SR_CHOICE) {
            int len = lstrlenW(s.rows.rows[i].value) + 4, start = D_COLS - 2 - len;
            if (col == start) *part = P_LEFT;
            if (col == start + len - 1) *part = P_RIGHT;
        }
        return i;
    }
    for (int i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        if (PtInRect(&r, pt) && s.rows.rows[i].kind != SR_HEADER) {
            *part = s.style == UI_STYLE_MAIN ? main_hit_part(pt, i, r) : classic_hit_part(pt, i, r);
            return i;
        }
    }
    return -1;
}

static void paint(HDC dc)
{
    switch (s.style) {
    case UI_STYLE_CLASSIC: classic_paint(dc); break;
    case UI_STYLE_DOS:     dos_paint(dc); break;
    default:               main_paint(dc); break;
    }
}

static LRESULT CALLBACK proc(HWND hwnd, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        HDC mem = CreateCompatibleDC(dc);                /* рисуем в памяти — без мигания */
        HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
        HGDIOBJ old = SelectObject(mem, bmp);
        paint(mem);
        BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
        SelectObject(mem, old);
        DeleteObject(bmp);
        DeleteDC(mem);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_NCHITTEST: {                                  /* таскать окно за пустое место */
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int part;
        ScreenToClient(hwnd, &pt);
        return (hit(pt, &part) >= 0 || part != P_NONE) ? HTCLIENT : HTCAPTION;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int part, i = hit(pt, &part);
        if (i != s.hover || part != s.hover_part) {
            s.hover = i;
            s.hover_part = part;
            InvalidateRect(hwnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { .cbSize = sizeof tme, .dwFlags = TME_LEAVE, .hwndTrack = hwnd };
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        s.hover = -1;
        s.hover_part = P_NONE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int part, i = hit(pt, &part);
        if (part == P_CLOSE || part == P_CLOSE + 1) {
            settings_window_close();
        } else if (i >= 0) {
            select_row(i);
            press(i, part == P_LEFT ? -1 : part == P_RIGHT ? 1 : 0);
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        scroll(GET_WHEEL_DELTA_WPARAM(wp) > 0 ? -2 : 2);
        return 0;
    case WM_KEYDOWN:
        switch (wp) {
        case VK_UP:     move(-1); break;
        case VK_DOWN:   move(1); break;
        case VK_PRIOR:  for (int k = 0; k < 6; k++) move(-1); break;
        case VK_NEXT:   for (int k = 0; k < 6; k++) move(1); break;
        case VK_HOME:   s.sel = 0; if (s.rows.count && s.rows.rows[0].kind == SR_HEADER) move(1); else select_row(0); break;
        case VK_END:    s.sel = s.rows.count - 1; select_row(s.sel); break;
        case VK_LEFT:   if (s.sel >= 0 && s.rows.rows[s.sel].kind == SR_CHOICE) press(s.sel, -1); break;
        case VK_RIGHT:  if (s.sel >= 0 && s.rows.rows[s.sel].kind == SR_CHOICE) press(s.sel, 1); break;
        case VK_RETURN:
        case VK_SPACE:  press(s.sel, 0); break;
        case VK_ESCAPE: settings_window_close(); break;
        default: break;
        }
        return 0;
    case WM_CLOSE:
        settings_window_close();
        return 0;
    case WM_DESTROY:
        s.hwnd = NULL;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, m, wp, lp);
}

void settings_window_show(HINSTANCE inst, HWND owner, UINT msg, int dpi, int style, const SettingRows *rows)
{
    static BOOL registered;
    if (!registered) {
        WNDCLASSEXW wc = { .cbSize = sizeof wc };
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        wc.lpszClassName = L"Polka.Settings";
        RegisterClassExW(&wc);
        registered = TRUE;
    }
    s.owner = owner;
    s.msg = msg;
    s.rows = *rows;
    s.dpi = dpi ? dpi : 96;
    s.hover = -1;
    s.hover_part = P_NONE;
    if (!s.hwnd) {
        s.sel = -1;
        s.top = 0;
        s.hwnd = CreateWindowExW(WS_EX_TOPMOST, L"Polka.Settings", L"Полка — настройки", WS_POPUP,
                                 0, 0, 100, 100, NULL, NULL, inst, NULL);
        if (!s.hwnd)
            return;
        BOOL dark = TRUE;
        DwmSetWindowAttribute(s.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    }
    if (s.sel < 0)
        move(1);
    apply_style(style);
    ShowWindow(s.hwnd, SW_SHOW);
    SetForegroundWindow(s.hwnd);
}

void settings_window_update(const SettingRows *rows, int style)
{
    if (!s.hwnd)
        return;
    s.rows = *rows;
    if (s.sel >= s.rows.count)
        s.sel = -1;
    if (s.sel < 0)
        move(1);
    if (style != s.style)
        apply_style(style);
    ensure_visible();
    InvalidateRect(s.hwnd, NULL, FALSE);
}

void settings_window_close(void)
{
    if (s.hwnd)
        DestroyWindow(s.hwnd);
    free_fonts();
}

BOOL settings_window_open(void) { return s.hwnd != NULL; }
HWND settings_window_hwnd(void) { return s.hwnd; }
