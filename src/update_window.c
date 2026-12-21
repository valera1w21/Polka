#include <windows.h>
#include <dwmapi.h>
#include <strsafe.h>
#include "update_window.h"
#include "version.h"

/* Цвета — как у основного вида полки. */
#define C_BG      RGB(23, 24, 29)
#define C_PANEL   RGB(31, 33, 40)
#define C_TEXT    RGB(230, 231, 236)
#define C_MUTED   RGB(141, 146, 160)
#define C_ACCENT  RGB(74, 136, 232)
#define C_ACCENT2 RGB(96, 156, 245)
#define C_BUTTON  RGB(42, 45, 54)
#define C_BUTTON2 RGB(54, 58, 70)
#define C_GOOD    RGB(110, 200, 140)
#define C_BAD     RGB(232, 110, 100)

enum { W = 460, H = 330 };
enum { S_ASK, S_WORK, S_DONE, S_FAILED };
enum { B_NONE, B_MAIN, B_SECOND, B_SKIP };

static struct {
    HWND       hwnd, owner;
    UINT       msg;
    UpdateInfo info;
    int        dpi, state, percent, hover;
    wchar_t    error[256];
    HFONT      title, text, small, button;
} w;

static int px(int v) { return MulDiv(v, w.dpi, 96); }

static HFONT font(int size, int weight)
{
    return CreateFontW(-px(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
}

static void fill(HDC dc, RECT r, COLORREF c, int radius)
{
    HBRUSH b = CreateSolidBrush(c);
    HGDIOBJ ob = SelectObject(dc, b), op = SelectObject(dc, GetStockObject(NULL_PEN));
    if (radius)
        RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, radius, radius);
    else
        FillRect(dc, &r, b);
    SelectObject(dc, op);
    SelectObject(dc, ob);
    DeleteObject(b);
}

static void text(HDC dc, HFONT f, COLORREF c, const wchar_t *s, RECT r, UINT flags)
{
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, flags | DT_NOPREFIX);
}

/* ---- Где что лежит ---- */

static RECT button_rect(int which)
{
    int y = px(H - 62), h = px(38);
    if (which == B_MAIN)   { RECT r = { px(W - 24 - 150), y, px(W - 24), y + h }; return r; }
    if (which == B_SECOND) { RECT r = { px(W - 24 - 150 - 12 - 110), y, px(W - 24 - 150 - 12), y + h }; return r; }
    RECT r = { px(24), y, px(24 + 170), y + h };
    return r;
}

static BOOL has_button(int which)
{
    switch (w.state) {
    case S_ASK:    return TRUE;
    case S_WORK:   return FALSE;
    case S_DONE:   return which != B_SKIP;
    default:       return which == B_MAIN;
    }
}

static const wchar_t *button_label(int which)
{
    if (which == B_SKIP)
        return L"Пропустить эту версию";
    if (w.state == S_ASK)
        return which == B_MAIN ? L"Обновить" : L"Позже";
    if (w.state == S_DONE)
        return which == B_MAIN ? L"Перезапустить" : L"Потом";
    return L"Закрыть";
}

static int hit(POINT pt)
{
    for (int b = B_MAIN; b <= B_SKIP; b++) {
        RECT r = button_rect(b);
        if (has_button(b) && PtInRect(&r, pt))
            return b;
    }
    return B_NONE;
}

/* ---- Рисование ---- */

