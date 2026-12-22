#include "after_game.h"
#include "trigger.h"

#define WAITING_MAX 4
#define CHECK_MS    2000    /* игра ещё идёт? — смотрим раз в 2 секунды */

static struct {
    AfterGameFn fn[WAITING_MAX];
    int         count;
    DWORD       checked_at;
} g;

void after_game(AfterGameFn fn)
{
    if (!fullscreen_app_in_front()) {
        fn();
        return;
    }
    for (int i = 0; i < g.count; i++)
        if (g.fn[i] == fn)
            return;                              /* уже ждёт */
    if (g.count < WAITING_MAX)
        g.fn[g.count++] = fn;
    g.checked_at = GetTickCount();
}

void after_game_tick(void)
{
    if (!g.count || GetTickCount() - g.checked_at < CHECK_MS)
        return;
    g.checked_at = GetTickCount();
    if (fullscreen_app_in_front())
        return;
    /* Очередь — в сторону до запуска: дело может снова попроситься «после игры». */
    AfterGameFn run[WAITING_MAX];
    int n = g.count;
    for (int i = 0; i < n; i++)
        run[i] = g.fn[i];
    g.count = 0;
    for (int i = 0; i < n; i++)
        run[i]();
}
