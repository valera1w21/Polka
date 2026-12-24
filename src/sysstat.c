#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <stdlib.h>
#include "sysstat.h"
#include "sysdll.h"

#define FRESH_START_MS 5000   /* с прошлого замера прошло больше — счёт начинается заново */

/* ---------- Процессор: доля времени «не простоя» между двумя замерами ---------- */

static ULONGLONG ft(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }

static ULONGLONG last_idle, last_total;   /* прошлый замер */

static int cpu_percent(BOOL fresh_start)
{
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user))
        return -1;
    ULONGLONG i = ft(idle), total = ft(kernel) + ft(user);   /* в kernel уже входит простой */
    int result = -1;                                         /* первый замер — ещё не с чем сравнить */
    if (!fresh_start && total > last_total) {
        ULONGLONG busy = (total - last_total) - (i - last_idle);
        result = (int)(busy * 100 / (total - last_total));
        if (result > 100) result = 100;
    }
    last_idle = i;
    last_total = total;
    return result;
}

/* ---------- Видеокарта: счётчики Windows «GPU Engine» (как в Диспетчере задач) ----------
   pdh.dll грузим только из System32 (sysdll.c). */

static __typeof__(PdhOpenQueryW) *p_PdhOpenQueryW;
static __typeof__(PdhAddEnglishCounterW) *p_PdhAddEnglishCounterW;
static __typeof__(PdhCollectQueryData) *p_PdhCollectQueryData;
static __typeof__(PdhGetFormattedCounterArrayW) *p_PdhGetFormattedCounterArrayW;
static __typeof__(PdhCloseQuery) *p_PdhCloseQuery;

static PDH_HQUERY g_query;
static PDH_HCOUNTER g_counter;
static BOOL g_gpu_broken;

static BOOL gpu_open(void)
{
    if (g_query)
        return TRUE;
    if (g_gpu_broken)
        return FALSE;
    p_PdhOpenQueryW = (__typeof__(PdhOpenQueryW) *)sysdll_proc(L"pdh.dll", "PdhOpenQueryW");
    p_PdhAddEnglishCounterW = (__typeof__(PdhAddEnglishCounterW) *)sysdll_proc(L"pdh.dll", "PdhAddEnglishCounterW");
    p_PdhCollectQueryData = (__typeof__(PdhCollectQueryData) *)sysdll_proc(L"pdh.dll", "PdhCollectQueryData");
    p_PdhGetFormattedCounterArrayW = (__typeof__(PdhGetFormattedCounterArrayW) *)sysdll_proc(L"pdh.dll", "PdhGetFormattedCounterArrayW");
    p_PdhCloseQuery = (__typeof__(PdhCloseQuery) *)sysdll_proc(L"pdh.dll", "PdhCloseQuery");
    if (!p_PdhOpenQueryW || !p_PdhAddEnglishCounterW || !p_PdhCollectQueryData ||
        !p_PdhGetFormattedCounterArrayW || !p_PdhCloseQuery ||
        p_PdhOpenQueryW(NULL, 0, &g_query) != ERROR_SUCCESS) {
        g_gpu_broken = TRUE;
        g_query = NULL;
        return FALSE;
    }
    if (p_PdhAddEnglishCounterW(g_query, L"\\GPU Engine(*engtype_3D)\\Utilization Percentage", 0, &g_counter) != ERROR_SUCCESS) {
        p_PdhCloseQuery(g_query);
        g_query = NULL;
        g_gpu_broken = TRUE;                 /* нет таких счётчиков (старая Windows, Wine) */
        return FALSE;
    }
    return TRUE;
}

static int gpu_percent(BOOL fresh_start)
{
    if (!gpu_open() || p_PdhCollectQueryData(g_query) != ERROR_SUCCESS)
        return -1;
    if (fresh_start)
        return -1;                           /* это точка отсчёта — цифра будет со следующего замера */
    DWORD size = 0, count = 0;
    if (p_PdhGetFormattedCounterArrayW(g_counter, PDH_FMT_DOUBLE, &size, &count, NULL) != (PDH_STATUS)PDH_MORE_DATA || !size)
        return 0;
    PDH_FMT_COUNTERVALUE_ITEM_W *items = malloc(size);
    double sum = 0;
    if (items && p_PdhGetFormattedCounterArrayW(g_counter, PDH_FMT_DOUBLE, &size, &count, items) == ERROR_SUCCESS)
        for (DWORD i = 0; i < count; i++)
            if (items[i].FmtValue.CStatus == ERROR_SUCCESS)
                sum += items[i].FmtValue.doubleValue;      /* по всем программам, что рисуют на видеокарте */
    free(items);
    return sum > 100 ? 100 : (int)(sum + 0.5);
}

void sysstat_update(SysStat *s)
{
    /* Процессор и видеокарта считаются между двумя замерами. Если прошлый был
       давно (полку закрывали), начинаем счёт заново — иначе вышло бы «в среднем
       за всё время, пока полка была закрыта». */
    static DWORD last_at;
    DWORD now = GetTickCount();
    BOOL fresh_start = !last_at || now - last_at > FRESH_START_MS;
    last_at = now ? now : 1;

    MEMORYSTATUSEX mem = { .dwLength = sizeof mem };
    s->cpu = cpu_percent(fresh_start);
    if (GlobalMemoryStatusEx(&mem)) {
        s->ram = (int)mem.dwMemoryLoad;
        s->ram_total_gb = (double)mem.ullTotalPhys / (1024.0 * 1024 * 1024);
        s->ram_used_gb = (double)(mem.ullTotalPhys - mem.ullAvailPhys) / (1024.0 * 1024 * 1024);
    } else {
        s->ram = -1;
    }
    s->gpu = gpu_percent(fresh_start);
}

void sysstat_close(void)
{
    if (g_query && p_PdhCloseQuery)
        p_PdhCloseQuery(g_query);
    g_query = NULL;
}
