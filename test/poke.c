/* Тестовый «тыкатель»: шлёт полке сообщения и рассказывает, что видно. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
int main(int argc, char **argv)
{
    HWND w = FindWindowW(L"Polka.Shelf", NULL);
    if (!w) { printf("no polka window\n"); return 1; }
    const char *a = argc > 1 ? argv[1] : "state";
    if (!strcmp(a, "esc"))        PostMessageW(w, WM_KEYDOWN, VK_ESCAPE, 0);
    else if (!strcmp(a, "show"))  PostMessageW(w, WM_APP + 2, 0, 0);
    else if (!strcmp(a, "trayl")) PostMessageW(w, WM_APP + 1, 1, WM_LBUTTONUP);
    else if (!strcmp(a, "trayr")) PostMessageW(w, WM_APP + 1, 1, WM_RBUTTONUP);
    else if (!strcmp(a, "hotkey"))PostMessageW(w, WM_HOTKEY, 1, 0);
    else if (!strcmp(a, "deact")) PostMessageW(w, WM_ACTIVATE, WA_INACTIVE, 0);
    else if (!strcmp(a, "endsession")) PostMessageW(w, WM_ENDSESSION, TRUE, 0);
    else if (!strcmp(a, "key") && argc > 2) PostMessageW(w, WM_KEYDOWN, (WPARAM)strtol(argv[2], NULL, 0), 0);
    else if (!strcmp(a, "type") && argc > 2) {
        wchar_t t[64]; MultiByteToWideChar(CP_UTF8, 0, argv[2], -1, t, 64);
        for (wchar_t *c = t; *c; c++) PostMessageW(w, WM_CHAR, *c, 0);
    }
    else if (!strcmp(a, "close")) PostMessageW(w, WM_CLOSE, 0, 0);
    else if (!strcmp(a, "taskbar")) PostMessageW(w, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0);
    else if (!strcmp(a, "msg") && argc > 4) PostMessageW(w, (UINT)strtol(argv[2], NULL, 0), (WPARAM)strtol(argv[3], NULL, 0), (LPARAM)strtol(argv[4], NULL, 0));
    else if (!strcmp(a, "fakeupdate")) PostMessageW(w, WM_APP + 10, argc > 2 ? atoi(argv[2]) : 1, 0);
    else if (!strcmp(a, "stall") && argc > 2) PostMessageW(w, WM_APP + 20, atoi(argv[2]), 0);   /* окно «задумалось» */
    else if (!strcmp(a, "backshow")) PostMessageW(w, WM_APP + 21, (WPARAM)FindWindowW(L"PolkaTestOther", NULL), 0);
    else if (!strcmp(a, "theme") && argc > 2) PostMessageW(w, WM_APP + 12, atoi(argv[2]), 0);
    else if (!strcmp(a, "setting") && argc > 3) PostMessageW(w, WM_APP + 8, atoi(argv[2]), atoi(argv[3]));
    else if (!strcmp(a, "cmd") && argc > 2) PostMessageW(w, WM_APP + 9, atoi(argv[2]), argc > 3 ? atoi(argv[3]) : -1);
    Sleep(400);
    RECT r; GetWindowRect(w, &r);
    HWND fg = GetForegroundWindow(); wchar_t cls[64] = L"-";
    if (fg) GetClassNameW(fg, cls, 64);
    HWND menu = FindWindowW(L"#32768", NULL);
    printf("visible=%d rect=%ld,%ld-%ld,%ld foreground=%ls menu=%d\n", IsWindowVisible(w),
           r.left, r.top, r.right, r.bottom, cls, menu && IsWindowVisible(menu));
    return 0;
}
