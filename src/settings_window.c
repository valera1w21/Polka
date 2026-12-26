#include <windows.h>
#include <strsafe.h>
#include "settings_window.h"
#include "version.h"
#include "smooth.h"
#include "ui.h"
#include "vga_font.h"
#include "sysdll.h"
#include "lang.h"

/* Куда попала мышь в строке. */
enum { P_NONE, P_ROW, P_LEFT, P_RIGHT, P_CLOSE, P_OK };   /* части строки и окна под мышью */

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
enum { M_W = 560, M_H = 640, M_TOP = 76, M_FOOT = 44, M_HEAD_H = 46, M_ROW_H = 42, M_SIDE = 20 };
/* Классика */
enum { C_W = 470, C_H = 540, C_TITLE = 20, C_LIST_TOP = 32, C_FOOT = 40, C_HEAD_H = 26, C_ROW_H = 24, C_GAP = 8 };
/* DOS (в клетках) */
enum { D_COLS = 62, D_ROWS = 26, D_LIST_TOP = 3, D_LIST_BOTTOM = 22 };

/* Разделы: строка-заголовок и строки после него до следующего заголовка. */
static BOOL is_header(int i) { return s.rows.rows[i].kind == SR_HEADER; }
static BOOL section_first(int i) { return i == 0 || is_header(i - 1); }
static BOOL section_last(int i) { return i + 1 >= s.rows.count || is_header(i + 1); }

/* Номер раздела строки (0, 1, 2…) — для цвета значка раздела. */
static int section_index(int i)
{
    int n = -1;
    for (int j = 0; j <= i && j < s.rows.count; j++)
        if (is_header(j))
            n++;
    return n < 0 ? 0 : n;
}

static COLORREF section_color(int i)
{
    static const COLORREF kColors[] = {
        RGB(147, 130, 196), RGB(110, 170, 240), RGB(214, 100, 90), RGB(70, 170, 150),
        RGB(208, 138, 69), RGB(110, 200, 140), RGB(160, 165, 180),
    };
    return kColors[section_index(i) % (int)ARRAYSIZE(kColors)];
}

/* Как обрезать значение: путь — серединой (видно начало и имя файла), текст — с конца. */
static UINT value_ellipsis(const wchar_t *value)
{
    return wcschr(value, L'\\') ? DT_PATH_ELLIPSIS : DT_END_ELLIPSIS;
}

