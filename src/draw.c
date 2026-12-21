#include <windows.h>
#include <commctrl.h>
#include "view.h"
#include "picture.h"

int px(const View *v, int value) { return MulDiv(value, v->dpi, 96); }

HFONT make_font(int pixel_height, int weight, const wchar_t *face, DWORD quality)
{
    return CreateFontW(-pixel_height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, quality, DEFAULT_PITCH, face);
}

COLORREF mix_color(COLORREF a, COLORREF b, int level)
{
    int k = level < 0 ? 0 : level > 255 ? 255 : level;
    return RGB((GetRValue(a) * (255 - k) + GetRValue(b) * k) / 255,
               (GetGValue(a) * (255 - k) + GetGValue(b) * k) / 255,
               (GetBValue(a) * (255 - k) + GetBValue(b) * k) / 255);
}

int pulse_level(const View *v, HitKind kind, int pane, int pos)
{
    const Pulse *p = &v->pulse;
    return (p->level > 0 && p->kind == kind && p->pane == pane && p->pos == pos) ? p->level : 0;
}

void fill_rect(HDC dc, const RECT *r, COLORREF color)
{
    HBRUSH brush = CreateSolidBrush(color);
    FillRect(dc, r, brush);
    DeleteObject(brush);
}

void fill_round(HDC dc, const RECT *r, COLORREF color, int radius)
{
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r->left, r->top, r->right + 1, r->bottom + 1, radius, radius);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    DeleteObject(brush);
}

void frame_rect(HDC dc, const RECT *r, COLORREF color, int width)
{
    RECT e[4] = {
        { r->left, r->top, r->right, r->top + width },
        { r->left, r->bottom - width, r->right, r->bottom },
        { r->left, r->top, r->left + width, r->bottom },
        { r->right - width, r->top, r->right, r->bottom },
    };
    for (int i = 0; i < 4; i++)
        fill_rect(dc, &e[i], color);
}

void text_out(HDC dc, HFONT font, COLORREF color, const wchar_t *text, RECT *r, UINT flags)
{
    SelectObject(dc, font);
    SetTextColor(dc, color);
    SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, text, -1, r, flags | DT_NOPREFIX);
}

void draw_item_icon(const View *v, HDC dc, const Item *item, int x, int y, int size)
{
    if (item->picture) {
        picture_draw(dc, item->picture, x, y, size, size);
        return;
    }
    HIMAGELIST list = size >= 48 ? v->icons48 : size >= 32 ? v->icons32 : v->icons16;
    if (list)
        ImageList_Draw(list, item->icon, dc, x, y, ILD_TRANSPARENT);
}

void draw_row_icon(const View *v, HDC dc, const Row *row, int x, int y, int size)
{
    if (row->picture) {
        picture_draw(dc, row->picture, x, y, size, size);
        return;
    }
    HIMAGELIST list = size >= 32 ? v->icons32 : v->icons16;
    if (row->icon >= 0 && list) {
        ImageList_Draw(list, row->icon, dc, x, y, ILD_TRANSPARENT);
        return;
    }
    /* Калькулятор и «искать везде» — свои простые значки: кружок со знаком. */
    RECT r = { x + size / 8, y + size / 8, x + size - size / 8, y + size - size / 8 };
    fill_round(dc, &r, row->kind == ROW_CALC ? RGB(70, 170, 150) : RGB(110, 116, 132), size);
    HFONT f = make_font(size * 5 / 8, FW_BOLD, L"Segoe UI", CLEARTYPE_QUALITY);
    text_out(dc, f, RGB(255, 255, 255), row->kind == ROW_CALC ? L"=" : L"…", &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(f);
}
