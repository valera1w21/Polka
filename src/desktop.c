#include <windows.h>
#include "desktop.h"

/* Команда «Отображать значки рабочего стола» в меню рабочего стола.
   Это переключатель: каждое нажатие меняет состояние на обратное. */
#define CMD_TOGGLE_DESKTOP_ICONS 0x7402

/* Окно со значками стола (SHELLDLL_DefView) живёт либо внутри Progman,
   либо — после смены обоев слайд-шоу — внутри одного из окон WorkerW. */
static HWND find_desktop_view(void)
{
    HWND progman = FindWindowW(L"Progman", NULL);
    HWND view = progman ? FindWindowExW(progman, NULL, L"SHELLDLL_DefView", NULL) : NULL;
    HWND worker = NULL;

    while (!view && (worker = FindWindowExW(NULL, worker, L"WorkerW", NULL)) != NULL)
        view = FindWindowExW(worker, NULL, L"SHELLDLL_DefView", NULL);
    return view;
}

int desktop_icons_visible(void)
{
    HWND view = find_desktop_view();
    HWND list = view ? FindWindowExW(view, NULL, L"SysListView32", NULL) : NULL;
    if (!list)
        return -1;
    return IsWindowVisible(list) ? 1 : 0;
}

BOOL desktop_icons_show(BOOL show)
{
    int now = desktop_icons_visible();
    if (now < 0)
        return FALSE;
    /* Проводник выполняет команду не сразу. Если за это время попросить ещё
       раз, состояние ещё старое — и второй переключатель вернул бы всё назад. */
    static DWORD last_post;
    if (now != (show ? 1 : 0) && (last_post == 0 || GetTickCount() - last_post > 1500)) {
        PostMessageW(find_desktop_view(), WM_COMMAND, CMD_TOGGLE_DESKTOP_ICONS, 0);
        last_post = GetTickCount();
    }
    return TRUE;
}
