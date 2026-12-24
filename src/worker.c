#include <windows.h>
#include <objbase.h>
#include <stdlib.h>
#include "worker.h"

#define STOP_WAIT_MS 1000   /* при выходе ждём работника не дольше секунды */

#ifdef POLKA_TEST
/* Проверки: POLKA_TEST_SLOW=1500 — каждое фоновое дело идёт на полторы секунды
   дольше, как на заснувшем диске. Окно при этом тормозить не должно. */
static void test_delay(void)
{
    wchar_t ms[16];
    if (GetEnvironmentVariableW(L"POLKA_TEST_SLOW", ms, ARRAYSIZE(ms)))
        Sleep((DWORD)_wtoi(ms));
}
#else
#define test_delay() ((void)0)
#endif

/* Сделать работу и отдать результат окну. */
static void deliver(Worker *w, LONG number)
{
    test_delay();
    void *result = w->work();
    if (!PostMessageW(w->hwnd, w->msg, (WPARAM)number, (LPARAM)result) && result)
        w->discard(result);                      /* окна уже нет */
}

static BOOL quitting(const Worker *w)
{
    return WaitForSingleObject(w->quit, 0) == WAIT_OBJECT_0;
}

static DWORD WINAPI worker_thread(void *param)
{
    Worker *w = param;
    HANDLE events[2] = { w->quit, w->wake };
    HRESULT com = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    LONG done = 0, want;

    while (WaitForMultipleObjects(2, events, FALSE, INFINITE) == WAIT_OBJECT_0 + 1)
        /* Пока работали, могли попросить ещё — тогда сразу делаем заново. */
        while (!quitting(w) && (want = w->requested) != done) {
            deliver(w, want);
            done = want;
        }
    if (SUCCEEDED(com))
        CoUninitialize();
    return 0;
}

void worker_start(Worker *w, HWND hwnd, UINT msg, WorkFn work, DiscardFn discard)
{
    ZeroMemory(w, sizeof *w);
    w->work = work;
    w->discard = discard;
    w->hwnd = hwnd;
    w->msg = msg;
    w->wake = CreateEventW(NULL, FALSE, FALSE, NULL);    /* сбрасывается сам, когда работник проснулся */
    w->quit = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (w->wake && w->quit)
        w->thread = CreateThread(NULL, 0, worker_thread, w, 0, NULL);
}

LONG worker_request(Worker *w)
{
    if (!w->work)
        return 0;                                 /* работника ещё не запускали */
    LONG number = InterlockedIncrement(&w->requested);
    if (w->thread)
        SetEvent(w->wake);
    else
        deliver(w, number);                       /* потока нет — делаем сами */
    return number;
}

BOOL worker_stop(Worker *w)
{
    if (!w->thread)
        return TRUE;
    SetEvent(w->quit);
    BOOL stopped = WaitForSingleObject(w->thread, STOP_WAIT_MS) == WAIT_OBJECT_0;
    CloseHandle(w->thread);
    w->thread = NULL;
    if (stopped) {                                /* иначе поток ещё ждёт на этих событиях */
        CloseHandle(w->wake);
        CloseHandle(w->quit);
    }
    return stopped;
}
