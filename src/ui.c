#include <strsafe.h>
#include "ui.h"
#include "vga_font.h"

HFONT ui_font(int px_height, int weight, const wchar_t *face, DWORD quality)
{
    return CreateFontW(-px_height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       CLIP_DEFAULT_PRECIS, quality, DEFAULT_PITCH, face);
}

void ui_fill(HDC dc, RECT r, COLORREF c)
{
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

void ui_text(HDC dc, HFONT f, COLORREF c, const wchar_t *s, RECT r, UINT flags)
{
    SelectObject(dc, f);
    SetTextColor(dc, c);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, s, -1, &r, flags | DT_NOPREFIX);
}

void ui_bevel(HDC dc, RECT r, BOOL raised, int t)
{
    COLORREF tl = raised ? UI95_LIGHT : UI95_SHADOW, br = raised ? UI95_DARK : UI95_LIGHT;
    RECT a = { r.left, r.top, r.right, r.top + t }, b = { r.left, r.top, r.left + t, r.bottom };
    RECT c = { r.left, r.bottom - t, r.right, r.bottom }, d = { r.right - t, r.top, r.right, r.bottom };
    ui_fill(dc, a, tl);
    ui_fill(dc, b, tl);
    ui_fill(dc, c, br);
    ui_fill(dc, d, br);
}

