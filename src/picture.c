#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdlib.h>
#include "picture.h"
#include "sysdll.h"

static HBITMAP load(const wchar_t *path, int size, BOOL crop_square, int min_side);

HBITMAP picture_load(const wchar_t *path, int size, BOOL crop_square)
{
    return load(path, size, crop_square, 0);
}

HBITMAP picture_load_sharp(const wchar_t *path, int size, BOOL crop_square, int min_side)
{
    return load(path, size, crop_square, min_side);
}

/* Готовый источник WIC → квадратный DIB size x size (premultiplied BGRA). */
static HBITMAP to_dib(IWICImagingFactory *factory, IWICBitmapSource *source, int size)
{
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *converter = NULL;
    HBITMAP bmp = NULL;
    void *bits = NULL;

    if (FAILED(IWICImagingFactory_CreateBitmapScaler(factory, &scaler)) ||
        FAILED(IWICBitmapScaler_Initialize(scaler, source, (UINT)size, (UINT)size,
                                           WICBitmapInterpolationModeFant)) ||
        FAILED(IWICImagingFactory_CreateFormatConverter(factory, &converter)) ||
        FAILED(IWICFormatConverter_Initialize(converter, (IWICBitmapSource *)scaler,
                                              &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                              NULL, 0.0, WICBitmapPaletteTypeCustom)))
        goto done;

    BITMAPINFO bi = { 0 };
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;      /* сверху вниз, как отдаёт WIC */
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    bmp = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (bmp && FAILED(IWICFormatConverter_CopyPixels(converter, NULL, (UINT)size * 4,
                                                     (UINT)(size * size * 4), bits))) {
        DeleteObject(bmp);
        bmp = NULL;
    }
done:
    if (converter) IWICFormatConverter_Release(converter);
    if (scaler) IWICBitmapScaler_Release(scaler);
    return bmp;
}

static HBITMAP load(const wchar_t *path, int size, BOOL crop_square, int min_side)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapClipper *clipper = NULL;
    HBITMAP bmp = NULL;

    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IWICImagingFactory, (void **)&factory)))
        return NULL;
    if (FAILED(IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ,
                                                           WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)))
        goto done;

    IWICBitmapSource *source = (IWICBitmapSource *)frame;
    UINT w = 0, h = 0;
    if (FAILED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) || !w || !h)
        goto done;
    if (min_side > 0 && (int)(w < h ? w : h) < min_side)
        goto done;                                   /* слишком маленькая — будет мыло */
    if (crop_square && w != h) {
        UINT side = w < h ? w : h;
        WICRect middle = { (INT)((w - side) / 2), (INT)((h - side) / 2), (INT)side, (INT)side };
        if (SUCCEEDED(IWICImagingFactory_CreateBitmapClipper(factory, &clipper)) &&
            SUCCEEDED(IWICBitmapClipper_Initialize(clipper, source, &middle)))
            source = (IWICBitmapSource *)clipper;
    }
    bmp = to_dib(factory, source, size);

done:
    if (clipper) IWICBitmapClipper_Release(clipper);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    IWICImagingFactory_Release(factory);
    return bmp;
}

HBITMAP picture_from_icon(HICON icon, int size, int min_side)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmap *source = NULL;
    IWICBitmapClipper *clipper = NULL;
    HBITMAP bmp = NULL;
    if (!icon || FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                         &IID_IWICImagingFactory, (void **)&factory)))
        return NULL;
    if (FAILED(IWICImagingFactory_CreateBitmapFromHICON(factory, icon, &source)))
        goto done;

    /* Где на холсте что-то нарисовано (непрозрачные точки)? */
    UINT w = 0, h = 0;
    IWICBitmap_GetSize(source, &w, &h);
    if (!w || !h || w > 512 || h > 512)
        goto done;
    BYTE *pixels = malloc((size_t)w * h * 4);
    if (!pixels)
        goto done;
    int left = (int)w, top = (int)h, right = -1, bottom = -1;
    if (SUCCEEDED(IWICBitmap_CopyPixels(source, NULL, w * 4, w * h * 4, pixels)))
        for (UINT y = 0; y < h; y++)
            for (UINT x = 0; x < w; x++)
                if (pixels[(y * w + x) * 4 + 3] > 16) {
                    if ((int)x < left) left = (int)x;
                    if ((int)x > right) right = (int)x;
                    if ((int)y < top) top = (int)y;
                    if ((int)y > bottom) bottom = (int)y;
                }
    free(pixels);
    int content = right < 0 ? 0 : (right - left > bottom - top ? right - left : bottom - top) + 1;
    if (content < min_side)
        goto done;                                    /* маленький значок в углу — не наш случай */

    /* Маленький значок посреди пустоты обрезаем по рисунку (квадратом), чтобы
       он не получился крошечным; большой (почти во весь холст) берём целиком. */
    IWICBitmapSource *from = (IWICBitmapSource *)source;
    if (content < (int)w * 3 / 4) {
        int cx = (left + right) / 2, cy = (top + bottom) / 2, half = content / 2 + 2;
        WICRect box = { cx - half, cy - half, half * 2, half * 2 };
        if (box.X < 0) box.X = 0;
        if (box.Y < 0) box.Y = 0;
        if (box.X + box.Width > (int)w) box.Width = (int)w - box.X;
        if (box.Y + box.Height > (int)h) box.Height = (int)h - box.Y;
        if (SUCCEEDED(IWICImagingFactory_CreateBitmapClipper(factory, &clipper)) &&
            SUCCEEDED(IWICBitmapClipper_Initialize(clipper, from, &box)))
            from = (IWICBitmapSource *)clipper;
    }
    bmp = to_dib(factory, from, size);

