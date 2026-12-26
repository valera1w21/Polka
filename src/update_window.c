#include <windows.h>
#include <strsafe.h>
#include "update_window.h"
#include "version.h"
#include "vga_font.h"
#include "smooth.h"
#include "ui.h"
#include "sysdll.h"
#include "lang.h"

/* ================= Общее: состояние, тексты, кнопки ================= */

enum { S_ASK, S_WORK, S_DONE, S_FAILED };
enum { B_NONE, B_MAIN, B_SECOND, B_SKIP, B_CLOSE };

static struct {
    HWND       hwnd, owner;
    UINT       msg;
    UpdateInfo info;
    int        dpi, style, state, percent, hover, scale;
    wchar_t    error[256];
    wchar_t    notes[ARRAYSIZE(((UpdateInfo *)0)->notes)];   /* «что нового» на нынешнем языке */
    HFONT      font[4];          /* шрифты текущего вида */
} w;

static int px(int v) { return MulDiv(v, w.dpi, 96); }

static BOOL has_button(int which)
{
    switch (w.state) {
    case S_ASK:  return TRUE;
    case S_WORK: return FALSE;
    case S_DONE: return which != B_SKIP;
    default:     return which == B_MAIN || which == B_CLOSE;
    }
}

static const wchar_t *button_label(int which)
{
    if (which == B_SKIP)
        return TR(L"Пропустить эту версию");
    if (w.state == S_ASK)
        return which == B_MAIN ? TR(L"Обновить") : TR(L"Позже");
    if (w.state == S_DONE)
        return which == B_MAIN ? TR(L"Перезапустить") : TR(L"Потом");
    return TR(L"Закрыть");
}

static const wchar_t *title_text(void)
{
    return w.state == S_DONE   ? TR(L"Обновление готово")
         : w.state == S_FAILED ? TR(L"Не получилось обновить")
         : w.state == S_WORK   ? TR(L"Обновляю Полку…")
                               : TR(L"Есть обновление");
}

static void versions_text(wchar_t *out, size_t cap)
{
    StringCchPrintfW(out, cap, TR(L"Полка %s  →  %s"), POLKA_VERSION, w.info.version);
}

static void work_text(wchar_t *out, size_t cap)
{
    if (w.percent >= 96)
        StringCchCopyW(out, cap, TR(L"Проверяю подпись…"));
    else
        StringCchPrintfW(out, cap, TR(L"Качаю с GitHub…  %d%%"), w.percent);
}

static const wchar_t *body_text(void)
{
    if (w.state == S_ASK) {
        lang_notes(w.info.notes, w.notes, ARRAYSIZE(w.notes));   /* у выпуска текст бывает на двух языках */
        return w.notes[0] ? w.notes : TR(L"Описания нет — просто новая версия.");
    }
    if (w.state == S_DONE)
        return TR(L"Подпись сошлась, новая Полка на месте. «Перезапустить» — займёт секунду. "
               L"Или «Потом»: обновится при следующем запуске.");
    if (w.state == S_FAILED)
        return w.error;
    return L"";
}

static HFONT make(int size, int weight, const wchar_t *face, DWORD quality)
{
    return ui_font(px(size), weight, face, quality);
}

static void fill(HDC dc, RECT r, COLORREF c, int radius)
{
    if (radius)                                      /* скругления — гладкие (основной вид) */
        smooth_round_rect(dc, &r, c, radius);
    else
        ui_fill(dc, r, c);
}

#define text ui_text

/* ================= Основной вид: тёмный, скруглённый ================= */


enum { M_W = 460, M_H = 330 };

static RECT main_button(int which)
{
    int y = px(M_H - 62), h = px(38);
    RECT r = { 0, y, 0, y + h };
    switch (which) {
    case B_MAIN:   r.left = px(M_W - 24 - 150); r.right = px(M_W - 24); break;
    case B_SECOND: r.left = px(M_W - 24 - 150 - 12 - 110); r.right = px(M_W - 24 - 150 - 12); break;
    case B_SKIP:   r.left = px(24); r.right = px(24 + 170); break;
    default:       SetRectEmpty(&r); break;
    }
    return r;
}

