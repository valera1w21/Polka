/* Проверка «Не беспокоить»: пока спереди окно на весь экран (игра),
   подсказки у часов ждут, а когда игру закрыли — показываются. */
#include <windows.h>
#include <stdio.h>
#include "../src/tray.h"
#include "../src/trigger.h"
static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static void pump(void)
{
    MSG m;
    for (int i = 0; i < 20; i++) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        Sleep(10);
    }
}

/* «Игра без рамки на весь экран». */
static HWND start_game(void)
{
    HWND w = CreateWindowW(L"TrayTest", L"Game", WS_POPUP | WS_VISIBLE, 0, 0,
                           GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), NULL, NULL, NULL, NULL);
    SetForegroundWindow(w);
    pump();
    return w;
}

static void end_game(HWND w)
{
    DestroyWindow(w);
    pump();
}

int main(void)
{
    WNDCLASSW c = { .lpfnWndProc = DefWindowProcW, .lpszClassName = L"TrayTest" };
    RegisterClassW(&c);
    HWND owner = CreateWindowW(L"TrayTest", L"Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 10, 200, 100,
                               NULL, NULL, NULL, NULL);
    pump();
    tray_init(owner, WM_APP + 1, LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION));
    tray_add(L"test");
    tray_set_quiet(TRUE);

    tray_note(L"a", L"игры нет", NOTE_PLAIN);
    CHECK(tray_last_note() == NOTE_PLAIN, "no game: note is shown at once");

    HWND game = start_game();
    CHECK(fullscreen_app_in_front(), "borderless full-screen window counts as a game");
    tray_note(L"b", L"обновление во время игры", NOTE_UPDATE);
    CHECK(tray_last_note() == NOTE_PLAIN, "during a game the update note waits");
    tray_note(L"c", L"простое во время игры", NOTE_PLAIN);
    Sleep(2100);
    tray_tick();
    CHECK(tray_last_note() == NOTE_PLAIN, "game still running: keeps waiting");

    end_game(game);
    Sleep(2100);
    tray_tick();
    CHECK(tray_last_note() == NOTE_UPDATE, "game closed: the update note is shown (not replaced by a plain one)");

    tray_set_quiet(FALSE);
    game = start_game();
    tray_note(L"d", L"тишина выключена", NOTE_PLAIN);
    CHECK(tray_last_note() == NOTE_PLAIN, "quiet mode off: shown even during a game");
    end_game(game);

    tray_remove();
    DestroyWindow(owner);
    printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed != 0;
}