done:
    if (clipper) IWICBitmapClipper_Release(clipper);
    if (source) IWICBitmap_Release(source);
    IWICImagingFactory_Release(factory);
    return bmp;
}

/* Уменьшенные копии для рисования: (картинка, размер) → готовый DIB. */
#define SCALED_MAX 512
static struct { HBITMAP from; int size; HBITMAP bmp; } g_scaled[SCALED_MAX];   /* bmp NULL при from != NULL — не вышло */
static int g_scaled_next;

/* ---------- Время на подготовку за одну перерисовку ---------- */

static BOOL     g_frame;            /* идёт перерисовка с ограничением; иначе готовим сколько нужно */
static LONGLONG g_frame_budget;     /* сколько можно готовить (в делениях счётчика) */
static LONGLONG g_frame_deadline;   /* до какого показания счётчика; 0 — в этой перерисовке ещё не готовили */
static BOOL     g_frame_postponed;

void picture_frame_begin(DWORD budget_ms)
{
    LARGE_INTEGER per_second;
    QueryPerformanceFrequency(&per_second);
    g_frame = TRUE;
    g_frame_budget = per_second.QuadPart * budget_ms / 1000;
    g_frame_deadline = 0;
    g_frame_postponed = FALSE;
}

BOOL picture_can_prepare(void)
{
    LARGE_INTEGER now;
    if (!g_frame)
        return TRUE;
    QueryPerformanceCounter(&now);
    if (!g_frame_deadline) {
        /* Первую новую картинку готовим всегда, с неё и идёт отсчёт: так каждая
           перерисовка хоть что-то доделывает, и повторы обязательно закончатся. */
        g_frame_deadline = now.QuadPart + g_frame_budget;
        return TRUE;
    }
    if (now.QuadPart < g_frame_deadline)
        return TRUE;
    g_frame_postponed = TRUE;
    return FALSE;
}

BOOL picture_frame_end(void)
{
    g_frame = FALSE;
    return g_frame_postponed;
}

static HBITMAP scaled(HBITMAP from, int size)
{
    for (int i = 0; i < SCALED_MAX; i++)
        if (g_scaled[i].from == from && g_scaled[i].size == size)
            return g_scaled[i].bmp;           /* и неудачу помним — второй раз не пробуем */
    if (!picture_can_prepare())
        return NULL;                         /* пока нарисуется быстрым способом, чёткая — в следующий раз */

    IWICImagingFactory *factory = NULL;
    IWICBitmap *source = NULL;
    HBITMAP bmp = NULL;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                   &IID_IWICImagingFactory, (void **)&factory)) &&
        SUCCEEDED(IWICImagingFactory_CreateBitmapFromHBITMAP(factory, from, NULL,
                                                            WICBitmapUsePremultipliedAlpha, &source)))
        bmp = to_dib(factory, (IWICBitmapSource *)source, size);
    if (source) IWICBitmap_Release(source);
    if (factory) IWICImagingFactory_Release(factory);

    /* Место по кругу: старая копия удаляется. */
    if (g_scaled[g_scaled_next].bmp)
        DeleteObject(g_scaled[g_scaled_next].bmp);
    g_scaled[g_scaled_next].from = from;
    g_scaled[g_scaled_next].size = size;
    g_scaled[g_scaled_next].bmp = bmp;
    g_scaled_next = (g_scaled_next + 1) % SCALED_MAX;
    return bmp;
}

void picture_draw(HDC dc, HBITMAP bmp, int x, int y, int w, int h)
{
    BITMAP info;
    if (!bmp || !GetObjectW(bmp, sizeof info, &info))
        return;
    if (w == h && w != info.bmWidth) {               /* нужен другой размер — берём чёткую копию */
        HBITMAP small = scaled(bmp, w);
        if (small && GetObjectW(small, sizeof info, &info))
            bmp = small;
    }
    HDC mem = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(mem, bmp);
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    SetStretchBltMode(dc, HALFTONE);
    sys_alpha_blend(dc, x, y, w, h, mem, 0, 0, info.bmWidth, info.bmHeight, blend);
    SelectObject(mem, old);
    DeleteDC(mem);
}
