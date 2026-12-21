#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include "picture.h"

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

/* Уменьшенные копии для рисования: (картинка, размер) → готовый DIB. */
#define SCALED_MAX 512
static struct { HBITMAP from; int size; HBITMAP bmp; } g_scaled[SCALED_MAX];
static int g_scaled_next;

static HBITMAP scaled(HBITMAP from, int size)
{
    for (int i = 0; i < SCALED_MAX; i++)
        if (g_scaled[i].from == from && g_scaled[i].size == size && g_scaled[i].bmp)
            return g_scaled[i].bmp;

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
    if (!bmp)
        return NULL;

    /* Место по кругу: старая копия удаляется (её картинка могла смениться). */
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
    AlphaBlend(dc, x, y, w, h, mem, 0, 0, info.bmWidth, info.bmHeight, blend);
    SelectObject(mem, old);
    DeleteDC(mem);
}