static void paint(HDC dc)
{
    RECT all = { 0, 0, px(W), px(H) };
    fill(dc, all, C_BG, 0);

    /* Шапка: синий кружок со стрелкой вниз + заголовок + версии. */
    RECT dot = { px(24), px(24), px(24 + 44), px(24 + 44) };
    fill(dc, dot, w.state == S_FAILED ? C_BAD : w.state == S_DONE ? C_GOOD : C_ACCENT, px(44));
    text(dc, w.title, RGB(255, 255, 255), w.state == S_DONE ? L"✓" : w.state == S_FAILED ? L"!" : L"↓", dot,
         DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    const wchar_t *title = w.state == S_DONE   ? L"Обновление готово"
                         : w.state == S_FAILED ? L"Не получилось обновить"
                         : w.state == S_WORK   ? L"Обновляю Полку…"
                                               : L"Есть обновление";
    RECT t = { px(84), px(22), px(W - 24), px(50) };
    text(dc, w.title, C_TEXT, title, t, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    wchar_t versions[96];
    StringCchPrintfW(versions, 96, L"Полка %s  →  %s", POLKA_VERSION, w.info.version);
    RECT v = { px(84), px(50), px(W - 24), px(70) };
    text(dc, w.small, C_MUTED, versions, v, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

    /* Середина: что нового / ход загрузки / ошибка. */
    RECT box = { px(24), px(88), px(W - 24), px(H - 80) };
    fill(dc, box, C_PANEL, px(12));
    RECT in = box;
    InflateRect(&in, -px(14), -px(12));

    if (w.state == S_ASK) {
        RECT head = in;
        head.bottom = head.top + px(20);
        text(dc, w.small, C_MUTED, L"Что нового", head, DT_LEFT | DT_SINGLELINE);
        in.top += px(24);
        text(dc, w.text, C_TEXT, w.info.notes[0] ? w.info.notes : L"Описания нет — просто новая версия.",
             in, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_EDITCONTROL);
    } else if (w.state == S_WORK) {
        wchar_t line[64];
        StringCchPrintfW(line, 64, w.percent >= 96 ? L"Проверяю подпись…" : L"Качаю с GitHub…  %d%%", w.percent);
        RECT l = { in.left, in.top + px(18), in.right, in.top + px(40) };
        text(dc, w.text, C_TEXT, line, l, DT_LEFT | DT_SINGLELINE);
        RECT bar = { in.left, in.top + px(52), in.right, in.top + px(60) };
        fill(dc, bar, C_BUTTON, px(8));
        RECT done = bar;
        done.right = bar.left + (bar.right - bar.left) * w.percent / 100;
        if (done.right > done.left + px(8))
            fill(dc, done, C_ACCENT, px(8));
        RECT note = { in.left, in.top + px(76), in.right, in.bottom };
        text(dc, w.small, C_MUTED, L"Полка ставит только файл, подписанный твоим ключом. Чужой или испорченный — выбросит.",
             note, DT_LEFT | DT_WORDBREAK);
    } else if (w.state == S_DONE) {
        text(dc, w.text, C_TEXT, L"Подпись сошлась, новая Полка на месте.\n\n"
                                 L"Нажми «Перезапустить» — займёт секунду. Или «Потом»: обновится при следующем запуске.",
             in, DT_LEFT | DT_WORDBREAK);
    } else {
        text(dc, w.text, C_BAD, w.error, in, DT_LEFT | DT_WORDBREAK);
        RECT n = { in.left, in.bottom - px(36), in.right, in.bottom };
        text(dc, w.small, C_MUTED, L"Твоя Полка не тронута — работает как раньше.", n, DT_LEFT | DT_WORDBREAK);
    }

    /* Кнопки. */
    for (int b = B_MAIN; b <= B_SKIP; b++) {
        if (!has_button(b))
            continue;
        RECT r = button_rect(b);
        BOOL hot = w.hover == b;
        if (b == B_MAIN) {
            fill(dc, r, hot ? C_ACCENT2 : C_ACCENT, px(10));
            text(dc, w.button, RGB(255, 255, 255), button_label(b), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else if (b == B_SECOND) {
            fill(dc, r, hot ? C_BUTTON2 : C_BUTTON, px(10));
            text(dc, w.button, C_TEXT, button_label(b), r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        } else {
            text(dc, w.small, hot ? C_TEXT : C_MUTED, button_label(b), r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
    }
}

static void press(int which)
{
    int action = 0;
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
            TRACKMOUSEEVENT tme = { sizeof tme, TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        w.hover = B_NONE;
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT) {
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
            press(w.state == S_FAILED ? B_MAIN : B_SECOND);
        return 0;
    case WM_CLOSE:
        if (w.state != S_WORK)
            press(w.state == S_FAILED ? B_MAIN : B_SECOND);
        return 0;
    case WM_DESTROY:
        w.hwnd = NULL;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, m, wp, lp);
}

void update_window_show(HINSTANCE inst, HWND owner, UINT msg, const UpdateInfo *info, int dpi)
{
    static BOOL registered;
    if (!registered) {
        WNDCLASSEXW wc = { .cbSize = sizeof wc };
        wc.lpfnWndProc = proc;
        wc.hInstance = inst;
        wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        wc.lpszClassName = L"Polka.Update";
        RegisterClassExW(&wc);
        registered = TRUE;
    }
    w.owner = owner;
    w.msg = msg;
    w.info = *info;
    w.state = S_ASK;
    w.hover = B_NONE;
    if (w.hwnd) {                                         /* уже открыто — просто показать */
        InvalidateRect(w.hwnd, NULL, FALSE);
        SetForegroundWindow(w.hwnd);
        return;
    }
    w.dpi = dpi ? dpi : 96;
    if (!w.title) {
        w.title = font(20, FW_SEMIBOLD);
        w.text = font(14, FW_NORMAL);
        w.small = font(12, FW_NORMAL);
        w.button = font(14, FW_SEMIBOLD);
    }

    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int ww = px(W), wh = px(H);
    w.hwnd = CreateWindowExW(WS_EX_TOPMOST, L"Polka.Update", L"Полка — обновление", WS_POPUP,
                             (work.left + work.right - ww) / 2, (work.top + work.bottom - wh) / 2, ww, wh,
                             NULL, NULL, inst, NULL);
    if (!w.hwnd)
        return;
    DWORD round = 2;                                      /* Windows 11: скруглённые углы и тень */
    DwmSetWindowAttribute(w.hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &round, sizeof round);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(w.hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof dark);
    ShowWindow(w.hwnd, SW_SHOW);
    SetForegroundWindow(w.hwnd);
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
    StringCchCopyW(w.error, ARRAYSIZE(w.error), error ? error : L"Что-то пошло не так.");
    w.hover = B_NONE;
    InvalidateRect(w.hwnd, NULL, FALSE);
    SetForegroundWindow(w.hwnd);
}

void update_window_close(void)
{
    if (w.hwnd)
        DestroyWindow(w.hwnd);
}

BOOL update_window_open(void) { return w.hwnd != NULL; }
