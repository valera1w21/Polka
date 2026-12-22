/* Полка на экране: показать и спрятать, вид, перестроение колонок и поиска,
   сообщение внизу, плашка «Компьютер» и свежие файлы («Новое»). */
#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "app.h"
#include "model.h"
#include "groups.h"
#include "settings.h"
#include "prefs.h"
#include "update_window.h"
#include "sysdll.h"

#define STATUS_MS      4000   /* сообщение внизу полки гаснет через 4 секунды */
#define TYPING_PAUSE_MS 250   /* поиск файлов — когда перестали печатать на четверть секунды */
#define SEARCH_BUSY_MS  150   /* прошлый поиск файлов ещё идёт — повторить чуть позже */
#define STATS_EVERY_MS 1000   /* «Компьютер» — раз в секунду, и только пока полка открыта */
#define FS_SETTLE_MS    500   /* файл качается — изменения сыплются пачкой; ждём, пока уляжется */

static const Theme *const kThemes[] = { &THEME_MAIN, &THEME_CLASSIC, &THEME_DOS };
_Static_assert(sizeof kThemes / sizeof kThemes[0] == THEME_COUNT, "THEME_COUNT в prefs.h — столько же видов");

/* ---------- Колонки и поиск ---------- */

/* Результаты поиска по разделам (если что-то набрано), иначе обычная полка. */
static void search_refresh(void)
{
    const wchar_t *q = app.view.model.query;
    if (!q[0]) {
        app.view.search = NULL;
        return;
    }
    if (!app.apps_loaded) {                   /* список программ читаем один раз за открытие полки */
        apps_load(&app.apps);
        app.apps_loaded = TRUE;
    }
    search_build(&app.search, q, &app.items, &app.apps, app.files, app.files_pending);
    app.view.search = &app.search;
    search_ensure_visible(&app.search, app.view.theme->result_rows(&app.view));
}

void shelf_rebuild(void)
{
    static wchar_t recent[RECENT_MAX][MAX_PATH];
    int n = settings_recent_get(recent, RECENT_MAX);
    model_build(&app.view.model, &app.items, recent, n);
    model_ensure_visible(&app.view.model, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view));
    search_refresh();
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void shelf_reload(void)
{
    items_scan(&app.items);
    shelf_rebuild();
}

/* Изменилась строка поиска: старые найденные файлы выбрасываем, а новый поиск
   файлов запускаем, когда перестанут печатать, — пока печатают, не дёргаем. */
void shelf_query_changed(void)
{
    free(app.files);
    app.files = NULL;
    app.files_gen++;
    app.files_pending = app.view.model.query[0] != 0;
    app.search.scroll = 0;
    app.search.sel = -1;
    KillTimer(app.hwnd, TIMER_FILES);
    if (app.files_pending)
        SetTimer(app.hwnd, TIMER_FILES, TYPING_PAUSE_MS, NULL);
    shelf_rebuild();
}

void shelf_search_dirs_changed(void)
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

/* Значок найденного файла. У ярлыков (.lnk, .url) — общий значок по типу:
   свой значок ярлык может брать с чужого сервера в сети, а туда ходить незачем. */
