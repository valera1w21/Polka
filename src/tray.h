/* Значок у часов и подсказки над ним.

   «Не беспокоить»: пока спереди игра или видео на весь экран, подсказки
   не выскакивают поверх, а ждут и всплывают, когда игру свернут или закроют
   (если это не выключено в настройках). */
#pragma once
#include <windows.h>

/* callback_msg приходит окну hwnd: LOWORD(lParam) — что сделали с значком
   (WM_LBUTTONUP, WM_RBUTTONUP…). */
void tray_init(HWND hwnd, UINT callback_msg, HICON icon);
void tray_add(const wchar_t *tip);         /* поставить значок (и заново, если Проводник перезапустился) */
void tray_set_tip(const wchar_t *tip);     /* подсказка при наведении мыши */
void tray_remove(void);

void tray_note(const wchar_t *title, const wchar_t *text);
void tray_set_quiet(BOOL quiet_in_games);  /* ждать конца игры, прежде чем показать подсказку (after_game.h) */
const wchar_t *tray_last_shown(void);      /* заголовок последней показанной подсказки (для проверок) */