static void main_fonts(void)
{
    w.font[0] = make(20, FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
    w.font[1] = make(14, FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
    w.font[2] = make(12, FW_NORMAL, L"Segoe UI", CLEARTYPE_QUALITY);
    w.font[3] = make(14, FW_SEMIBOLD, L"Segoe UI", CLEARTYPE_QUALITY);
}

static void main_paint(HDC dc)
{
    HFONT title = w.font[0], body = w.font[1], small = w.font[2], button = w.font[3];
    RECT all = { 0, 0, px(M_W), px(M_H) };
    fill(dc, all, UI_BG, 0);

    /* Кружок со значком: стрелка вниз, галочка или крестик — нарисованы гладко, не буквой. */
    RECT dot = { px(24), px(24), px(24 + 44), px(24 + 44) };
    smooth_ellipse(dc, &dot, w.state == S_FAILED ? UI_BAD : w.state == S_DONE ? UI_GOOD : UI_ACCENT);
    float stroke = (float)px(3);
    if (w.state == S_DONE)
        smooth_check(dc, &dot, RGB(255, 255, 255), stroke);
    else if (w.state == S_FAILED)
        smooth_cross(dc, &dot, RGB(255, 255, 255), stroke);
    else
        smooth_arrow_down(dc, &dot, RGB(255, 255, 255), stroke);

    RECT t = { px(84), px(22), px(M_W - 24), px(50) };
    text(dc, title, UI_TEXT, title_text(), t, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    wchar_t versions[96];
    versions_text(versions, 96);
    RECT v = { px(84), px(50), px(M_W - 24), px(70) };
    text(dc, small, UI_MUTED, versions, v, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    RECT box = { px(24), px(88), px(M_W - 24), px(M_H - 80) };
    fill(dc, box, UI_PANEL, px(12));
    RECT in = box;
    InflateRect(&in, -px(14), -px(12));
    if (w.state == S_WORK) {
        wchar_t line[64];
        work_text(line, 64);
        RECT l = { in.left, in.top + px(18), in.right, in.top + px(40) };
        text(dc, body, UI_TEXT, line, l, DT_LEFT | DT_SINGLELINE);
        RECT bar = { in.left, in.top + px(52), in.right, in.top + px(60) };
        fill(dc, bar, UI_BUTTON, px(8));
        RECT done = bar;
        done.right = bar.left + (bar.right - bar.left) * w.percent / 100;
        if (done.right > done.left + px(8))
            fill(dc, done, UI_ACCENT, px(8));
    } else {
        if (w.state == S_ASK) {
            RECT head = { in.left, in.top, in.right, in.top + px(20) };
            text(dc, small, UI_MUTED, TR(L"Что нового"), head, DT_LEFT | DT_SINGLELINE);
            in.top += px(24);
        }
        text(dc, body, w.state == S_FAILED ? UI_BAD : UI_TEXT, body_text(), in,
             DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    }

    for (int b = B_MAIN; b <= B_SKIP; b++) {
        if (!has_button(b))
            continue;
        RECT r = main_button(b);
        BOOL hot = w.hover == b;
        if (b == B_MAIN) {
            fill(dc, r, hot ? UI_ACCENT2 : UI_ACCENT, px(10));
            text(dc, button, RGB(255, 255, 255), button_label(b), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else if (b == B_SECOND) {
            fill(dc, r, hot ? UI_BUTTON2 : UI_BUTTON, px(10));
            text(dc, button, UI_TEXT, button_label(b), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            text(dc, small, hot ? UI_TEXT : UI_MUTED, button_label(b), r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

/* ================= «Классика»: диалог Windows 95 ================= */

#define C_FACE   UI95_FACE
#define C_LIGHT  UI95_LIGHT
#define C_NAVY   UI95_NAVY
#define C_TEXT   UI95_DARK

enum { C_W = 420, C_H = 290, C_TITLE = 20 };

static void bevel(HDC dc, RECT r, BOOL raised) { ui_bevel(dc, r, raised, px(1)); }

static RECT classic_button(int which)
{
    int y = px(C_H - 36), h = px(23);
    RECT r = { 0, y, 0, y + h };
    switch (which) {
    case B_MAIN:   r.left = px(C_W - 12 - 90 - 8 - 90); r.right = px(C_W - 12 - 90 - 8); break;
    case B_SECOND: r.left = px(C_W - 12 - 90); r.right = px(C_W - 12); break;
    case B_SKIP:   r.left = px(12); r.right = px(12 + 150); break;
    case B_CLOSE:  r.left = px(C_W - 4 - 18); r.right = px(C_W - 4); r.top = px(5); r.bottom = px(5 + 14); break;
    default:       SetRectEmpty(&r); break;
    }
    if (w.state == S_FAILED && which == B_MAIN) {    /* одна кнопка «Закрыть» — справа */
        r.left = px(C_W - 12 - 90);
        r.right = px(C_W - 12);
    }
    return r;
}

static void classic_fonts(void)
{
    w.font[0] = make(11, FW_BOLD, L"Tahoma", NONANTIALIASED_QUALITY);
    w.font[1] = make(11, FW_NORMAL, L"Tahoma", NONANTIALIASED_QUALITY);
}

static void classic_paint(HDC dc)
{
    HFONT bold = w.font[0], body = w.font[1];
    RECT all = { 0, 0, px(C_W), px(C_H) };
    fill(dc, all, C_FACE, 0);
    bevel(dc, all, TRUE);

    RECT title = { px(3), px(3), px(C_W - 3), px(3 + C_TITLE) };
    fill(dc, title, C_NAVY, 0);
    RECT tt = { title.left + px(6), title.top, title.right, title.bottom };
    text(dc, bold, C_LIGHT, TR(L"Обновление Полки"), tt, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    if (w.state != S_WORK) {
        RECT x = classic_button(B_CLOSE);
        fill(dc, x, C_FACE, 0);
        bevel(dc, x, TRUE);
        text(dc, bold, C_TEXT, L"×", x, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    /* Значок слева: синий квадрат с белой стрелкой вниз (или «!» при ошибке).
       Стрелку рисуем сами — в Tahoma её может не быть. */
    RECT icon = { px(16), px(36), px(16 + 32), px(36 + 32) };
    fill(dc, icon, w.state == S_FAILED ? RGB(192, 0, 0) : C_NAVY, 0);
    bevel(dc, icon, TRUE);
    if (w.state == S_FAILED) {
        text(dc, bold, C_LIGHT, L"!", icon, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        int cx = (icon.left + icon.right) / 2, top = icon.top + px(7);
        RECT stem = { cx - px(3), top, cx + px(3), top + px(10) };
        fill(dc, stem, C_LIGHT, 0);
        POINT head[3] = { { cx - px(8), top + px(10) }, { cx + px(8), top + px(10) }, { cx, top + px(18) } };
        HBRUSH white = CreateSolidBrush(C_LIGHT);
        HGDIOBJ ob = SelectObject(dc, white), op = SelectObject(dc, GetStockObject(NULL_PEN));
        Polygon(dc, head, 3);
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(white);
    }

    RECT head = { px(60), px(36), px(C_W - 12), px(52) };
    text(dc, bold, C_TEXT, title_text(), head, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    wchar_t versions[96];
    StringCchPrintfW(versions, 96, TR(L"Сейчас у тебя %s, новая — %s"), POLKA_VERSION, w.info.version);
    RECT ver = { px(60), px(52), px(C_W - 12), px(68) };
    text(dc, body, C_TEXT, versions, ver, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (w.state == S_ASK) {
        RECT label = { px(12), px(78), px(C_W - 12), px(92) };
        text(dc, body, C_TEXT, TR(L"Что нового:"), label, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
    RECT box = { px(12), px(w.state == S_ASK ? 94 : 80), px(C_W - 12), px(C_H - 46) };
    if (w.state == S_WORK) {
        wchar_t line[64];
        work_text(line, 64);
        RECT l = { box.left, box.top + px(14), box.right, box.top + px(30) };
        text(dc, body, C_TEXT, line, l, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        /* Полоска как в Windows 95: синие кирпичики в утопленной рамке. */
        RECT bar = { box.left, box.top + px(38), box.right, box.top + px(58) };
        fill(dc, bar, C_FACE, 0);
        bevel(dc, bar, FALSE);
        int inner = bar.right - bar.left - px(4), brick = px(10), gap = px(2);
        int filled = inner * w.percent / 100;
        for (int x = 0; x + brick <= filled; x += brick + gap) {
            RECT b = { bar.left + px(2) + x, bar.top + px(3), bar.left + px(2) + x + brick, bar.bottom - px(3) };
            fill(dc, b, C_NAVY, 0);
        }
    } else {
        fill(dc, box, C_LIGHT, 0);
        bevel(dc, box, FALSE);
        RECT in = box;
        InflateRect(&in, -px(6), -px(4));
        text(dc, body, w.state == S_FAILED ? RGB(128, 0, 0) : C_TEXT, body_text(), in,
             DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    }

    for (int b = B_MAIN; b <= B_SKIP; b++) {
        if (!has_button(b))
            continue;
        ui_button95(dc, body, classic_button(b), button_label(b), w.hover == b, b == B_MAIN, px(1));
    }
}

/* ================= DOS: окно из клеток 8x16, как в Norton Commander ================= */

enum { D_COLS = 52, D_ROWS = 16, D_BUTTONS_ROW = 13 };
enum { BLACK = UI_VGA_BLACK, BLUE = UI_VGA_BLUE, CYAN = UI_VGA_CYAN, RED = UI_VGA_RED,
       LGREEN = UI_VGA_LGREEN, BCYAN = UI_VGA_BCYAN, YELLOW = UI_VGA_YELLOW, WHITE = UI_VGA_WHITE };

#define put ui_cells_put

static void dos_label(int which, wchar_t *out, size_t cap)
{
    StringCchPrintfW(out, cap, L"[ %s ]", which == B_SKIP ? TR(L"Пропустить") : button_label(which));
}

/* Где кнопка в клетках: «[ Обновить ]  [ Позже ]      [ Пропустить ]». */
static void dos_span(int which, int *col, int *len)
{
    wchar_t label[40];
    *col = *len = 0;
    if (!has_button(which) || which == B_CLOSE)
        return;
    dos_label(which, label, 40);
    *len = lstrlenW(label);
    if (which == B_MAIN) {
        *col = 3;
    } else if (which == B_SECOND) {
        int main_col, main_len;
        dos_span(B_MAIN, &main_col, &main_len);
        *col = main_col + main_len + 2;
    } else {
        *col = D_COLS - 3 - *len;
    }
}

static RECT dos_button(int which)
{
    int col, len, cw = VGA_W * w.scale, ch = VGA_H * w.scale;
    dos_span(which, &col, &len);
    RECT r = { col * cw, D_BUTTONS_ROW * ch, (col + len) * cw, (D_BUTTONS_ROW + 1) * ch };
    if (!len)
        SetRectEmpty(&r);
    return r;
}

static void dos_build(UiCells *c)
{
    int inner = D_COLS - 2;
    ui_cells_clear(c, D_COLS, D_ROWS, BCYAN, BLUE);
    ui_cells_frame(c, 0, 0, D_ROWS - 1, D_COLS - 1, BCYAN, BLUE);
    ui_cells_hline(c, D_BUTTONS_ROW - 1, 0, D_COLS - 1, BCYAN, BLUE);

    wchar_t title[64];
    StringCchPrintfW(title, 64, L" %s ", title_text());
    put(c, 0, (D_COLS - lstrlenW(title)) / 2, title, -1, BLACK, w.state == S_FAILED ? RED : CYAN);

    wchar_t versions[96];
    versions_text(versions, 96);
    put(c, 2, 3, versions, -1, YELLOW, BLUE);

    if (w.state == S_WORK) {
        wchar_t line[64];
        work_text(line, 64);
        put(c, 5, 3, line, -1, WHITE, BLUE);
        int bar = inner - 4, filled = bar * w.percent / 100;   /* полоска из █ и ░, как у установщиков DOS */
        for (int i = 0; i < bar; i++)
            put(c, 7, 3 + i, i < filled ? L"█" : L"░", 1, i < filled ? YELLOW : BCYAN, BLUE);
    } else {
        if (w.state == S_ASK)
            put(c, 4, 3, TR(L"Что нового:"), -1, WHITE, BLUE);
        ui_cells_wrap(c, w.state == S_ASK ? 5 : 4, 3, inner - 4, 6, body_text(), w.state == S_FAILED ? YELLOW : LGREEN, BLUE);
    }

    for (int b = B_MAIN; b <= B_SKIP; b++) {
        int col, len;
        dos_span(b, &col, &len);
        if (!len)
            continue;
        wchar_t label[40];
        dos_label(b, label, 40);
        BOOL hot = w.hover == b || (w.hover == B_NONE && b == B_MAIN);
        put(c, D_BUTTONS_ROW, col, label, -1, hot ? BLACK : WHITE, hot ? CYAN : BLUE);
    }
    if (w.state != S_WORK)
        put(c, D_ROWS - 1, 3, TR(L" Enter — да · Esc — позже "), -1, BCYAN, BLUE);
}

static void dos_paint(HDC dc)
{
    static UiCells cells;
    dos_build(&cells);
    ui_cells_paint(dc, &cells, w.scale);
}

/* ================= Выбор вида ================= */

static RECT button_rect(int which)
{
    switch (w.style) {
    case UW_STYLE_CLASSIC: return classic_button(which);
    case UW_STYLE_DOS:     return dos_button(which);
    default:               return main_button(which);
    }
}

static void paint(HDC dc)
{
    switch (w.style) {
    case UW_STYLE_CLASSIC: classic_paint(dc); break;
    case UW_STYLE_DOS:     dos_paint(dc); break;
    default:               main_paint(dc); break;
    }
}

static SIZE window_size(void)
{
    SIZE s;
    switch (w.style) {
    case UW_STYLE_CLASSIC: s.cx = px(C_W); s.cy = px(C_H); break;
    case UW_STYLE_DOS:     s.cx = D_COLS * VGA_W * w.scale; s.cy = D_ROWS * VGA_H * w.scale; break;
    default:               s.cx = px(M_W); s.cy = px(M_H); break;
    }
    return s;
}

static void free_fonts(void)
{
    for (int i = 0; i < 4; i++) {
        if (w.font[i])
            DeleteObject(w.font[i]);
        w.font[i] = NULL;
    }
}

/* Перейти на вид: шрифты, размер окна, углы. Окно — по центру экрана. */
static void apply_style(int style)
{
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    w.style = style;
    free_fonts();
    if (style == UW_STYLE_CLASSIC) {
        classic_fonts();
    } else if (style == UW_STYLE_DOS) {
        w.scale = ui_dos_scale();
    } else {
        main_fonts();
    }
    if (!w.hwnd)
        return;
    DWORD corners = style == UW_STYLE_MAIN ? 2 /* скруглить */ : 1 /* прямые, как в 95 и DOS */;
    sys_dwm_set_attribute(w.hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corners, sizeof corners);
    SIZE s = window_size();
    SetWindowPos(w.hwnd, NULL, (work.left + work.right - s.cx) / 2, (work.top + work.bottom - s.cy) / 2,
                 s.cx, s.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(w.hwnd, NULL, FALSE);
}

static int hit(POINT pt)
{
    for (int b = B_MAIN; b <= B_CLOSE; b++) {
        RECT r = button_rect(b);
        if (has_button(b) && !IsRectEmpty(&r) && PtInRect(&r, pt))
            return b;
    }
    return B_NONE;
}

/* ================= Окно ================= */

static void press(int which)
{
    int action = 0;
    if (which == B_CLOSE)
        which = w.state == S_FAILED ? B_MAIN : B_SECOND;
    if (w.state == S_ASK)
        action = which == B_MAIN ? UW_UPDATE : which == B_SKIP ? UW_SKIP : UW_LATER;
    else if (w.state == S_DONE)
        action = which == B_MAIN ? UW_RESTART : UW_LATER;
    else if (w.state == S_FAILED)
        action = UW_LATER;
    if (!action)
        return;
    if (action == UW_UPDATE) {
        w.state = S_WORK;
        w.percent = 0;
        InvalidateRect(w.hwnd, NULL, FALSE);
    } else if (action != UW_RESTART) {
        update_window_close();
    }
    PostMessageW(w.owner, w.msg, (WPARAM)action, 0);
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
    case WM_NCHITTEST: {                                  /* окно таскается за любое пустое место */
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        ScreenToClient(hwnd, &pt);
        return hit(pt) ? HTCLIENT : HTCAPTION;
    }
    case WM_MOUSEMOVE: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int h = hit(pt);
        if (h != w.hover) {
            w.hover = h;
            InvalidateRect(hwnd, NULL, FALSE);
            TRACKMOUSEEVENT tme = { .cbSize = sizeof tme, .dwFlags = TME_LEAVE, .hwndTrack = hwnd };
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        w.hover = B_NONE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && w.style == UW_STYLE_MAIN) {
            SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONUP: {
        POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
        int h = hit(pt);
        if (h)
            press(h);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp == VK_RETURN && has_button(B_MAIN))
            press(B_MAIN);
        else if (wp == VK_ESCAPE && w.state != S_WORK)
            press(B_CLOSE);
        return 0;
    case WM_CLOSE:
        if (w.state != S_WORK)
            press(B_CLOSE);
        return 0;
    case WM_DESTROY:
        w.hwnd = NULL;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, m, wp, lp);
}

/* Под этим названием окно видно в панели задач. */
static const wchar_t *window_title(void) { return TR(L"Полка — обновление"); }

void update_window_show(HINSTANCE inst, HWND owner, UINT msg, const UpdateInfo *info, int dpi, int style,
                        BOOL activate)
{
    ui_register_class(inst, L"Polka.Update", proc);
    w.owner = owner;
    w.msg = msg;
    w.info = *info;
    w.state = S_ASK;
    w.hover = B_NONE;
    w.dpi = dpi ? dpi : 96;
    if (!w.hwnd) {
        w.hwnd = CreateWindowExW(WS_EX_TOPMOST, L"Polka.Update", window_title(), WS_POPUP,
                                 0, 0, 100, 100, NULL, NULL, inst, NULL);
        if (!w.hwnd)
            return;
        BOOL dark = TRUE;
        sys_dwm_set_attribute(w.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    }
    apply_style(style);
    if (activate) {
        ShowWindow(w.hwnd, SW_SHOW);
        SetForegroundWindow(w.hwnd);
    } else {
        ShowWindow(w.hwnd, SW_SHOWNOACTIVATE);
    }
}

void update_window_set_style(int style)
{
    if (w.hwnd && style != w.style)
        apply_style(style);
}

void update_window_refresh(void)
{
    if (!w.hwnd)
        return;
    SetWindowTextW(w.hwnd, window_title());
    InvalidateRect(w.hwnd, NULL, FALSE);
}

void update_window_progress(int percent)
{
    if (!w.hwnd)
        return;
    w.state = S_WORK;
    w.percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    InvalidateRect(w.hwnd, NULL, FALSE);
}

void update_window_finished(BOOL ok, const wchar_t *error)
{
    if (!w.hwnd)
        return;
    w.state = ok ? S_DONE : S_FAILED;
    StringCchCopyW(w.error, ARRAYSIZE(w.error), error ? error : TR(L"Что-то пошло не так."));
    w.hover = B_NONE;
    InvalidateRect(w.hwnd, NULL, FALSE);
    SetForegroundWindow(w.hwnd);
}

void update_window_close(void)
{
    if (w.hwnd)
        DestroyWindow(w.hwnd);
    free_fonts();
}

BOOL update_window_open(void) { return w.hwnd != NULL; }
