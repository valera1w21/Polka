/* Клавиатура и мышь на полке, и короткая вспышка после щелчка.

   Вспышка: запуск ждёт, пока она погаснет (около 0,1 с), — иначе полка
   пропадёт раньше, чем нажатие видно. Если в Windows выключены эффекты
   анимации («Специальные возможности → Эффекты анимации»), вспышки нет
   и всё запускается сразу. */
#include <windows.h>
#include "app.h"
#include "groups.h"
#include "model.h"
#include "prefs.h"

#define PULSE_FRAME_MS 15     /* кадр раз в 15 мс */
#define PULSE_STEP     40     /* яркость 255 → 0 за ~7 кадров, это около 0,1 с */

/* ---------- Вспышка и запуск после неё ---------- */

static BOOL animations_on(void)
{
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on;
}

static void run_after(void)
{
    After what = app.after;
    app.after = AFTER_NONE;
    if (what == AFTER_OPEN_ITEM && app.after_item >= 0 && app.after_item < app.items.count)
        action_open_item(&app.items.items[app.after_item], NULL);
    else if (what == AFTER_OPEN_ROW)
        action_open_row(&app.after_row);
}

static void pulse_start(HitKind kind, int pane, int pos)
{
    if (!animations_on()) {
        run_after();
        return;
    }
    Pulse p = { kind, pane, pos, 255 };
    app.view.pulse = p;
    SetTimer(app.hwnd, TIMER_PULSE, PULSE_FRAME_MS, NULL);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* Вспышка — и сразу дело (окно настроек, «Глазок»): нажатие видно до того,
   как откроется другое окно. */
static void pulse_then(HitKind kind, void (*action)(void))
{
    pulse_start(kind, 0, 0);
    UpdateWindow(app.hwnd);
    action();
}

void input_pulse_tick(void)
{
    app.view.pulse.level -= PULSE_STEP;
    if (app.view.pulse.level <= 0) {
        app.view.pulse.level = 0;
        KillTimer(app.hwnd, TIMER_PULSE);
        run_after();
    }
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* Запустить выбранный значок — после вспышки. */
static void launch_selected(void)
{
    const Item *item = shelf_selected_item();
    if (!item)
        return;
    app.after = AFTER_OPEN_ITEM;
    app.after_item = (int)(item - app.items.items);
    pulse_start(HIT_ITEM, app.view.model.pane, app.view.model.pos);
}

/* Открыть выбранную строку поиска — после вспышки. */
static void launch_row(void)
{
    const Row *row = search_selected(&app.search);
    if (!row)
        return;
    app.after = AFTER_OPEN_ROW;
    app.after_row = *row;
    pulse_start(HIT_ROW, 0, app.search.sel);
}

static void next_theme(void) { shelf_set_theme((app.theme_index + 1) % THEME_COUNT); }

/* ---------- Клавиатура ---------- */

void input_fkey(int n)
{
    const Item *item = shelf_selected_item();
    switch (n) {
    case 1:  action_show_help(); break;
    case 2:  next_theme(); break;
    case 3:
        if (model_clear_query(&app.view.model))
            shelf_query_changed();
        shelf_status(L"Поиск: просто начни печатать — программы, файлы, настройки, калькулятор.");
        break;
    case 4:  if (item) action_move_item(item, (item->group + 1) % GROUP_COUNT); break;
    case 5:  launch_selected(); break;
    case 6:  action_locate_item(item); break;
    case 7:  action_add_to_shelf(FALSE, shelf_current_group()); break;
    case 8:  action_remove_item(item); break;
    case 9:  settings_page_open(); break;
    case 10: shelf_hide(); break;
    default: break;
    }
}

/* Backspace и Esc — общие для полки и поиска: стереть набранное. */
static BOOL erase_key(WPARAM vk)
{
    Model *m = &app.view.model;
    BOOL changed = vk == VK_BACK ? model_backspace(m) : model_clear_query(m);
    if (changed)
        shelf_query_changed();
    return changed;
}

/* Клавиши, пока на экране результаты поиска. */
static void search_key(WPARAM vk, BOOL shift)
{
    Search *s = &app.search;
    int rows = app.view.theme->result_rows(&app.view);
    switch (vk) {
    case VK_UP:     search_move(s, -1); break;
    case VK_DOWN:   search_move(s, 1); break;
    case VK_PRIOR:  search_move(s, -rows); break;
    case VK_NEXT:   search_move(s, rows); break;
    case VK_HOME:   s->sel = -1; search_move(s, 1); break;
    case VK_END:    search_move(s, s->count); break;
    case VK_TAB:    search_next_section(s, shift ? -1 : 1); break;
    case VK_RETURN:
    case VK_F5:     launch_row(); return;
    case VK_F6:     if (search_selected(s)) action_locate_path(search_selected(s)->path); return;
    case VK_BACK:
    case VK_ESCAPE: erase_key(vk); return;
    case VK_F3:     erase_key(VK_ESCAPE); return;
    case VK_F1: case VK_F2: case VK_F9: case VK_F10:
        input_fkey((int)(vk - VK_F1) + 1);
        return;
    default:
        return;
    }
    search_ensure_visible(s, rows);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* Клавиши на обычной полке (без поиска). */
static void shelf_key(WPARAM vk, BOOL shift)
{
    Model *m = &app.view.model;
    int per_row = app.view.theme->per_row(&app.view), rows = app.view.theme->rows(&app.view);
    switch (vk) {
    case VK_LEFT:   model_move(m, -1, 0, per_row); break;
    case VK_RIGHT:  model_move(m, 1, 0, per_row); break;
    case VK_UP:     model_move(m, 0, -1, per_row); break;
    case VK_DOWN:   model_move(m, 0, 1, per_row); break;
    case VK_PRIOR:  model_move(m, 0, -rows, per_row); break;
    case VK_NEXT:   model_move(m, 0, rows, per_row); break;
    case VK_HOME:   model_home_end(m, FALSE); break;
    case VK_END:    model_home_end(m, TRUE); break;
    case VK_TAB:    model_next_pane(m, shift ? -1 : 1); break;
    case VK_RETURN: launch_selected(); return;
    case VK_DELETE: action_remove_item(shelf_selected_item()); return;
    case VK_BACK:   erase_key(vk); return;
    case VK_ESCAPE:
        if (!erase_key(vk))
            shelf_hide();                    /* поиск уже пустой — тогда закрыть полку */
        return;
    default:
        if (vk >= VK_F1 && vk <= VK_F10)
            input_fkey((int)(vk - VK_F1) + 1);
        return;
    }
    model_ensure_visible(m, per_row, rows);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void input_key(WPARAM vk, LPARAM lp)
{
    /* Зажатая клавиша повторяется. Перенос, удаление и запуск — только по
       одному нажатию, иначе удержание Ctrl+1 перетаскивает всю колонку. */
    BOOL repeat = (lp & (1L << 30)) != 0;
    BOOL ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    app.view.status[0] = 0;

    if (ctrl && vk >= '1' && vk <= '3') {
        if (repeat)
            return;
        int group = (int)(vk - '1');
        if (app.view.search)
            action_pin_row(search_selected(&app.search), group);
        else
            action_move_item(shelf_selected_item(), group);
        return;
    }
    if (repeat && (vk == VK_DELETE || vk == VK_RETURN || (vk >= VK_F1 && vk <= VK_F10)))
        return;
    if (app.view.search)
        search_key(vk, shift);
    else
        shelf_key(vk, shift);
}

void input_char(wchar_t ch)
{
    if (GetKeyState(VK_CONTROL) < 0 || ch < L' ')
        return;
    if (model_type(&app.view.model, ch))
        shelf_query_changed();
}

/* ---------- Мышь ---------- */

void input_click(POINT pt, BOOL dbl)
{
    Hit h = app.view.theme->hit(&app.view, pt);
    /* В DOS, как в Norton Commander: щелчок выбирает, двойной — запускает. */
    BOOL launch = app.view.theme != &THEME_DOS || dbl;
    switch (h.kind) {
    case HIT_ROW:
        search_select(&app.search, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        if (launch)
            launch_row();
        break;
    case HIT_ITEM:
        model_select(&app.view.model, h.pane, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        if (launch)
            launch_selected();
        break;
    case HIT_PANE:
        model_select(&app.view.model, h.pane, app.view.model.pane == h.pane ? app.view.model.pos : 0);
        pulse_start(HIT_PANE, h.pane, 0);
        break;
    case HIT_VIEW:
        next_theme();
        pulse_start(HIT_VIEW, 0, 0);
        break;
    case HIT_STATS:    pulse_then(HIT_STATS, action_open_glazok); break;
    case HIT_SETTINGS: pulse_then(HIT_SETTINGS, settings_page_open); break;
    case HIT_KEY:      input_fkey(h.key); break;
    case HIT_CLOSE:    shelf_hide(); break;
    default: break;
    }
}

void input_wheel(POINT screen, int delta)
{
    POINT pt = screen;
    ScreenToClient(app.hwnd, &pt);
    if (app.view.search) {
        if (search_scroll(&app.search, delta > 0 ? -3 : 3, app.view.theme->result_rows(&app.view)))
            InvalidateRect(app.hwnd, NULL, FALSE);
        return;
    }
    Hit h = app.view.theme->hit(&app.view, pt);
    int pane = (h.kind == HIT_ITEM || h.kind == HIT_PANE) ? h.pane : app.view.model.pane;
    int rows = delta > 0 ? -1 : 1;
    if (app.view.theme == &THEME_DOS)
        rows *= 3;
    if (model_scroll(&app.view.model, pane, rows, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view)))
        InvalidateRect(app.hwnd, NULL, FALSE);
}

void input_mouse_move(POINT pt)
{
    TRACKMOUSEEVENT tme = { .cbSize = sizeof tme, .dwFlags = TME_LEAVE, .hwndTrack = app.hwnd };
    TrackMouseEvent(&tme);
    Hit h = app.view.theme->hit(&app.view, pt);
    int hover = h.kind == HIT_ITEM ? model_item(&app.view.model, h.pane, h.pos) : -1;
    if (hover != app.view.hover) {
        app.view.hover = hover;
        InvalidateRect(app.hwnd, NULL, FALSE);
    }
}
