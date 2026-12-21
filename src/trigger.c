#include <windows.h>
#include <shellapi.h>
#include "trigger.h"

static int g_dwell_ticks = CORNER_DWELL_TICKS;

void corner_set_dwell(int ticks)
{
    g_dwell_ticks = ticks < 1 ? 1 : ticks;
}

#define ZONE 2

BOOL corner_hit(Corner corner, POINT pt, const RECT *m)
{
    BOOL left = pt.x < m->left + ZONE, right = pt.x >= m->right - ZONE;
    BOOL top = pt.y < m->top + ZONE,   bottom = pt.y >= m->bottom - ZONE;

    switch (corner) {
    case CORNER_TOP_LEFT:     return left && top;
    case CORNER_TOP_RIGHT:    return right && top;
    case CORNER_BOTTOM_LEFT:  return left && bottom;
    case CORNER_BOTTOM_RIGHT: return right && bottom;
    default:                  return FALSE;
    }
}

BOOL corner_tick(CornerState *s, BOOL in_zone, BOOL blocked)
{
    if (!in_zone) {
        s->dwell = 0;
        s->armed = TRUE;
        return FALSE;
    }
    if (!s->armed || blocked) {
        s->dwell = 0;
        return FALSE;
    }
    if (++s->dwell >= g_dwell_ticks) {
        s->dwell = 0;
        s->armed = FALSE;
        return TRUE;
    }
    return FALSE;
}

static BOOL is_shell_window(HWND w)
{
    wchar_t cls[64];
    if (!GetClassNameW(w, cls, 64))
        return FALSE;
    return lstrcmpW(cls, L"Progman") == 0 || lstrcmpW(cls, L"WorkerW") == 0 ||
           lstrcmpW(cls, L"Shell_TrayWnd") == 0 || lstrcmpW(cls, L"Shell_SecondaryTrayWnd") == 0;
}

BOOL fullscreen_app_in_front(void)
{
    QUERY_USER_NOTIFICATION_STATE state;
    if (SUCCEEDED(SHQueryUserNotificationState(&state)) &&
        (state == QUNS_BUSY || state == QUNS_RUNNING_D3D_FULL_SCREEN ||
         state == QUNS_PRESENTATION_MODE))
        return TRUE;

    /* Игры в режиме «окно без рамки» Windows не всегда считает полноэкранными,
       поэтому проверяем сами: окно без заголовка размером со весь монитор. */
    HWND fg = GetForegroundWindow();
    if (!fg || is_shell_window(fg))
        return FALSE;
    if (GetWindowLongW(fg, GWL_STYLE) & WS_CAPTION)
        return FALSE;

    RECT wr;
    MONITORINFO mi = { .cbSize = sizeof mi };
    if (!GetWindowRect(fg, &wr) ||
        !GetMonitorInfoW(MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST), &mi))
        return FALSE;
    return wr.left <= mi.rcMonitor.left && wr.top <= mi.rcMonitor.top &&
           wr.right >= mi.rcMonitor.right && wr.bottom >= mi.rcMonitor.bottom;
}
