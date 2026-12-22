#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include "fswatch.h"

#define WATCH_MAX 3       /* рабочий стол, общий рабочий стол, Загрузки */

static HANDLE g_thread, g_stop;
static HWND   g_hwnd;
static UINT   g_msg;

static HANDLE watch(REFKNOWNFOLDERID id)
{
    PWSTR dir = NULL;
    HANDLE h = INVALID_HANDLE_VALUE;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, NULL, &dir)))
        h = FindFirstChangeNotificationW(dir, FALSE,
                FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE);
    CoTaskMemFree(dir);
    return h;
}

#define POST_GAP_MS 100  /* качается большой файл — сообщаем не чаще 10 раз в секунду */

static DWORD WINAPI worker(void *param)
{
    (void)param;
    HANDLE handles[WATCH_MAX + 1];
    DWORD n = 0;
    handles[n++] = g_stop;
    REFKNOWNFOLDERID folders[WATCH_MAX] = { &FOLDERID_Desktop, &FOLDERID_PublicDesktop, &FOLDERID_Downloads };
    for (int i = 0; i < WATCH_MAX; i++) {
        HANDLE h = watch(folders[i]);
        if (h != INVALID_HANDLE_VALUE)
            handles[n++] = h;
    }
    for (;;) {
        DWORD r = WaitForMultipleObjects(n, handles, FALSE, INFINITE);
        if (r == WAIT_OBJECT_0 || r == WAIT_FAILED || r >= WAIT_OBJECT_0 + n)
            break;                                   /* попросили остановиться (или что-то сломалось) */
        PostMessageW(g_hwnd, g_msg, 0, 0);
        DWORD k = r - WAIT_OBJECT_0;
        if (!FindNextChangeNotification(handles[k])) {
            /* Папку удалили или переименовали — за ней больше не следим, за остальными — да. */
            FindCloseChangeNotification(handles[k]);
            handles[k] = handles[--n];
        }
        if (WaitForSingleObject(g_stop, POST_GAP_MS) == WAIT_OBJECT_0)
            break;
    }
    for (DWORD i = 1; i < n; i++)
        FindCloseChangeNotification(handles[i]);
    return 0;
}

BOOL fswatch_start(HWND hwnd, UINT msg)
{
    if (g_thread)
        return TRUE;
    g_hwnd = hwnd;
    g_msg = msg;
    g_stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!g_stop)
        return FALSE;
    g_thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    return g_thread != NULL;
}

void fswatch_stop(void)
{
    if (!g_thread)
        return;
    SetEvent(g_stop);
    /* Поток ещё ждёт событие — тогда его не закрываем (программа и так выходит). */
    if (WaitForSingleObject(g_thread, 2000) == WAIT_OBJECT_0)
        CloseHandle(g_stop);
    CloseHandle(g_thread);
    g_thread = NULL;
    g_stop = NULL;
}
