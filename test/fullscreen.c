/* «Игра без рамки на весь экран»: окно WS_POPUP размером с монитор. */
#include <windows.h>
int main(void)
{
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"FakeGame",
                    .hbrBackground = (HBRUSH)GetStockObject(DKGRAY_BRUSH) };
    RegisterClassW(&c);
    HWND w = CreateWindowW(L"FakeGame", L"Game", WS_POPUP | WS_VISIBLE, 0, 0,
                           GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, NULL, NULL);
    SetForegroundWindow(w);
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m);
    return 0;
}
