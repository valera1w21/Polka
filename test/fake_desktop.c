/* Поддельный стол Проводника: Progman > SHELLDLL_DefView > SysListView32.
   Команда 0x7402 переключает видимость «списка значков» — как у настоящего. */
#include <windows.h>
#include <stdio.h>
static HWND list;
static LRESULT CALLBACK view_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_COMMAND && LOWORD(w) == 0x7402) {
        ShowWindow(list, IsWindowVisible(list) ? SW_HIDE : SW_SHOW);
        printf("toggle -> icons %s\n", IsWindowVisible(list) ? "shown" : "hidden");
        fflush(stdout);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
int main(void)
{
    WNDCLASSW a = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"Progman" };
    WNDCLASSW b = { .lpfnWndProc = view_proc, .lpszClassName = L"SHELLDLL_DefView" };
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"SysListView32" };
    RegisterClassW(&a); RegisterClassW(&b); RegisterClassW(&c);
    HWND p = CreateWindowW(L"Progman", L"Program Manager", WS_POPUP, 0, 0, 10, 10, NULL, NULL, NULL, NULL);
    HWND v = CreateWindowW(L"SHELLDLL_DefView", L"", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, p, NULL, NULL, NULL);
    list = CreateWindowW(L"SysListView32", L"FolderView", WS_CHILD | WS_VISIBLE, 0, 0, 10, 10, v, NULL, NULL, NULL);
    ShowWindow(p, SW_SHOWNOACTIVATE);
    printf("fake desktop ready, icons %s\n", IsWindowVisible(list) ? "shown" : "hidden");
    fflush(stdout);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
