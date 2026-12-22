#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <stdlib.h>
#include "sysstat.h"
#include "sysdll.h"

/* ---------- Процессор: доля времени «не простоя» между двумя замерами ---------- */

static ULONGLONG ft(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }

static ULONGLONG last_idle, last_total;   /* прошлый замер; 0 — замера ещё не было */

static int cpu_percent(void)
{
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user))
        return -1;
    ULONGLONG i = ft(idle), total = ft(kernel) + ft(user);   /* в kernel уже входит простой */
    int result = -1;                                         /* первый замер — ещё не с чем сравнить */
    if (last_total && total > last_total) {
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
    p_PdhCollectQueryData(g_query);          /* первый замер — точка отсчёта */
    return TRUE;
}

static int gpu_percent(void)
{
    if (!gpu_open() || p_PdhCollectQueryData(g_query) != ERROR_SUCCESS)
        return -1;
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
    MEMORYSTATUSEX mem = { .dwLength = sizeof mem };
    s->cpu = cpu_percent();
    if (GlobalMemoryStatusEx(&mem)) {
        s->ram = (int)mem.dwMemoryLoad;
        s->ram_total_gb = (double)mem.ullTotalPhys / (1024.0 * 1024 * 1024);
        s->ram_used_gb = (double)(mem.ullTotalPhys - mem.ullAvailPhys) / (1024.0 * 1024 * 1024);
    } else {
        s->ram = -1;
    }
    s->gpu = gpu_percent();
}

void sysstat_stop(void)
{
    if (g_query && p_PdhCloseQuery)
        p_PdhCloseQuery(g_query);
    g_query = NULL;
    last_idle = last_total = 0;   /* следующий показ начнёт счёт заново, а не со «среднего за всё время» */
}
