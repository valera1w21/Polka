/* «Горячий угол»: полка открывается, если задержать мышь в углу экрана. */
#pragma once
#include <windows.h>

typedef enum {
    CORNER_OFF, CORNER_TOP_LEFT, CORNER_TOP_RIGHT, CORNER_BOTTOM_LEFT, CORNER_BOTTOM_RIGHT
} Corner;

/* Сколько тиков таймера (по 100 мс) мышь должна простоять в углу — по умолчанию. */
#define CORNER_DWELL_TICKS 3

/* Поменять задержку угла (в тиках по 100 мс): быстро 2, обычно 3, медленно 6. */
void corner_set_dwell(int ticks);

typedef struct {
    int  dwell;  /* сколько тиков подряд мышь в углу */
    BOOL armed;  /* FALSE — сработали и ждём, пока мышь уйдёт из угла */
} CornerState;

/* Мышь в выбранном углу монитора monitor? (зона 2x2 пикселя) */
BOOL corner_hit(Corner corner, POINT pt, const RECT *monitor);

/* Один тик. blocked — сейчас нельзя (игра на весь экран, зажата кнопка мыши).
   TRUE — пора открыть полку. Начальное состояние {0, FALSE}: если мышь уже
   стояла в углу при запуске, полка не выскочит, пока мышь не выйдет. */
BOOL corner_tick(CornerState *state, BOOL in_zone, BOOL blocked);

/* Спереди окно на весь монитор без рамки (игра, видео) или Windows в режиме
   «не беспокоить» для полноэкранного приложения. */
BOOL fullscreen_app_in_front(void);
