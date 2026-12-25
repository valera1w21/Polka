/* Полка на экране: показать и спрятать, вид, колонки и строки поиска,
   сообщение внизу, что выбрано.

   Откуда берётся то, что она показывает (значки, программы, найденные файлы,
   загрузка компьютера), — в shelf_data.c: всё это читается в фоне. Здесь ничего
   не читает диск, поэтому полка открывается и печатает без задержек. */
#include <windows.h>
#include <strsafe.h>
#include "app.h"
#include "model.h"
#include "groups.h"
#include "settings.h"
#include "prefs.h"
#include "update_window.h"
#include "sysdll.h"

#define STATUS_MS 4000   /* сообщение внизу полки гаснет через 4 секунды */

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
    search_build(&app.search, q, &app.items, &app.apps, app.files, app.files_pending);
    app.view.search = &app.search;
    search_ensure_visible(&app.search, app.view.theme->result_rows(&app.view));
}

void shelf_search_refresh(void)
{
    search_refresh();
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void shelf_rebuild(void)
{
    static wchar_t recent[RECENT_MAX][MAX_PATH];
    int n = settings_recent_get(recent, RECENT_MAX);
    model_build(&app.view.model, &app.items, recent, n);
    model_ensure_visible(&app.view.model, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view));
    shelf_search_refresh();
}

void shelf_query_changed(void)
{
    data_query_changed();                     /* найденные файлы устарели — поиск файлов начнётся заново */
    app.search.scroll = 0;
    app.search.sel = -1;
    shelf_rebuild();
}

void shelf_replace_items(ItemList *fresh)
{
    Model *m = &app.view.model;
    int pane = m->pane, pos = m->pos;         /* где стоял выбор */
    wchar_t keep[MAX_PATH] = L"";             /* и на каком значке */
    const Item *selected = shelf_selected_item();
    if (selected)
        StringCchCopyW(keep, MAX_PATH, selected->path);

    items_free(&app.items);
    app.items = *fresh;
    free(fresh);
    app.view.hover = -1;                      /* номер под мышью был из старого списка */
    shelf_rebuild();
    /* Выбор — на том же значке; если его больше нет (убрали) — на том же месте. */
    if (!model_select_path(m, &app.items, keep))
        model_select(m, pane, pos);
    model_ensure_visible(m, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view));
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void shelf_items_resorted(const wchar_t *select)
{
    Model *m = &app.view.model;
    int pane = m->pane, pos = m->pos;
    app.view.hover = -1;                      /* номера значков сдвинулись */
    shelf_rebuild();
    /* В колонках (Классика, DOS) выбор уходит за значком в его новую группу. */
    const Item *item = shelf_find_item(select);
    if (item && item->source != SRC_NEW && m->mode == PANES_GROUPS)
        model_select(m, item->group, 0);
    if (!model_select_path(m, &app.items, select))
        model_select(m, pane, pos);
    model_ensure_visible(m, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view));
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Сообщение внизу полки ---------- */

void shelf_status(const wchar_t *text)
{
    StringCchCopyW(app.view.status, ARRAYSIZE(app.view.status), text);
    SetTimer(app.hwnd, TIMER_STATUS, STATUS_MS, NULL);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void shelf_status_expired(void)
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

/* ---------- Показ и прятание ---------- */

/* Окно, открытое не по нажатию пользователя (угол экрана), Windows может
   не пустить на передний план. Тогда на миг «прицепляемся» к очереди ввода
   окна, которое сейчас впереди: стандартный и безопасный приём. К зависшему
   окну не цепляемся — иначе зависли бы вместе с ним. */
void shelf_bring_to_front(void)
{
    HWND w = app.hwnd;
    SetForegroundWindow(w);
    HWND fg = GetForegroundWindow();
    /* Пока держат кнопку мыши, кто-то что-то тащит (может быть, файл к нам на
       полку) — в чужую очередь ввода в это время не лезем, чтобы не сбить его. */
    if (fg == w || !fg || IsHungAppWindow(fg) || app_mouse_held())
        return;
    DWORD theirs = GetWindowThreadProcessId(fg, NULL), mine = GetCurrentThreadId();
    if (theirs && theirs != mine && AttachThreadInput(mine, theirs, TRUE)) {
        SetForegroundWindow(w);
        AttachThreadInput(mine, theirs, FALSE);
    }
}

void shelf_show(void)
{
    app.view.hover = -1;
    app.view.status[0] = 0;
    app.view.drag.active = FALSE;
    model_clear_query(&app.view.model);
    ZeroMemory(app.view.model.scroll, sizeof app.view.model.scroll);
    app.visible = TRUE;
    app.front_tries = 0;
    data_shelf_shown();                       /* освежить значки и программы — в фоне, окно не ждёт */
    shelf_query_changed();                    /* а показываем сразу то, что уже знаем */
    place_window();
    InvalidateRect(app.hwnd, NULL, FALSE);
    shelf_bring_to_front();
    app_trace("show");
}

void shelf_hide(void)
{
    if (!app.visible)
        return;
    app_trace("hide");
    drag_cancel();                            /* тащили значок — бросаем его где был */
    app.view.drag.active = FALSE;
    app.visible = FALSE;
    app.hidden_at = GetTickCount();
    data_shelf_hidden();                      /* полку не видно — и замерять незачем */
    ShowWindow(app.hwnd, SW_HIDE);
}

void shelf_toggle(void)
{
    if (app.visible)
        shelf_hide();
    else
        shelf_show();
}

/* ---------- Что выбрано ---------- */

const Item *shelf_selected_item(void)
{
    int i = model_selected(&app.view.model);
    return i >= 0 && i < app.items.count ? &app.items.items[i] : NULL;
}

const Item *shelf_find_item(const wchar_t *path)
{
    return path && path[0] ? items_find(&app.items, path) : NULL;
}

int shelf_pane_group(int pane)
{
    if (pane < 0)
        return -1;
    if (app.view.model.mode == PANES_GROUPS)
        return pane < GROUP_COUNT ? pane : -1;
    return pane >= TAB_GAMES && pane <= TAB_OTHER ? pane - TAB_GAMES : -1;
}

int shelf_current_group(void)
{
    int group = shelf_pane_group(app.view.model.pane);
    if (group >= 0)
        return group;
    const Item *it = shelf_selected_item();
    return it ? it->group : GROUP_OTHER;
}
