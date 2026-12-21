#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include "picture.h"

HBITMAP picture_load(const wchar_t *path, int size, BOOL crop_square)
{
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapClipper *clipper = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *converter = NULL;
    HBITMAP bmp = NULL;
    void *bits = NULL;

    if (FAILED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IWICImagingFactory, (void **)&factory)))
        return NULL;
    if (FAILED(IWICImagingFactory_CreateDecoderFromFilename(factory, path, NULL, GENERIC_READ,
                                                           WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)))
        goto done;

    IWICBitmapSource *source = (IWICBitmapSource *)frame;
    UINT w = 0, h = 0;
    if (crop_square && SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) && w && h && w != h) {
        UINT side = w < h ? w : h;
        WICRect middle = { (INT)((w - side) / 2), (INT)((h - side) / 2), (INT)side, (INT)side };
        if (SUCCEEDED(IWICImagingFactory_CreateBitmapClipper(factory, &clipper)) &&
            SUCCEEDED(IWICBitmapClipper_Initialize(clipper, source, &middle)))
            source = (IWICBitmapSource *)clipper;
    }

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
    if (clipper) IWICBitmapClipper_Release(clipper);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (decoder) IWICBitmapDecoder_Release(decoder);
    IWICImagingFactory_Release(factory);
    return bmp;
}

void picture_draw(HDC dc, HBITMAP bmp, int x, int y, int w, int h)
{
    BITMAP info;
    if (!bmp || !GetObjectW(bmp, sizeof info, &info))
        return;
    HDC mem = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(mem, bmp);
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    SetStretchBltMode(dc, HALFTONE);
    AlphaBlend(dc, x, y, w, h, mem, 0, 0, info.bmWidth, info.bmHeight, blend);
    SelectObject(mem, old);
    DeleteDC(mem);
}