static int found_file_icon(const FoundFile *f)
{
    const wchar_t *dot = wcsrchr(f->path, L'.');
    BOOL shortcut = dot && (!lstrcmpiW(dot, L".lnk") || !lstrcmpiW(dot, L".url"));
    if (shortcut)
        return items_type_icon(f->path, FILE_ATTRIBUTE_NORMAL);
    SHFILEINFOW info = { 0 };
    return SHGetFileInfoW(f->path, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : -1;
}

void shelf_files_found(WPARAM gen, LPARAM results)
{
    FileResults *res = (FileResults *)results;
    if ((LONG)gen != app.files_gen || !app.view.model.query[0]) {
        free(res);                            /* ответ на старый запрос */
        return;
    }
    for (int i = 0; i < res->count; i++)
        res->files[i].icon = found_file_icon(&res->files[i]);
    free(app.files);
    app.files = res;
    app.files_pending = FALSE;
    /* Пока искали, курсор стоял на «Искать везде» — теперь пусть встанет на первый найденный. */
    const Row *cur = search_selected(&app.search);
    if (cur && cur->kind == ROW_MORE)
        app.search.sel = -1;
    search_refresh();
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Сообщение внизу полки ---------- */

void shelf_status(const wchar_t *text)
{
    StringCchCopyW(app.view.status, ARRAYSIZE(app.view.status), text);
    SetTimer(app.hwnd, TIMER_STATUS, STATUS_MS, NULL);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

static void status_expired(void)
{
    KillTimer(app.hwnd, TIMER_STATUS);
    app.view.status[0] = 0;
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Окно и вид ---------- */

/* Вид DOS рисуется целыми точками: на экране от 1300x820 — вдвое крупнее. */
static int dos_scale_for(const RECT *work)
{
    return (work->right - work->left >= 1300 && work->bottom - work->top >= 820) ? 2 : 1;
}

/* По центру монитора, где сейчас мышь. */
static void place_window(void)
{
    POINT pt;
    MONITORINFO mi = { .cbSize = sizeof mi };
    GetCursorPos(&pt);
    GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi);
    RECT wa = mi.rcWork;

    int scale = dos_scale_for(&wa);
    if (app.view.theme == &THEME_DOS && scale != app.view.scale) {
        app.view.theme->close(&app.view);
        app.view.scale = scale;
        app.view.theme->open(&app.view);
    }
    app.view.scale = scale;

    SIZE size = app.view.theme->size(&app.view);
    int x = wa.left + (wa.right - wa.left - size.cx) / 2;
    int y = wa.top + (wa.bottom - wa.top - size.cy) / 2;
    if (x < wa.left) x = wa.left;
    if (y < wa.top) y = wa.top;
    SetWindowPos(app.hwnd, HWND_TOPMOST, x, y, size.cx, size.cy, app.visible ? SWP_SHOWWINDOW : 0);

    DWORD corners = app.view.theme == &THEME_MAIN ? 2 : 1;  /* DWMWCP_ROUND / DONOTROUND, Windows 11 */
    sys_dwm_set_attribute(app.hwnd, 33, &corners, sizeof corners);
}

void shelf_set_theme(int index)
{
    if (index < 0 || index >= THEME_COUNT)
        index = 0;
    const Theme *next = kThemes[index];
    if (app.view.theme) {
        app.view.theme->close(&app.view);
        if (app.view.theme->mode != next->mode) {   /* набранный поиск не теряем */
            wchar_t query[64];
            StringCchCopyW(query, 64, app.view.model.query);
            model_set_mode(&app.view.model, next->mode);
            StringCchCopyW(app.view.model.query, 64, query);
        }
    } else {
        model_set_mode(&app.view.model, next->mode);
    }
    app.theme_index = index;
    app.view.theme = next;
    pref_set(PREF_THEME, (DWORD)index);
    update_window_set_style(index);   /* окна обновления и настроек — в том же виде (номера совпадают) */
    settings_page_refresh();
    app.view.theme->open(&app.view);
    if (app.visible) {
        shelf_rebuild();
        place_window();
    }
}

void shelf_reload_theme(void)
{
    app.view.theme->close(&app.view);
    app.view.theme->open(&app.view);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- «Компьютер»: загрузка ЦП, памяти, видео ---------- */

static void stats_start(void)
{
    if (!pref_on(PREF_SHOW_STATS)) {
        app.view.stats = NULL;
        return;
    }
    sysstat_update(&app.stats);               /* первый замер — точка отсчёта для ЦП */
    app.view.stats = &app.stats;
    SetTimer(app.hwnd, TIMER_STATS, STATS_EVERY_MS, NULL);
}

static void stats_stop(void)
{
    KillTimer(app.hwnd, TIMER_STATS);
    sysstat_stop();
}

static void stats_tick(void)
{
    sysstat_update(&app.stats);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void shelf_stats_restart(void)
{
    stats_stop();
    if (app.visible)
        stats_start();
    else
        app.view.stats = NULL;
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Новое на столе и в Загрузках — сразу на открытой полке ---------- */

void shelf_files_changed(void)
{
    SetTimer(app.hwnd, TIMER_FS, FS_SETTLE_MS, NULL);      /* перезапуск таймера = ждём тишины */
}

static void files_settled(void)
{
    KillTimer(app.hwnd, TIMER_FS);
    if (app.visible)                                      /* закрыта — перечитается при открытии */
        shelf_reload();
}

/* ---------- Показ и прятание ---------- */

/* Окно, открытое не по нажатию пользователя (угол экрана), Windows может
   не пустить на передний план. Тогда на миг «прицепляемся» к очереди ввода
   окна, которое сейчас впереди: стандартный и безопасный приём. */
static void bring_to_front(HWND w)
{
    if (SetForegroundWindow(w))
        return;
    HWND fg = GetForegroundWindow();
    DWORD theirs = fg ? GetWindowThreadProcessId(fg, NULL) : 0;
    DWORD mine = GetCurrentThreadId();
    if (theirs && theirs != mine && AttachThreadInput(mine, theirs, TRUE)) {
        SetForegroundWindow(w);
        AttachThreadInput(mine, theirs, FALSE);
    }
}

void shelf_show(void)
{
    items_scan(&app.items);                   /* стол, своё и Steam могли поменяться */
    app.view.hover = -1;
    app.view.status[0] = 0;
    model_clear_query(&app.view.model);
    ZeroMemory(app.view.model.scroll, sizeof app.view.model.scroll);
    app.apps_loaded = FALSE;
    search_dirs_load(&app.search_dirs);
    app.visible = TRUE;
    shelf_query_changed();
    if (app.update) {
        wchar_t hint[128];
        StringCchPrintfW(hint, ARRAYSIZE(hint), L"Есть обновление %s — правая кнопка по значку у часов", app.update->version);
        shelf_status(hint);
    }
    stats_start();
    place_window();
    InvalidateRect(app.hwnd, NULL, FALSE);
    bring_to_front(app.hwnd);
    app_trace("show");
}

void shelf_hide(void)
{
    if (!app.visible)
        return;
    app_trace("hide");
    app.visible = FALSE;
    app.hidden_at = GetTickCount();
    stats_stop();                             /* полку не видно — и считать незачем */
    ShowWindow(app.hwnd, SW_HIDE);
}

void shelf_toggle(void)
{
    if (app.visible)
        shelf_hide();
    else
        shelf_show();
}

void shelf_on_timer(UINT_PTR id)
{
    switch (id) {
    case TIMER_STATUS: status_expired(); break;
    case TIMER_FILES:  start_file_search(); break;
    case TIMER_STATS:  stats_tick(); break;
    case TIMER_FS:     files_settled(); break;
    default: break;
    }
}

/* ---------- Что выбрано ---------- */

const Item *shelf_selected_item(void)
{
    int i = model_selected(&app.view.model);
    return i >= 0 && i < app.items.count ? &app.items.items[i] : NULL;
}

int shelf_current_group(void)
{
    const Model *m = &app.view.model;
    if (m->mode == PANES_GROUPS)
        return m->pane;
    if (m->pane >= TAB_GAMES && m->pane <= TAB_OTHER)
        return m->pane - TAB_GAMES;
    const Item *it = shelf_selected_item();
    return it ? it->group : GROUP_OTHER;
}
