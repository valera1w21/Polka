/* Проверка фонового работника (worker.c) и того, что на него переехало:
   окно не ждёт, просьбы не копятся, результаты приходят по порядку. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/worker.h"
#include "../src/sysstat.h"
#include "../src/items.h"
#include "../src/apps.h"
#include "../src/model.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

#define MSG_RESULT (WM_APP + 1)
#define JOB_MS 300

static volatile LONG g_runs, g_dropped;
static int g_got, g_numbers[16], g_values[16];

static void *slow_job(void)
{
    Sleep(JOB_MS);
    int *result = malloc(sizeof *result);
    *result = (int)InterlockedIncrement(&g_runs);
    return result;
}

static void drop(void *result)
{
    InterlockedIncrement(&g_dropped);
    free(result);
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == MSG_RESULT) {
        if (g_got < 16) {
            g_numbers[g_got] = (int)wp;
            g_values[g_got] = *(int *)lp;
        }
        g_got++;
        free((void *)lp);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}

/* Крутить сообщения ms миллисекунд — как это делает окно Полки. */
static void pump(DWORD ms)
{
    DWORD until = GetTickCount() + ms;
    MSG m;
    while (GetTickCount() < until) {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE))
            DispatchMessageW(&m);
        Sleep(5);
    }
}

static void test_worker(void)
{
    WNDCLASSW c = { .lpfnWndProc = proc, .lpszClassName = L"WorkerTest" };
    RegisterClassW(&c);
    HWND hwnd = CreateWindowW(L"WorkerTest", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    Worker w;
    worker_start(&w, hwnd, MSG_RESULT, slow_job, drop);
    CHECK(w.thread != NULL, "worker thread started");

    DWORD t0 = GetTickCount();
    LONG first = worker_request(&w);
    CHECK(GetTickCount() - t0 < 100, "request returns at once: the window does not wait for the job");
    CHECK(first == 1, "requests are numbered from 1");
    pump(JOB_MS + 400);
    CHECK(g_got == 1 && g_numbers[0] == 1 && g_values[0] == 1, "the result arrives as a message with its request number");

    /* Пока идёт работа, просим ещё четыре раза: должна быть одна текущая и одна «заново». */
    worker_request(&w);                 /* 2 — начнётся сразу */
    Sleep(60);
    worker_request(&w);                 /* 3 */
    worker_request(&w);                 /* 4 */
    worker_request(&w);                 /* 5 */
    LONG last = worker_request(&w);     /* 6 */
    pump(JOB_MS * 2 + 600);
    CHECK(g_runs == 3, "requests made while busy are folded into one more run");
    CHECK(g_got == 3 && g_numbers[1] == 2 && g_numbers[2] == last, "results come in order; the last one is for the last request");

    /* Останов посреди работы: ждём её конца, а не обрываем. */
    worker_request(&w);
    Sleep(30);
    t0 = GetTickCount();
    CHECK(worker_stop(&w), "stop waits for the running job");
    CHECK(GetTickCount() - t0 < 1000, "stop does not hang");
    pump(100);

    /* Окна уже нет — результат не теряется в памяти, а освобождается. */
    Worker orphan;
    worker_start(&orphan, hwnd, MSG_RESULT, slow_job, drop);
    DestroyWindow(hwnd);
    worker_request(&orphan);
    Sleep(JOB_MS + 300);
    CHECK(g_dropped == 1, "no window to give the result to: it is freed");
    worker_stop(&orphan);

    /* Поток не создался — работа делается на месте, как было без работника. */
    hwnd = CreateWindowW(L"WorkerTest", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    Worker inline_worker = { .work = slow_job, .discard = drop, .hwnd = hwnd, .msg = MSG_RESULT };
    int before = g_got;
    worker_request(&inline_worker);
    pump(50);
    CHECK(g_got == before + 1, "without a thread the job still gets done");
    DestroyWindow(hwnd);
}

/* Замер «Компьютера»: первый — точка отсчёта, второй — уже цифра. */
static void test_sysstat(void)
{
    SysStat s;
    sysstat_update(&s);
    CHECK(s.cpu == -1, "first sample: CPU not known yet (needs two samples)");
    CHECK(s.ram >= 0 && s.ram <= 100, "memory is known at once");
    Sleep(400);
    sysstat_update(&s);
    CHECK(s.cpu >= 0 && s.cpu <= 100, "second sample: CPU percent");
    Sleep(5300);                        /* будто полку закрыли и открыли снова */
    sysstat_update(&s);
    CHECK(s.cpu == -1, "after a long pause the count starts over, not 'average since then'");
    sysstat_close();
}

static void add(ItemList *l, const wchar_t *path, const wchar_t *name)
{
    Item *it = items_push(l);
    lstrcpynW(it->path, path, MAX_PATH);
    lstrcpynW(it->name, name, 128);
}

/* Список значков заменили целиком: «то же самое» узнаётся, выбор остаётся на том же значке. */
static void test_replace(void)
{
    ItemList a = { 0 }, b = { 0 }, c = { 0 };
    add(&a, L"C:\\one.exe", L"One");   add(&a, L"C:\\two.exe", L"Two");
    add(&b, L"C:\\one.exe", L"One");   add(&b, L"C:\\two.exe", L"Two");
    add(&c, L"C:\\new.exe", L"New");   add(&c, L"C:\\one.exe", L"One");   add(&c, L"C:\\two.exe", L"Two");
    CHECK(items_same(&a, &b), "identical lists are the same (nothing to redraw)");
    CHECK(!items_same(&a, &c), "a new item makes the list different");
    b.items[1].group = 2;
    CHECK(!items_same(&a, &b), "a moved item makes the list different");
    CHECK(items_find(&c, L"c:\\TWO.exe") == &c.items[2], "item is found by path, any letter case");
    CHECK(items_find(&c, L"C:\\gone.exe") == NULL, "missing path: not found");

    Model m;
    model_init(&m);
    model_set_mode(&m, PANES_TABS);
    wchar_t recent[1][MAX_PATH] = { L"" };
    model_build(&m, &a, recent, 0);
    model_select(&m, TAB_ALL, 1);                                   /* выбран Two */
    model_build(&m, &c, recent, 0);                                 /* пришёл новый список */
    CHECK(model_select_path(&m, &c, L"C:\\two.exe"), "selected item is found again in the new list");
    CHECK(model_selected(&m) == 2, "selection stays on the same item though its number changed");
    CHECK(!model_select_path(&m, &c, L"C:\\gone.exe") && model_selected(&m) == 2, "item is gone: selection stays put");
    model_free(&m);
    items_free(&a); items_free(&b); items_free(&c);

    AppList x = { 0 }, y = { 0 };
    CHECK(apps_same(&x, &y), "two empty program lists are the same");
}

int main(void)
{
    test_worker();
    test_sysstat();
    test_replace();
    printf(failed ? "\n%d FAILED\n" : "\nall passed\n", failed);
    return failed != 0;
}