static int row_height(int i)
{
    BOOL head = is_header(i);
    switch (s.style) {
    case UI_STYLE_CLASSIC:          /* последняя строка раздела — с запасом под рамку */
        return px(head ? C_HEAD_H : C_ROW_H + (section_last(i) ? C_GAP : 0));
    case UI_STYLE_DOS:              /* заголовок — две строки: пустая и сам заголовок */
        return VGA_H * s.scale * (head ? 2 : 1);
    default:
        return px(head ? M_HEAD_H : M_ROW_H);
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
        int h = row_height(j), need = h;
        if (is_header(j) && j + 1 < s.rows.count)
            need += row_height(j + 1);              /* заголовок не остаётся внизу один, без строк */
        if (y + need > area.bottom)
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

/* Пройти по видимым строкам: fn(ctx, номер, прямоугольник). Раскладка одна
   на все три вида и на мышь — row_rect. */
static void for_visible_rows(void (*fn)(void *ctx, int i, RECT r), void *ctx)
{
    for (int i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        fn(ctx, i, r);
    }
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
    SetRect(right, r.right - px(12) - aw, r.top, r.right - px(12), r.bottom);
    SetRect(value, right->left - ext.cx - px(6), r.top, right->left - px(6), r.bottom);
    SetRect(left, value->left - aw, r.top, value->left, r.bottom);
}

/* Карточки разделов: каждая группа строк — на своей плашке со скруглёнными углами.
   Если раздел уходит за край списка, плашка продолжается за край (её обрежет). */
static void main_cards(HDC dc)
{
    RECT card = { 0 };
    BOOL open = FALSE;
    int i;
    for (i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        if (is_header(i))
            continue;
        if (!open) {
            card = r;
            if (!section_first(i))
                card.top -= px(20);
            open = TRUE;
        }
        card.bottom = r.bottom;
        if (section_last(i)) {
            smooth_round_rect(dc, &card, UI_PANEL, px(16));
            open = FALSE;
        }
    }
    if (open) {
        card.bottom += px(20);
        smooth_round_rect(dc, &card, UI_PANEL, px(16));
    }
}

static void main_title(HDC dc)
{
    wchar_t ver[48];
    RECT t = { px(24), px(18), px(M_W - 60), px(46) };
    ui_text(dc, s.font[0], UI_TEXT, TR(L"Настройки"), t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    StringCchPrintfW(ver, ARRAYSIZE(ver), TR(L"Полка %s"), POLKA_VERSION);
    RECT v = { px(24), px(46), px(M_W - 60), px(64) };
    ui_text(dc, s.font[2], UI_MUTED, ver, v, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    RECT x = main_close();
    if (s.hover_part == P_CLOSE)
        smooth_ellipse(dc, &x, UI_BUTTON2);
    smooth_cross(dc, &x, s.hover_part == P_CLOSE ? UI_TEXT : UI_MUTED, (float)px(2));
}

/* Заголовок раздела: цветной квадратик и название — у каждого раздела свой цвет. */
static void main_section_title(HDC dc, int i, RECT r)
{
    int cy = r.bottom - px(14);
    RECT icon = { r.left + px(4), cy - px(8), r.left + px(4) + px(16), cy + px(8) };
    smooth_round_rect(dc, &icon, section_color(i), px(6));
    RECT h = { icon.right + px(10), cy - px(12), r.right, cy + px(12) };
    ui_text(dc, s.font[3], UI_TEXT, s.rows.rows[i].label, h, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

/* Переключатель-«таблетка»: синий — включено, серый — выключено. Вернёт левый край. */
static int main_toggle(HDC dc, RECT r, BOOL on)
{
    int cy = (r.top + r.bottom) / 2;
    RECT pill = { r.right - px(16) - px(40), cy - px(11), r.right - px(16), cy + px(11) };
    smooth_round_rect(dc, &pill, on ? UI_ACCENT : UI_BUTTON2, px(22));
    int k = px(18), kx = on ? pill.right - px(2) - k : pill.left + px(2);
    RECT knob = { kx, cy - k / 2, kx + k, cy - k / 2 + k };
    smooth_ellipse(dc, &knob, RGB(255, 255, 255));
    return pill.left;
}

/* «‹ значение ›»; стрелка под мышью — ярче. Вернёт левый край. */
static int main_choice(HDC dc, int i, RECT r)
{
    RECT left, value, right;
    const SettingRow *row = &s.rows.rows[i];
    main_choice_parts(dc, r, row, &left, &value, &right);
    BOOL hl = i == s.hover && s.hover_part == P_LEFT, hr = i == s.hover && s.hover_part == P_RIGHT;
    ui_text(dc, s.font[1], hl ? UI_TEXT : UI_MUTED, L"‹", left, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    ui_text(dc, s.font[1], UI_ACCENT2, row->value, value, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    ui_text(dc, s.font[1], hr ? UI_TEXT : UI_MUTED, L"›", right, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    return left.left;
}

/* Кнопка: «›» справа и пояснение серым. Вернёт левый край.
   Пояснению — правая половина строки, а если подпись короче половины, то и всё место после неё. */
static int main_button(HDC dc, RECT r, const SettingRow *row)
{
    RECT chevron = { r.right - px(16) - px(14), r.top, r.right - px(16), r.bottom };
    ui_text(dc, s.font[1], UI_MUTED, L"›", chevron, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (!row->value[0])
        return chevron.left;
    SIZE label = { 0, 0 };
    SelectObject(dc, s.font[1]);
    GetTextExtentPoint32W(dc, row->label, lstrlenW(row->label), &label);
    int middle = (r.left + r.right) / 2, after_label = r.left + px(16) + label.cx + px(24);
    RECT val = { after_label < middle ? after_label : middle, r.top, chevron.left - px(8), r.bottom };
    ui_text(dc, s.font[2], UI_MUTED, row->value, val, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | value_ellipsis(row->value));
    return val.left;
}

static void main_row(void *ctx, int i, RECT r)
{
    HDC dc = ctx;
    const SettingRow *row = &s.rows.rows[i];
    if (row->kind == SR_HEADER) {
        main_section_title(dc, i, r);
        return;
    }
    if (!section_first(i)) {                         /* тонкая черта между строками в карточке */
        RECT line = { r.left + px(14), r.top, r.right - px(14), r.top + px(1) };
        ui_fill(dc, line, UI_BUTTON);
    }
    RECT bg = r;
    InflateRect(&bg, -px(4), -px(3));
    if (i == s.sel) {
        smooth_round_rect(dc, &bg, UI_BUTTON2, px(10));
        RECT mark = { bg.left, bg.top + px(8), bg.left + px(3), bg.bottom - px(8) };
        smooth_round_rect(dc, &mark, section_color(i), px(3));   /* полоска цвета раздела у выбранной */
    } else if (i == s.hover) {
        smooth_round_rect(dc, &bg, UI_BUTTON, px(10));
    }
    int control = row->kind == SR_TOGGLE ? main_toggle(dc, r, row->on)
                : row->kind == SR_CHOICE ? main_choice(dc, i, r)
                : main_button(dc, r, row);
    RECT label = { r.left + px(16), r.top, control - px(8), r.bottom };
    ui_text(dc, s.font[1], row->danger ? UI_BAD : UI_TEXT, row->label, label,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void main_scrollbar(HDC dc, RECT area)
{
    int h = area.bottom - area.top;
    RECT bar = { area.right + px(6), area.top + h * s.top / s.rows.count, area.right + px(9), 0 };
    bar.bottom = bar.top + h * 2 / 5;
    if (bar.bottom > area.bottom) bar.bottom = area.bottom;
    smooth_round_rect(dc, &bar, UI_BUTTON2, px(3));
}

static void main_paint(HDC dc)
{
    RECT all = { 0, 0, px(M_W), px(M_H) };
    ui_fill(dc, all, UI_BG);
    main_title(dc);

    RECT area = list_area();
    HRGN clip = CreateRectRgn(area.left, area.top, area.right, area.bottom);
    SelectClipRgn(dc, clip);
    main_cards(dc);
    for_visible_rows(main_row, dc);
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);
    if (overflow())
        main_scrollbar(dc, area);

    RECT foot = { px(24), px(M_H - M_FOOT), px(M_W - 24), px(M_H - 12) };
    ui_text(dc, s.font[2], UI_MUTED, TR(L"↑↓ выбор  ·  ←→ изменить  ·  Enter — нажать  ·  Esc — закрыть"), foot,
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
    int h = px(C_ROW_H) - px(4), bw = px(16), fw = px(150);
    SetRect(right, r.right - px(14) - bw, r.top + px(2), r.right - px(14), r.top + px(2) + h);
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

/* Конец раздела, начатого строкой first: последняя видимая строка раздела и
   признак «раздел продолжается ниже края списка». */
static int section_end(int first, RECT *last, BOOL *cut)
{
    int i = first;
    *cut = FALSE;
    row_rect(first, last);
    while (i + 1 < s.rows.count && !is_header(i + 1)) {
        RECT r;
        if (!row_rect(i + 1, &r)) {
            *cut = TRUE;
            break;
        }
        *last = r;
        i++;
    }
    return i;
}

/* Рамки с подписью вокруг разделов. Раздел, начатый выше края списка, рисуется
   без верхней кромки, а уходящий вниз — без нижней (их срежет клип). */
static void classic_group_boxes(HDC dc, HFONT caption)
{
    RECT area = list_area();
    int t = px(1);
    for (int i = s.top; i < s.rows.count; i++) {
        RECT first;
        if (!row_rect(i, &first))
            break;
        RECT last;
        BOOL cut;
        int end = section_end(i, &last, &cut);
        RECT box = { first.left + px(4), first.top - px(8), first.right - px(4),
                     cut ? area.bottom + px(8) : last.top + px(C_ROW_H) + px(3) };
        if (is_header(i))
            box.top = (first.top + first.bottom) / 2;
        ui_etched(dc, box, t);
        if (is_header(i)) {
            SIZE ext;
            SelectObject(dc, caption);
            GetTextExtentPoint32W(dc, s.rows.rows[i].label, lstrlenW(s.rows.rows[i].label), &ext);
            RECT cap = { box.left + px(8), first.top, box.left + px(8) + ext.cx + px(8), first.bottom };
            ui_fill(dc, cap, UI95_FACE);                     /* подпись «разрывает» верхнюю кромку */
            ui_text(dc, caption, UI95_DARK, s.rows.rows[i].label, cap, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        i = end;
    }
}

static void classic_title(HDC dc)
{
    RECT title = { px(3), px(3), px(C_W - 3), px(3 + C_TITLE) };
    ui_fill(dc, title, UI95_NAVY);
    RECT tt = { title.left + px(6), title.top, title.right, title.bottom };
    ui_text(dc, s.font[0], UI95_LIGHT, TR(L"Настройки Полки"), tt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    ui_button95(dc, s.font[0], classic_close(), L"×", s.hover_part == P_CLOSE, FALSE, px(1));
}

static int text_width(HDC dc, HFONT font, const wchar_t *text)
{
    SIZE ext;
    SelectObject(dc, font);
    GetTextExtentPoint32W(dc, text, lstrlenW(text), &ext);
    return ext.cx;
}

/* «◄ [значение] ►» справа. Вернёт левый край. */
static int classic_choice(HDC dc, int i, RECT r)
{
    RECT left, field, right;
    int t = px(1);
    classic_choice_parts(r, &left, &field, &right);
    ui_button95(dc, s.font[1], left, L"", i == s.hover && s.hover_part == P_LEFT, FALSE, t);
    triangle(dc, left, TRUE);
    ui_fill(dc, field, UI95_LIGHT);
    ui_bevel(dc, field, FALSE, t);
    RECT fv = field;
    InflateRect(&fv, -px(4), 0);
    ui_text(dc, s.font[1], UI95_DARK, s.rows.rows[i].value, fv, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    ui_button95(dc, s.font[1], right, L"", i == s.hover && s.hover_part == P_RIGHT, FALSE, t);
    triangle(dc, right, FALSE);
    return left.left;
}

/* Кнопка 95-го по ширине надписи; пояснение — серым правее. */
static void classic_button(HDC dc, int i, RECT r)
{
    const SettingRow *row = &s.rows.rows[i];
    RECT b = { r.left + px(34), r.top + px(2), r.left + px(34) + text_width(dc, s.font[1], row->label) + px(20), r.bottom - px(2) };
    if (b.right > r.right - px(14)) b.right = r.right - px(14);
    ui_button95(dc, s.font[1], b, row->label, i == s.hover, FALSE, px(1));
    if (i == s.sel) {
        RECT focus = b;
        InflateRect(&focus, -px(3), -px(3));
        DrawFocusRect(dc, &focus);
    }
    if (row->value[0]) {
        RECT val = { b.right + px(8), r.top, r.right - px(14), r.bottom };
        ui_text(dc, s.font[1], UI95_SHADOW, row->value, val, DT_LEFT | DT_VCENTER | DT_SINGLELINE | value_ellipsis(row->value));
    }
}

static void classic_row(void *ctx, int i, RECT r)
{
    HDC dc = ctx;
    const SettingRow *row = &s.rows.rows[i];
    if (row->kind == SR_HEADER)
        return;                                      /* подпись рамки нарисована вместе с рамкой */
    r.bottom = r.top + px(C_ROW_H);                 /* у последней строки раздела ниже — запас под рамку */
    if (row->kind == SR_BUTTON) {
        classic_button(dc, i, r);
        return;
    }
    RECT label = { r.left + px(34), r.top, r.right - px(14), r.bottom };
    if (row->kind == SR_TOGGLE) {
        int cy = (r.top + r.bottom) / 2;
        RECT box = { r.left + px(14), cy - px(7), r.left + px(14) + px(13), cy - px(7) + px(13) };
        classic_checkbox(dc, box, row->on);
    } else {
        label.right = classic_choice(dc, i, r) - px(6);
    }
    BOOL sel = i == s.sel;
    if (sel) {                                       /* выбранная строка — синяя полоса, как в списках 95-го */
        RECT hl = { label.left - px(2), r.top + px(3), label.left + text_width(dc, s.font[1], row->label) + px(2), r.bottom - px(3) };
        if (hl.right > label.right) hl.right = label.right;
        ui_fill(dc, hl, UI95_NAVY);
        DrawFocusRect(dc, &hl);
    }
    ui_text(dc, s.font[1], sel ? UI95_LIGHT : (row->danger ? RGB(128, 0, 0) : UI95_DARK), row->label, label,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static void classic_scrollbar(HDC dc, RECT area)
{
    RECT track = { area.right, area.top, area.right + px(14), area.bottom };
    ui_fill(dc, track, RGB(224, 224, 224));
    int h = track.bottom - track.top;
    RECT thumb = { track.left, track.top + h * s.top / s.rows.count, track.right, 0 };
    thumb.bottom = thumb.top + h * 2 / 5;
    if (thumb.bottom > track.bottom) thumb.bottom = track.bottom;
    ui_fill(dc, thumb, UI95_FACE);
    ui_bevel(dc, thumb, TRUE, px(1));
}

static void classic_paint(HDC dc)
{
    RECT all = { 0, 0, px(C_W), px(C_H) };
    ui_fill(dc, all, UI95_FACE);
    ui_bevel(dc, all, TRUE, px(1));
    classic_title(dc);

    /* Разделы — «рамки с подписью» (group box), как в свойствах Windows 95. */
    RECT area = list_area();
    HRGN clip = CreateRectRgn(area.left, area.top, area.right, area.bottom);
    SelectClipRgn(dc, clip);
    classic_group_boxes(dc, s.font[0]);
    for_visible_rows(classic_row, dc);
    SelectClipRgn(dc, NULL);
    DeleteObject(clip);
    if (overflow())
        classic_scrollbar(dc, area);

    RECT hint = { px(12), px(C_H - 32), px(C_W - 110), px(C_H - 9) };
    ui_text(dc, s.font[1], UI95_DARK, TR(L"Стрелки — выбор и смена, Enter — нажать"), hint,
            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    ui_button95(dc, s.font[1], classic_ok(), TR(L"Закрыть"), s.hover_part == P_OK, TRUE, px(1));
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

enum { V_BLACK = UI_VGA_BLACK, V_BLUE = UI_VGA_BLUE, V_CYAN = UI_VGA_CYAN, V_BCYAN = UI_VGA_BCYAN,
       V_YELLOW = UI_VGA_YELLOW, V_WHITE = UI_VGA_WHITE, V_GREY = UI_VGA_GREY, V_LGREEN = UI_VGA_LGREEN,
       V_BRED = UI_VGA_RED + 8 };

/* Пояснение кнопки — по правому краю; длинный путь — его конец, с «…» впереди. */
static void dos_note(UiCells *c, int line, int from, const wchar_t *note, int fg, int bg)
{
    int room = D_COLS - 2 - from, len = lstrlenW(note);
    if (room <= 4)
        return;
    wchar_t cut[UI_CELLS_MAX_COLS + 1];
    if (len > room) {
        StringCchPrintfW(cut, ARRAYSIZE(cut), L"…%s", note + len - (room - 1));
        note = cut;
    }
    ui_cells_put(c, line, D_COLS - 2 - lstrlenW(note), note, -1, fg, bg);
}

static void dos_row(void *ctx, int i, RECT r)
{
    UiCells *c = ctx;
    const SettingRow *row = &s.rows.rows[i];
    int line = r.top / (VGA_H * s.scale), inner = D_COLS - 2;
    wchar_t text[UI_CELLS_MAX_COLS + 1];
    if (row->kind == SR_HEADER) {
        /* Заголовок раздела — серая полоса во всю ширину (выбранная строка — бирюзовая,
           не спутать), над ней пустая строка. */
        StringCchPrintfW(text, ARRAYSIZE(text), L" ■ %s", row->label);
        CharUpperW(text);
        ui_cells_put(c, line + 1, 1, text, inner, V_BLACK, V_GREY);
        return;
    }
    BOOL sel = i == s.sel;
    int fg = sel ? V_BLACK : (row->danger ? V_BRED : V_WHITE), bg = sel ? V_CYAN : V_BLUE;
    ui_cells_put(c, line, 1, L"", inner, fg, bg);
    switch (row->kind) {
    case SR_TOGGLE:
        StringCchPrintfW(text, ARRAYSIZE(text), L" [%s] %s", row->on ? L"√" : L" ", row->label);
        ui_cells_put(c, line, 1, text, -1, fg, bg);
        break;
    case SR_CHOICE: {
        wchar_t value[64];
        StringCchPrintfW(text, ARRAYSIZE(text), L"     %s", row->label);
        ui_cells_put(c, line, 1, text, -1, fg, bg);
        StringCchPrintfW(value, ARRAYSIZE(value), L"< %s >", row->value);
        ui_cells_put(c, line, D_COLS - 2 - lstrlenW(value), value, -1, sel ? V_BLACK : V_LGREEN, bg);
        break;
    }
    default:
        StringCchPrintfW(text, ARRAYSIZE(text), L"  » %s", row->label);
        ui_cells_put(c, line, 1, text, -1, fg, bg);
        if (row->value[0])
            dos_note(c, line, 1 + lstrlenW(text) + 2, row->value, sel ? V_BLACK : V_GREY, bg);
        break;
    }
}

static void dos_build(UiCells *c)
{
    ui_cells_clear(c, D_COLS, D_ROWS, V_BCYAN, V_BLUE);
    ui_cells_frame(c, 0, 0, D_ROWS - 1, D_COLS - 1, V_BCYAN, V_BLUE);
    const wchar_t *title = TR(L" Настройки Полки ");
    ui_cells_put(c, 0, (D_COLS - lstrlenW(title)) / 2, title, -1, V_BLACK, V_CYAN);
    wchar_t ver[48];
    StringCchPrintfW(ver, ARRAYSIZE(ver), TR(L"Версия %s"), POLKA_VERSION);
    ui_cells_put(c, 1, 2, ver, -1, V_YELLOW, V_BLUE);
    BOOL x_hot = s.hover_part == P_CLOSE;
    ui_cells_put(c, 1, D_COLS - 6, L"[■]", -1, x_hot ? V_BLACK : V_WHITE, x_hot ? V_CYAN : V_BLUE);
    ui_cells_hline(c, 2, 0, D_COLS - 1, V_BCYAN, V_BLUE);

    for_visible_rows(dos_row, c);

    if (overflow()) {                                  /* полоса прокрутки справа: ░ и █ */
        int h = D_LIST_BOTTOM - D_LIST_TOP + 1, pos = D_LIST_TOP + (h - 1) * s.top / (s.rows.count - 1);
        for (int line = D_LIST_TOP; line <= D_LIST_BOTTOM; line++)
            ui_cells_put(c, line, D_COLS - 1, line == pos ? L"█" : L"░", 1, V_BCYAN, V_BLUE);
    }
    ui_cells_hline(c, D_ROWS - 3, 0, D_COLS - 1, V_BCYAN, V_BLUE);
    ui_cells_put(c, D_ROWS - 2, 2, TR(L"↑↓ выбор   ←→ менять   Enter нажать   Esc выход"), -1, V_BCYAN, V_BLUE);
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
        s.font[3] = ui_font(px(15), FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
    }
    if (!s.hwnd)
        return;
    DWORD corners = style == UI_STYLE_MAIN ? 2 : 1;   /* скруглить только основной вид */
    sys_dwm_set_attribute(s.hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corners, sizeof corners);
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    SIZE z = window_size();
    SetWindowPos(s.hwnd, NULL, (work.left + work.right - z.cx) / 2, (work.top + work.bottom - z.cy) / 2,
                 z.cx, z.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    ensure_visible();
    InvalidateRect(s.hwnd, NULL, FALSE);
}

/* Что под мышью: номер строки (или -1) и часть строки. */
static int dos_hit_part(POINT pt, int i)
{
    if (s.rows.rows[i].kind != SR_CHOICE)
        return P_ROW;
    int col = pt.x / (VGA_W * s.scale);
    int len = lstrlenW(s.rows.rows[i].value) + 4, start = D_COLS - 2 - len;   /* «< значение >» */
    if (col == start) return P_LEFT;
    if (col == start + len - 1) return P_RIGHT;
    return P_ROW;
}

/* Крестик (и «Закрыть» в Классике) текущего вида; P_NONE — мимо. */
static int close_part(POINT pt)
{
    switch (s.style) {
    case UI_STYLE_CLASSIC: {
        RECT x = classic_close(), ok = classic_ok();
        if (PtInRect(&x, pt)) return P_CLOSE;
        if (PtInRect(&ok, pt)) return P_OK;
        return P_NONE;
    }
    case UI_STYLE_DOS: {
        int col = pt.x / (VGA_W * s.scale), line = pt.y / (VGA_H * s.scale);
        return line == 1 && col >= D_COLS - 6 && col < D_COLS - 3 ? P_CLOSE : P_NONE;
    }
    default: {
        RECT x = main_close();
        return PtInRect(&x, pt) ? P_CLOSE : P_NONE;
    }
    }
}

/* Что под мышью: номер строки (или -1) и её часть (P_*). Раскладка строк одна на все виды — row_rect. */
static int hit(POINT pt, int *part)
{
    *part = close_part(pt);
    if (*part != P_NONE)
        return -1;
    for (int i = s.top; i < s.rows.count; i++) {
        RECT r;
        if (!row_rect(i, &r))
            break;
        if (!PtInRect(&r, pt) || is_header(i))
            continue;
        switch (s.style) {
        case UI_STYLE_CLASSIC: *part = classic_hit_part(pt, i, r); break;
        case UI_STYLE_DOS:     *part = dos_hit_part(pt, i); break;
        default:               *part = main_hit_part(pt, i, r); break;
        }
        return i;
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

static void paint_buffered(HDC dc, const RECT *rc, void *ctx)
{
    (void)rc; (void)ctx;
    paint(dc);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT m, WPARAM wp, LPARAM lp)
{
    switch (m) {
    case WM_PAINT:
        ui_paint_buffered(hwnd, paint_buffered, NULL);
        return 0;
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
        if (part == P_CLOSE || part == P_OK) {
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

/* Под этим названием окно видно в панели задач. */
static const wchar_t *window_title(void) { return TR(L"Полка — настройки"); }

void settings_window_show(HINSTANCE inst, HWND owner, UINT msg, int dpi, int style, const SettingRows *rows)
{
    ui_register_class(inst, L"Polka.Settings", proc);
    s.owner = owner;
    s.msg = msg;
    s.rows = *rows;
    s.dpi = dpi ? dpi : 96;
    s.hover = -1;
    s.hover_part = P_NONE;
    if (!s.hwnd) {
        s.sel = -1;
        s.top = 0;
        s.hwnd = CreateWindowExW(WS_EX_TOPMOST, L"Polka.Settings", window_title(), WS_POPUP,
                                 0, 0, 100, 100, NULL, NULL, inst, NULL);
        if (!s.hwnd)
            return;
        BOOL dark = TRUE;
        sys_dwm_set_attribute(s.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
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
    SetWindowTextW(s.hwnd, window_title());          /* язык могли сменить прямо в этом окне */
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
