/* Картинка из файла (jpg, png...) в готовый для рисования HBITMAP.
   Через WIC — встроенный в Windows декодер картинок. */
#pragma once
#include <windows.h>

/* Квадрат size x size, 32 бита с прозрачностью (premultiplied) — для AlphaBlend.
   crop_square: из вытянутой картинки (обложка, шапка) сначала вырезать квадрат
   из середины, чтобы не сплющить. NULL, если файла нет или он не картинка.
   Нужен CoInitialize в этом потоке. */
HBITMAP picture_load(const wchar_t *path, int size, BOOL crop_square);

/* То же, но только если картинка в файле не меньше min_side точек по меньшей
   стороне: маленькую растягивать — получится мыло. Иначе NULL. */
HBITMAP picture_load_sharp(const wchar_t *path, int size, BOOL crop_square, int min_side);

/* Рисует такую картинку в прямоугольник (x, y, w, h). Если размер другой —
   уменьшает хорошим фильтром (WIC, Fant) и запоминает уменьшенную копию,
   чтобы картинки в любом виде были чёткими, а не «лесенкой». */
void picture_draw(HDC dc, HBITMAP bmp, int x, int y, int w, int h);
