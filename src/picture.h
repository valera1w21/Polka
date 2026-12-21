/* Картинка из файла (jpg, png...) в готовый для рисования HBITMAP.
   Через WIC — встроенный в Windows декодер картинок. */
#pragma once
#include <windows.h>

/* Квадрат size x size, 32 бита с прозрачностью (premultiplied) — для AlphaBlend.
   crop_square: из вытянутой картинки (обложка, шапка) сначала вырезать квадрат
   из середины, чтобы не сплющить. NULL, если файла нет или он не картинка.
   Нужен CoInitialize в этом потоке. */
HBITMAP picture_load(const wchar_t *path, int size, BOOL crop_square);

/* Рисует такую картинку в прямоугольник (x, y, w, h) с масштабированием. */
void picture_draw(HDC dc, HBITMAP bmp, int x, int y, int w, int h);
