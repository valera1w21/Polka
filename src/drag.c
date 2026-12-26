/* Перетаскивание на полке.

   1. Значок полки мышью: в другое место своей группы (так задаётся свой порядок)
      или в другую группу — на её вкладку или в её колонку.
   2. Файлы и папки из Проводника — на полку: они остаются там значками, сами
      файлы никуда не переносятся (приём — drop.c).

   Пока тащат, вид рисует метку «встанет сюда» или подсвечивает группу
   (View.drag), а внизу полки написано, что будет, если отпустить. */
#include <windows.h>
#include <strsafe.h>
#include <stdlib.h>
#include "app.h"
#include "groups.h"
#include "drop.h"
#include "lang.h"

/* ---------- Метка и подпись ---------- */

static void show_mark(int pane, int pos, const wchar_t *status)
{
    DragMark *mark = &app.view.drag;
    if (mark->active && mark->pane == pane && mark->pos == pos && !lstrcmpW(app.view.status, status))
        return;
    mark->active = TRUE;
    mark->pane = pane;
    mark->pos = pos;
    KillTimer(app.hwnd, TIMER_STATUS);            /* подпись держится, пока тащат, а не 4 секунды */
    StringCchCopyW(app.view.status, ARRAYSIZE(app.view.status), status);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

static void hide_mark(void)
{
    if (!app.view.drag.active)
        return;
    app.view.drag.active = FALSE;
    app.view.status[0] = 0;
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Значок полки мышью ---------- */

static struct {
    BOOL    pressed;                  /* кнопку нажали на значке и ещё держат */
    BOOL    dragging;                 /* и мышь уже уехала дальше, чем дрожит рука */
    BOOL    cancelled;                /* перетаскивание отменили (Esc), а кнопка ещё нажата: её отпускание — не щелчок */
    POINT   start;
    int     pane, pos;                /* где значок стоял, когда его взяли */
    wchar_t path[MAX_PATH];           /* какой значок (путь, а не номер: список могут заменить) */
} g;

typedef enum { LAND_NOWHERE, LAND_PLACE, LAND_GROUP } LandKind;

typedef struct {
    LandKind kind;
    int      group, pane, pos;        /* pos — где рисовать метку */
    wchar_t  before[MAX_PATH];        /* перед каким значком встанет; пусто — в конец */
} Landing;

/* Куда встанет значок item, если отпустить его в точке pt. */
static Landing landing_at(POINT pt, const Item *item)
{
    Landing land = { LAND_NOWHERE, -1, -1, -1, L"" };
    const Model *m = &app.view.model;
    DropSpot spot = app.view.theme->drop(&app.view, pt);
    land.pane = spot.pane;
    land.group = shelf_pane_group(spot.pane);
    if (land.group < 0)
        return land;
    if (spot.pos < 0) {                           /* на вкладку или заголовок колонки: «в эту группу» */
        if (land.group != item->group || item->source == SRC_NEW)
            land.kind = LAND_GROUP;
        return land;
    }
    /* Свежее из Загрузок стоит в колонке сверху и по времени — встать можно только ниже него. */
    int first = 0, n = m->count[spot.pane];
    while (first < n && app.items.items[m->idx[spot.pane][first]].source == SRC_NEW)
        first++;
    land.kind = LAND_PLACE;
    land.pos = spot.pos < first ? first : spot.pos;
    if (land.pos < n)
        StringCchCopyW(land.before, MAX_PATH, app.items.items[m->idx[spot.pane][land.pos]].path);
    return land;
}

static void show_landing(POINT pt)
{
    const Item *item = shelf_find_item(g.path);
    wchar_t status[200];
    if (!item) {                                  /* значок пропал, пока его тащили (список перечитали) */
        drag_cancel();
        return;
    }
    Landing land = landing_at(pt, item);
    switch (land.kind) {
    case LAND_PLACE:
        if (land.group == item->group && item->source != SRC_NEW)
            StringCchPrintfW(status, ARRAYSIZE(status), TR(L"Отпусти — «%s» встанет сюда.  Esc — отмена"), item->name);
        else
            StringCchPrintfW(status, ARRAYSIZE(status), TR(L"Отпусти — «%s» переедет в «%s», на это место.  Esc — отмена"),
                             item->name, group_name(land.group));
        break;
    case LAND_GROUP:
        StringCchPrintfW(status, ARRAYSIZE(status), TR(L"Отпусти — «%s» переедет в «%s».  Esc — отмена"),
                         item->name, group_name(land.group));
        break;
    default:
        StringCchCopyW(status, ARRAYSIZE(status), land.pane >= 0 && land.group < 0
                       ? TR(L"Сюда нельзя: своё место у значка — внутри группы («Игры», «Код», «Остальное»).  Esc — отмена")
                       : TR(L"Тащи к значкам своей группы или на другую группу.  Esc — отмена"));
        break;
    }
    show_mark(land.kind == LAND_NOWHERE ? -1 : land.pane, land.kind == LAND_PLACE ? land.pos : -1, status);
    /* Мышь захвачена, поэтому курсор ставим сами: Windows сейчас о нём не спрашивает. */
    SetCursor(LoadCursorW(NULL, (LPCWSTR)(land.kind == LAND_NOWHERE ? IDC_NO : IDC_SIZEALL)));
}

void drag_press(POINT pt)
{
    Hit h = app.view.theme->hit(&app.view, pt);
    int i = h.kind == HIT_ITEM ? model_item(&app.view.model, h.pane, h.pos) : -1;
    g.pressed = g.dragging = g.cancelled = FALSE;
    if (i < 0 || i >= app.items.count)
        return;
    StringCchCopyW(g.path, MAX_PATH, app.items.items[i].path);
    g.start = pt;
    g.pane = h.pane;
    g.pos = h.pos;
    g.pressed = TRUE;
    SetCapture(app.hwnd);                         /* отпустят за краем полки — всё равно узнаем */
}

BOOL drag_move(POINT pt)
{
    if (!g.pressed)
        return FALSE;
    if (!g.dragging) {
        if (abs(pt.x - g.start.x) < GetSystemMetrics(SM_CXDRAG) && abs(pt.y - g.start.y) < GetSystemMetrics(SM_CYDRAG))
            return FALSE;                         /* рука дрогнула — это ещё обычный щелчок */
        g.dragging = TRUE;
        app.view.hover = -1;
        /* Выбор — на том, что тащим (если значок всё ещё там, где его взяли). */
        const Item *item = shelf_find_item(g.path);
        int i = model_item(&app.view.model, g.pane, g.pos);
        if (item && i >= 0 && &app.items.items[i] == item)
            model_select(&app.view.model, g.pane, g.pos);
    }
    show_landing(pt);
    return TRUE;
}

void drag_refresh(void)
{
    POINT pt;
    if (g.dragging && GetCursorPos(&pt)) {
        ScreenToClient(app.hwnd, &pt);
        show_landing(pt);
    }
}

BOOL drag_release(POINT pt)
{
    if (g.cancelled) {                            /* тащили, нажали Esc, теперь отпустили кнопку */
        g.cancelled = FALSE;
        return TRUE;
    }
    if (!g.pressed)
        return FALSE;
    BOOL dragged = g.dragging;
    g.pressed = g.dragging = FALSE;
    ReleaseCapture();
    if (!dragged)
        return FALSE;                             /* обычный щелчок — им займётся input.c */
    const Item *item = shelf_find_item(g.path);
    Landing land = { LAND_NOWHERE, -1, -1, -1, L"" };
    if (item)
        land = landing_at(pt, item);
    hide_mark();
    if (land.kind == LAND_PLACE)
        action_place_item(item, land.group, land.before);
    else if (land.kind == LAND_GROUP)
        action_move_item(item, land.group);
    return TRUE;
}

BOOL drag_cancel(void)
{
    if (!g.pressed)
        return FALSE;
    BOOL dragged = g.dragging;
    g.pressed = g.dragging = FALSE;
    if (GetCapture() == app.hwnd)
        ReleaseCapture();
    if (dragged)
        hide_mark();
    g.cancelled = dragged;
    return dragged;
}

/* ---------- Файлы из Проводника ---------- */

/* В какую группу лягут файлы, отпущенные в точке pt: в ту, над которой мышь;
   -1 — мышь не над группой, полка подберёт сама (как для значков со стола). */
static int files_group(POINT pt, int *pane)
{
    DropSpot spot = app.view.theme->drop(&app.view, pt);
    *pane = spot.pane;
    return shelf_pane_group(spot.pane);
}

static BOOL files_over(POINT pt)
{
    wchar_t status[200];
    int pane, group = files_group(pt, &pane);
    if (group >= 0)
        StringCchPrintfW(status, ARRAYSIZE(status), TR(L"Отпусти — положу на полку, в «%s». Сам файл останется где лежит."),
                         group_name(group));
    else
        StringCchCopyW(status, ARRAYSIZE(status), TR(L"Отпусти — положу на полку, группу подберу сама. Сам файл останется где лежит."));
    show_mark(group >= 0 ? pane : -1, -1, status);
    return TRUE;
}

static void files_leave(void) { hide_mark(); }

static void files_dropped(POINT pt, const wchar_t (*paths)[MAX_PATH], int count)
{
    int pane, group = files_group(pt, &pane);
    hide_mark();
    action_add_files(paths, count, group);
    app.front_tries = 0;                          /* полку открыли, пока тащили, — теперь её можно вывести вперёд */
}

void drag_start(void)
{
    static const DropHandlers handlers = { files_over, files_leave, files_dropped };
    drop_start(app.hwnd, &handlers);              /* не вышло — полка работает как раньше, без приёма файлов */
}

void drag_stop(void)
{
    drag_cancel();
    drop_stop(app.hwnd);
}