void ui_button95(HDC dc, HFONT f, RECT r, const wchar_t *label, BOOL pressed, BOOL is_default, int t)
{
    ui_fill(dc, r, UI95_FACE);
    ui_bevel(dc, r, !pressed, t);
    if (is_default) {                         /* кнопка по умолчанию — с чёрной рамкой */
        RECT frame = r;
        InflateRect(&frame, t, t);
        FrameRect(dc, &frame, GetStockObject(BLACK_BRUSH));
    }
    if (pressed)                              /* нажатая — надпись съезжает на точку */
        OffsetRect(&r, t, t);
    ui_text(dc, f, UI95_DARK, label, r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* ---------- DOS ---------- */

static const COLORREF kVga[16] = {
    RGB(0, 0, 0), RGB(0, 0, 170), RGB(0, 170, 0), RGB(0, 170, 170),
    RGB(170, 0, 0), RGB(170, 0, 170), RGB(170, 85, 0), RGB(170, 170, 170),
    RGB(85, 85, 85), RGB(85, 85, 255), RGB(85, 255, 85), RGB(85, 255, 255),
    RGB(255, 85, 85), RGB(255, 85, 255), RGB(255, 255, 85), RGB(255, 255, 255),
};

void ui_cells_clear(UiCells *c, int cols, int rows, int fg, int bg)
{
    c->cols = cols > UI_CELLS_MAX_COLS ? UI_CELLS_MAX_COLS : cols;
    c->rows = rows > UI_CELLS_MAX_ROWS ? UI_CELLS_MAX_ROWS : rows;
    for (int r = 0; r < c->rows; r++)
        for (int col = 0; col < c->cols; col++) {
            c->ch[r][col] = L' ';
            c->fg[r][col] = (BYTE)fg;
            c->bg[r][col] = (BYTE)bg;
        }
}

void ui_cells_put(UiCells *c, int row, int col, const wchar_t *s, int width, int fg, int bg)
{
    if (row < 0 || row >= c->rows || col < 0)
        return;
    int len = lstrlenW(s), n = width < 0 ? len : width;
    for (int i = 0; i < n && col + i < c->cols; i++) {
        wchar_t ch = i < len ? s[i] : L' ';
        c->ch[row][col + i] = (ch == L'\n' || ch == L'\r' || ch == L'\t') ? L' ' : ch;
        c->fg[row][col + i] = (BYTE)fg;
        c->bg[row][col + i] = (BYTE)bg;
    }
}

static void cell(UiCells *c, int row, int col, wchar_t ch, int fg, int bg)
{
    if (row < 0 || row >= c->rows || col < 0 || col >= c->cols)
        return;
    c->ch[row][col] = ch;
    c->fg[row][col] = (BYTE)fg;
    c->bg[row][col] = (BYTE)bg;
}

void ui_cells_frame(UiCells *c, int top, int left, int bottom, int right, int fg, int bg)
{
    for (int col = left + 1; col < right; col++) {
        cell(c, top, col, L'═', fg, bg);
        cell(c, bottom, col, L'═', fg, bg);
    }
    for (int r = top + 1; r < bottom; r++) {
        cell(c, r, left, L'║', fg, bg);
        cell(c, r, right, L'║', fg, bg);
    }
    cell(c, top, left, L'╔', fg, bg);
    cell(c, top, right, L'╗', fg, bg);
    cell(c, bottom, left, L'╚', fg, bg);
    cell(c, bottom, right, L'╝', fg, bg);
}

void ui_cells_hline(UiCells *c, int row, int left, int right, int fg, int bg)
{
    for (int col = left + 1; col < right; col++)
        cell(c, row, col, L'─', fg, bg);
    cell(c, row, left, L'╟', fg, bg);
    cell(c, row, right, L'╢', fg, bg);
}

int ui_cells_wrap(UiCells *c, int row, int col, int width, int max_rows, const wchar_t *s, int fg, int bg)
{
    int lines = 0;
    while (*s && lines < max_rows && width > 0) {
        int len = 0, cut = 0;
        while (s[len] && s[len] != L'\n' && len < width) {
            if (s[len] == L' ')
                cut = len;
            len++;
        }
        if (s[len] && s[len] != L'\n' && cut > 0)
            len = cut;
        wchar_t line[UI_CELLS_MAX_COLS + 1];
        StringCchCopyNW(line, ARRAYSIZE(line), s, (size_t)len);
        ui_cells_put(c, row + lines, col, line, width, fg, bg);
        lines++;
        s += len;
        while (*s == L' ' || *s == L'\n' || *s == L'\r')
            s++;
    }
    return lines;
}

static DWORD dib_color(COLORREF c)
{
    return ((DWORD)GetRValue(c) << 16) | ((DWORD)GetGValue(c) << 8) | GetBValue(c);
}

/* Знакогенератор: каждая клетка — 8x16 точек; потом увеличение без сглаживания. */
void ui_cells_paint(HDC dc, const UiCells *c, int scale)
{
    int pw = c->cols * VGA_W, ph = c->rows * VGA_H;
    BITMAPINFO bi = { 0 };
    void *bits = NULL;
    vga_font_load();
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = pw;
    bi.bmiHeader.biHeight = -ph;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HBITMAP screen = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!screen)
        return;
    DWORD *pixels = bits;
    for (int r = 0; r < c->rows; r++)
        for (int col = 0; col < c->cols; col++) {
            const BYTE *glyph = vga_glyph(c->ch[r][col]);
            DWORD fg = dib_color(kVga[c->fg[r][col] & 15]), bg = dib_color(kVga[c->bg[r][col] & 15]);
            for (int y = 0; y < VGA_H; y++) {
                DWORD *line = pixels + (size_t)(r * VGA_H + y) * (size_t)pw + (size_t)col * VGA_W;
                for (int x = 0; x < VGA_W; x++)
                    line[x] = (glyph[y] & (0x80 >> x)) ? fg : bg;
            }
        }
    HDC mem = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(mem, screen);
    SetStretchBltMode(dc, COLORONCOLOR);
    StretchBlt(dc, 0, 0, pw * scale, ph * scale, mem, 0, 0, pw, ph, SRCCOPY);
    SelectObject(mem, old);
    DeleteDC(mem);
    DeleteObject(screen);
}

int ui_dos_scale(void)
{
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    return (work.right - work.left >= 1300 && work.bottom - work.top >= 820) ? 2 : 1;
}
