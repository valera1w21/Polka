/* Значок у часов и подсказки над ним.

   «Не беспокоить»: пока спереди игра или видео на весь экран, подсказки
   не выскакивают поверх, а ждут и всплывают, когда игру свернут или закроют
   (если это не выключено в настройках). */
#pragma once
#include <windows.h>

typedef enum {
    NOTE_PLAIN,    /* просто сообщение */
    NOTE_UPDATE,   /* «есть обновление» — щелчок по подсказке открывает окно обновления */
} NoteKind;

/* callback_msg приходит окну hwnd: LOWORD(lParam) — что сделали с значком
   (WM_LBUTTONUP, WM_RBUTTONUP, NIN_BALLOONUSERCLICK…). */
void tray_init(HWND hwnd, UINT callback_msg, HICON icon);
void tray_add(const wchar_t *tip);         /* поставить значок (и заново, если Проводник перезапустился) */
void tray_set_tip(const wchar_t *tip);     /* подсказка при наведении мыши */
void tray_remove(void);

void tray_note(const wchar_t *title, const wchar_t *text, NoteKind kind);
void tray_set_quiet(BOOL quiet_in_games);  /* ждать конца игры, прежде чем показать подсказку */
void tray_tick(void);                      /* звать почаще (раз в 100 мс): игра кончилась — показать отложенное */
NoteKind tray_last_note(void);             /* о чём была последняя показанная подсказка */
