#include "smooth.h"
#include <stdlib.h>

/* Своё сглаживание, без GDI+: кусок картинки под фигурой копируется в память,
   каждый пиксель проверяется в 16 точках (4x4) — сколько из них внутри фигуры,
   такой и прозрачности цвет. Края получаются мягкими на любой Windows (и в Wine).
   Внутренности больших плашек красятся обычной заливкой — это быстро. */

#define SS 4                       /* 4x4 проверок на пиксель */

typedef BOOL (*Inside)(float x, float y, const void *shape);

static void blend(HDC dc, RECT box, COLORREF color, Inside inside, const void *shape)
{
    int w = box.right - box.left, h = box.bottom - box.top;
    if (w <= 0 || h <= 0)
        return;
    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!dib)
        return;
    HDC mem = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(mem, dib);
    BitBlt(mem, 0, 0, w, h, dc, box.left, box.top, SRCCOPY);       /* что под фигурой */
    GdiFlush();

    DWORD *px = bits;
    int cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            int hits = 0;
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++)
                    hits += inside((float)(box.left + x) + ((float)sx + 0.5f) / SS, (float)(box.top + y) + ((float)sy + 0.5f) / SS, shape);
            if (!hits)
                continue;
            DWORD p = px[y * w + x];
            int k = hits * 255 / (SS * SS);
            int r = (int)((p >> 16) & 0xFF), g = (int)((p >> 8) & 0xFF), b = (int)(p & 0xFF);
            r += (cr - r) * k / 255;
            g += (cg - g) * k / 255;
            b += (cb - b) * k / 255;
            px[y * w + x] = ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
        }

    BitBlt(dc, box.left, box.top, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
}

/* ---- Скруглённый прямоугольник ---- */

typedef struct { float left, top, right, bottom, r; } RoundShape;

static BOOL in_round(float x, float y, const void *s)
{
    const RoundShape *q = s;
    if (x < q->left || x > q->right || y < q->top || y > q->bottom)
        return FALSE;
    float cx = x < q->left + q->r ? q->left + q->r : x > q->right - q->r ? q->right - q->r : x;
    float cy = y < q->top + q->r ? q->top + q->r : y > q->bottom - q->r ? q->bottom - q->r : y;
    float dx = x - cx, dy = y - cy;
    return dx * dx + dy * dy <= q->r * q->r;
}

static void fill_plain(HDC dc, RECT r, COLORREF color)
{
    if (r.right <= r.left || r.bottom <= r.top)
        return;
    HBRUSH b = CreateSolidBrush(color);
    FillRect(dc, &r, b);
    DeleteObject(b);
}

void smooth_round_rect(HDC dc, const RECT *r, COLORREF color, int radius)
{
    int w = r->right - r->left, h = r->bottom - r->top;
    int rad = radius / 2;                               /* radius — как у RoundRect: диаметр */
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;
    if (rad <= 0) {
        fill_plain(dc, *r, color);
        return;
    }
    /* Середина — обычной заливкой (крест из двух прямоугольников), углы — со сглаживанием. */
    RECT mid = { r->left + rad, r->top, r->right - rad, r->bottom };
    RECT side = { r->left, r->top + rad, r->right, r->bottom - rad };
    fill_plain(dc, mid, color);
    fill_plain(dc, side, color);
    RoundShape q = { (float)r->left, (float)r->top, (float)r->right, (float)r->bottom, (float)rad };
    RECT corners[4] = {
        { r->left, r->top, r->left + rad, r->top + rad },
        { r->right - rad, r->top, r->right, r->top + rad },
        { r->left, r->bottom - rad, r->left + rad, r->bottom },
        { r->right - rad, r->bottom - rad, r->right, r->bottom },
    };
    for (int i = 0; i < 4; i++)
        blend(dc, corners[i], color, in_round, &q);
}

/* ---- Круг / овал ---- */

typedef struct { float cx, cy, a, b; } EllipseShape;

static BOOL in_ellipse(float x, float y, const void *s)
{
    const EllipseShape *e = s;
    float dx = (x - e->cx) / e->a, dy = (y - e->cy) / e->b;
    return dx * dx + dy * dy <= 1.0f;
}

void smooth_ellipse(HDC dc, const RECT *r, COLORREF color)
{
    EllipseShape e = { (float)(r->left + r->right) / 2.0f, (float)(r->top + r->bottom) / 2.0f,
                       (float)(r->right - r->left) / 2.0f, (float)(r->bottom - r->top) / 2.0f };
    blend(dc, *r, color, in_ellipse, &e);
}

/* ---- Линии с круглыми концами (галочка, стрелка, крестик) ---- */

typedef struct { float x, y; } Pt;
typedef struct { Pt p[4]; int count; float half; } LineShape;

static float seg_dist2(float x, float y, Pt a, Pt b)
{
    float vx = b.x - a.x, vy = b.y - a.y, wx = x - a.x, wy = y - a.y;
    float len = vx * vx + vy * vy, t = len > 0 ? (wx * vx + wy * vy) / len : 0;
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    float dx = x - (a.x + t * vx), dy = y - (a.y + t * vy);
    return dx * dx + dy * dy;
}

static BOOL in_line(float x, float y, const void *s)
{
    const LineShape *l = s;
    for (int i = 0; i + 1 < l->count; i++)
        if (seg_dist2(x, y, l->p[i], l->p[i + 1]) <= l->half * l->half)
            return TRUE;
    return FALSE;
}

/* Точки — в долях прямоугольника r (0..1). */
static void polyline(HDC dc, const RECT *r, COLORREF color, float width, const Pt *rel, int count)
{
    LineShape l = { .count = count, .half = width / 2 };
    float w = (float)(r->right - r->left), h = (float)(r->bottom - r->top);
    for (int i = 0; i < count && i < 4; i++) {
        l.p[i].x = (float)r->left + rel[i].x * w;
        l.p[i].y = (float)r->top + rel[i].y * h;
    }
    blend(dc, *r, color, in_line, &l);
}

void smooth_check(HDC dc, const RECT *r, COLORREF color, float width)
{
    static const Pt k[] = { { 0.27f, 0.52f }, { 0.43f, 0.68f }, { 0.74f, 0.35f } };
    polyline(dc, r, color, width, k, 3);
}

void smooth_arrow_down(HDC dc, const RECT *r, COLORREF color, float width)
{
    static const Pt stem[] = { { 0.5f, 0.27f }, { 0.5f, 0.72f } };
    static const Pt head[] = { { 0.32f, 0.55f }, { 0.5f, 0.72f }, { 0.68f, 0.55f } };
    polyline(dc, r, color, width, stem, 2);
    polyline(dc, r, color, width, head, 3);
}

void smooth_cross(HDC dc, const RECT *r, COLORREF color, float width)
{
    static const Pt a[] = { { 0.34f, 0.34f }, { 0.66f, 0.66f } };
    static const Pt b[] = { { 0.66f, 0.34f }, { 0.34f, 0.66f } };
    polyline(dc, r, color, width, a, 2);
    polyline(dc, r, color, width, b, 2);
}
