/* Данные полки. Всё, что полка показывает, читается не в потоке окна:
     — значки (стол, своё, Steam, Загрузки) — работник перечитывания;
     — список программ для поиска — свой работник;
     — загрузка процессора, памяти и видеокарты — свой работник;
     — поиск файлов — поток из filesearch.c.
   Окну приходит сообщение с готовым результатом, и оно его просто подставляет.
   Поэтому заснувший диск, сотня игр или медленные счётчики Windows полку не
   тормозят: она сразу показывает то, что знала, а новое — когда дочитается. */
#include <windows.h>
#include <stdlib.h>
#include "app.h"
#include "prefs.h"
#include "worker.h"
#include "winsettings.h"
#include "fileicon.h"

#define TYPING_PAUSE_MS 250   /* поиск файлов — когда перестали печатать на четверть секунды */
#define SEARCH_BUSY_MS  150   /* прошлый поиск файлов ещё идёт — повторить чуть позже */
#define STATS_EVERY_MS 1000   /* «Компьютер» — раз в секунду, и только пока полка открыта */
#define FS_SETTLE_MS    500   /* файл качается — изменения сыплются пачкой; ждём, пока уляжется */

static Worker g_items, g_apps, g_stats;
static BOOL g_apps_asked;     /* в это открытие полки список программ уже просили освежить */
static LONG g_items_from;     /* ответы на просьбы старше этой не берём (см. data_items_edited) */

/* ---------- Значки полки ---------- */

static void *scan_items(void)
{
    ItemList *list = calloc(1, sizeof *list);
    if (!list)
        return NULL;
    items_scan(list);
    for (int i = 0; i < list->count; i++)     /* крупные значки — тоже заранее, а не когда полка рисуется */
        fileicon_preload_big(list->items[i].icon);
    return list;
}

static void drop_items(void *result)
{
    items_free(result);
    free(result);
}

void data_reload_items(void)
{
    worker_request(&g_items);
}

/* Список в памяти поправили сами (переставили значок), и полка уже показывает
   новый порядок. Ответ на просьбу, сделанную до этого, показал бы старый — значок
   на миг прыгнул бы обратно. Поэтому такие ответы больше не берём и просим
   перечитать заново: придёт то же, что на экране, и ничего не дёрнется. */
void data_items_edited(void)
{
    g_items_from = worker_request(&g_items);
}

/* Результаты приходят по порядку, каждый новее предыдущего. Если ничего не
   поменялось — не трогаем, чтобы на экране ничего не дёргалось. */
static void items_arrived(LONG number, ItemList *fresh)
{
    if (!fresh)
        return;
    if (number - g_items_from < 0 || items_same(fresh, &app.items))
        drop_items(fresh);
    else
        shelf_replace_items(fresh);
}

/* ---------- Список программ (для поиска) ---------- */

static void *load_apps(void)
{
    AppList *list = calloc(1, sizeof *list);
    winsettings_load_icons();                 /* заодно, один раз: значки для «Настроек Windows» в поиске */
    if (list)
        apps_load(list);
    return list;
}

static void drop_apps(void *result)
{
    apps_free(result);
    free(result);
}

static void apps_arrived(AppList *fresh)
{
    if (!fresh)
        return;
    if (apps_same(fresh, &app.apps)) {
        drop_apps(fresh);
        return;
    }
    apps_free(&app.apps);
    app.apps = *fresh;
    free(fresh);
    shelf_search_refresh();                   /* если идёт поиск — раздел «Программы» обновится */
}

/* ---------- «Компьютер»: загрузка ЦП, памяти, видео ---------- */

static void *sample_stats(void)
{
    SysStat *s = calloc(1, sizeof *s);
    if (s)
        sysstat_update(s);
    return s;
}

static void stats_begin(void)
{
    if (!pref_on(PREF_SHOW_STATS))
        return;
    app.stats.cpu = app.stats.gpu = -1;       /* «—», пока не пришёл свежий замер */
    app.view.stats = &app.stats;
    worker_request(&g_stats);
    SetTimer(app.hwnd, TIMER_STATS, STATS_EVERY_MS, NULL);
}

static void stats_end(void)
{
    KillTimer(app.hwnd, TIMER_STATS);
    app.view.stats = NULL;
}

static void stats_arrived(SysStat *fresh)
{
    if (fresh && app.view.stats) {            /* полка открыта и «Компьютер» включён */
        app.stats = *fresh;
        InvalidateRect(app.hwnd, NULL, FALSE);
    }
    free(fresh);
}

