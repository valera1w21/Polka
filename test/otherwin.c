/* Обычное чужое окно — чтобы проверять, как полка ведёт себя, когда активна не она. */
#include <windows.h>
int main(void)
{
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"PolkaTestOther",
                    .hbrBackground = (HBRUSH)(COLOR_WINDOW + 1) };
    RegisterClassW(&c);
    HWND w = CreateWindowW(L"PolkaTestOther", L"Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 320, 200,
                           NULL, NULL, NULL, NULL);
    MSG m;
    (void)w;
    while (GetMessageW(&m, NULL, 0, 0) > 0)
        DispatchMessageW(&m);
    return 0;
}
