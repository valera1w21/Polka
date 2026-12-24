#include <windows.h>
#include <strsafe.h>
#include <commctrl.h>
#include "view.h"
#include "picture.h"
#include "smooth.h"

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

void stat_text(int percent, wchar_t *out, size_t cap)
{
    if (percent < 0)
        StringCchCopyW(out, cap, L"—");
    else
        StringCchPrintfW(out, cap, L"%d%%", percent);
}

COLORREF load_color(int percent)
{
    return percent >= 85 ? RGB(214, 100, 90) : percent >= 60 ? RGB(208, 138, 69) : RGB(70, 170, 150);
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

/* Скруглённые плашки основного вида — со сглаженными краями (GDI+), без «лесенки». */
void fill_round(HDC dc, const RECT *r, COLORREF color, int radius)
{
    smooth_round_rect(dc, r, color, radius);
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

/* Чёткий значок программы нужного размера: берём самый крупный (256 точек) из
   системного списка и уменьшаем хорошим фильтром. Готовые запоминаем.
   NULL — у программы нет крупного значка, тогда рисуем обычный. */
#define BIG_ICONS_MAX 512
static struct { int index, size; HBITMAP bmp; BOOL tried; } g_big[BIG_ICONS_MAX];
static int g_big_next;

static HBITMAP big_icon(const View *v, int index, int size, BOOL *later)
{
    if (!v->icons256 || index < 0)
        return NULL;
    for (int i = 0; i < BIG_ICONS_MAX; i++)
        if (g_big[i].tried && g_big[i].index == index && g_big[i].size == size)
            return g_big[i].bmp;
    if (!picture_can_prepare()) {            /* на эту перерисовку время вышло — сделаем в следующую */
        *later = TRUE;
        return NULL;
    }
    HICON icon = ImageList_GetIcon(v->icons256, index, ILD_TRANSPARENT);
    /* Внутри должно быть нарисовано хотя бы size точек — иначе это растянутая мелочь. */
    HBITMAP bmp = icon ? picture_from_icon(icon, size, size) : NULL;
    if (icon)
        DestroyIcon(icon);
    if (g_big[g_big_next].bmp)
        DeleteObject(g_big[g_big_next].bmp);
    g_big[g_big_next].index = index;
    g_big[g_big_next].size = size;
    g_big[g_big_next].bmp = bmp;
    g_big[g_big_next].tried = TRUE;
    g_big_next = (g_big_next + 1) % BIG_ICONS_MAX;
    return bmp;
}

/* Системный значок: крупный и чёткий, если есть, иначе из списка нужного размера. */
static void draw_system_icon(const View *v, HDC dc, int index, int x, int y, int size)
{
    BOOL later = FALSE;
    HBITMAP big = size >= 32 ? big_icon(v, index, size, &later) : NULL;
    if (big) {
        picture_draw(dc, big, x, y, size, size);
        return;
    }
    /* Чёткого нет (или он ещё не готов — тогда берём 32 на 32: он точно уже в памяти). */
    int native = size >= 48 && !later ? 48 : size >= 32 ? 32 : 16;
    HIMAGELIST list = native == 48 ? v->icons48 : native == 32 ? v->icons32 : v->icons16;
    if (list && index >= 0)
        ImageList_Draw(list, index, dc, x + (size - native) / 2, y + (size - native) / 2, ILD_TRANSPARENT);
}

void draw_item_icon(const View *v, HDC dc, const Item *item, int x, int y, int size)
{
    if (item->picture) {
        picture_draw(dc, item->picture, x, y, size, size);
        return;
    }
    draw_system_icon(v, dc, item->icon, x, y, size);
}

void draw_row_icon(const View *v, HDC dc, const Row *row, int x, int y, int size)
{
    if (row->picture) {
        picture_draw(dc, row->picture, x, y, size, size);
        return;
    }
    if (row->icon >= 0) {
        draw_system_icon(v, dc, row->icon, x, y, size);
        return;
    }
    /* Калькулятор и «искать везде» — свои простые значки: кружок со знаком. */
    RECT r = { x + size / 8, y + size / 8, x + size - size / 8, y + size - size / 8 };
    smooth_ellipse(dc, &r, row->kind == ROW_CALC ? RGB(70, 170, 150) : RGB(110, 116, 132));
    HFONT f = make_font(size * 5 / 8, FW_BOLD, L"Segoe UI", CLEARTYPE_QUALITY);
    text_out(dc, f, RGB(255, 255, 255), row->kind == ROW_CALC ? L"=" : L"…", &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DeleteObject(f);
}