void data_stats_restart(void)
{
    stats_end();
    if (app.visible)
        stats_begin();
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Поиск файлов ---------- */

/* Изменилась строка поиска: старые найденные файлы выбрасываем, а новый поиск
   запускаем, когда перестанут печатать, — пока печатают, диск не дёргаем. */
void data_query_changed(void)
{
    free(app.files);
    app.files = NULL;
    app.files_gen++;
    app.files_pending = app.view.model.query[0] != 0;
    KillTimer(app.hwnd, TIMER_FILES);
    if (!app.files_pending)
        return;
    SetTimer(app.hwnd, TIMER_FILES, TYPING_PAUSE_MS, NULL);
    /* Начали искать — освежим и список программ (раз за открытие). Ищем пока по
       тому списку, что уже есть; если что-то поменялось, строки обновятся сами. */
    if (!g_apps_asked) {
        g_apps_asked = TRUE;
        worker_request(&g_apps);
    }
}

void data_search_dirs_changed(void)
{
    search_dirs_load(&app.search_dirs);
    if (app.view.model.query[0])
        shelf_query_changed();
}

static void start_file_search(void)
{
    KillTimer(app.hwnd, TIMER_FILES);
    if (!app.files_pending || !app.view.model.query[0])
        return;
    if (!filesearch_start(app.hwnd, WM_APP_FILES, app.view.model.query, app.files_gen,
                          (const wchar_t (*)[MAX_PATH])app.search_dirs.path, app.search_dirs.count))
        SetTimer(app.hwnd, TIMER_FILES, SEARCH_BUSY_MS, NULL);
}

static void files_arrived(WPARAM generation, FileResults *found)
{
    if (!found)
        return;
    if ((LONG)generation != app.files_gen || !app.view.model.query[0]) {
        free(found);                          /* ответ на старый запрос */
        return;
    }
    free(app.files);
    app.files = found;
    app.files_pending = FALSE;
    /* Пока искали, курсор стоял на «Искать везде» — теперь пусть встанет на первый найденный. */
    const Row *cur = search_selected(&app.search);
    if (cur && cur->kind == ROW_MORE)
        app.search.sel = -1;
    shelf_search_refresh();
}

/* ---------- Полку открыли и закрыли; что-то поменялось на диске ---------- */

void data_shelf_shown(void)
{
    data_reload_items();                      /* стол, своё и Steam могли поменяться */
    g_apps_asked = FALSE;
    search_dirs_load(&app.search_dirs);
    stats_begin();
}

void data_shelf_hidden(void)
{
    stats_end();                              /* полку не видно — и замерять незачем */
}

void data_files_changed(void)
{
    SetTimer(app.hwnd, TIMER_FS, FS_SETTLE_MS, NULL);      /* перезапуск таймера = ждём тишины */
}

/* ---------- Сообщения, таймеры, запуск ---------- */

void data_arrived(UINT msg, WPARAM number, LPARAM result)
{
    switch (msg) {
    case WM_APP_ITEMS: items_arrived((LONG)number, (ItemList *)result); break;
    case WM_APP_APPS:  apps_arrived((AppList *)result); break;
    case WM_APP_STATS: stats_arrived((SysStat *)result); break;
    case WM_APP_FILES: files_arrived(number, (FileResults *)result); break;
    default: break;
    }
}

BOOL data_on_timer(UINT_PTR id)
{
    switch (id) {
    case TIMER_FILES:
        start_file_search();
        return TRUE;
    case TIMER_STATS:
        worker_request(&g_stats);
        return TRUE;
    case TIMER_FS:
        KillTimer(app.hwnd, TIMER_FS);
        if (app.visible)                      /* закрыта — перечитается при открытии */
            data_reload_items();
        return TRUE;
    default:
        return FALSE;
    }
}

void data_start(void)
{
    app.stats.cpu = app.stats.ram = app.stats.gpu = -1;
    worker_start(&g_items, app.hwnd, WM_APP_ITEMS, scan_items, drop_items);
    worker_start(&g_apps, app.hwnd, WM_APP_APPS, load_apps, drop_apps);
    worker_start(&g_stats, app.hwnd, WM_APP_STATS, sample_stats, free);
    data_reload_items();                      /* к первому открытию всё уже будет прочитано */
    worker_request(&g_apps);                  /* и к первому поиску — тоже */
}

void data_stop(void)
{
    worker_stop(&g_items);
    worker_stop(&g_apps);
    if (worker_stop(&g_stats))                /* замеры точно закончились — счётчики можно отпустить */
        sysstat_close();
}
