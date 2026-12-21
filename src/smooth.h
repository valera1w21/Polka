/* Гладкое рисование для основного вида: круги, скругления, галочка и стрелка
   со сглаженными краями. Обычный GDI рисует их «лесенкой», поэтому края
   считаем сами (smooth.c). Классика и DOS сглаживание не берут: там
   «лесенка» — это стиль. */
#pragma once
#include <windows.h>

void smooth_round_rect(HDC dc, const RECT *r, COLORREF color, int radius);   /* radius — как у RoundRect: диаметр угла */
void smooth_ellipse(HDC dc, const RECT *r, COLORREF color);
void smooth_check(HDC dc, const RECT *r, COLORREF color, float width);       /* галочка внутри r */
void smooth_arrow_down(HDC dc, const RECT *r, COLORREF color, float width);  /* стрелка вниз внутри r */
void smooth_cross(HDC dc, const RECT *r, COLORREF color, float width);       /* крестик (ошибка) */
