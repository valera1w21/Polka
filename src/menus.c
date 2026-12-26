/* Меню: у часов (короткое — остальное в окне настроек) и по правой кнопке
   внутри полки (меню значка, меню найденного, «добавить файл или папку»). */
#include <windows.h>
#include <strsafe.h>
#include "app.h"
#include "groups.h"
#include "lang.h"

enum {
    ID_OPEN = 100, ID_SETTINGS, ID_EXIT, ID_UPDATE_OPEN,
    ID_ITEM_OPEN = 160, ID_ITEM_LOCATE, ID_ITEM_PROPS, ID_ITEM_REMOVE,
    ID_MOVE_FIRST = 170,                          /* + группа */
    ID_ADD_FILE = 180, ID_ADD_FOLDER,
    ID_ROW_OPEN = 200, ID_ROW_LOCATE,
    ID_ROW_PIN_FIRST = 210,                       /* + группа */
};

/* ---------- Пункты ---------- */

static void append_main_items(HMENU menu)
{
    if (app.update) {
        wchar_t update_text[64];
        StringCchPrintfW(update_text, ARRAYSIZE(update_text), TR(L"Есть обновление: Полка %s…"), app.update->version);
        AppendMenuW(menu, MF_STRING, ID_UPDATE_OPEN, update_text);
        SetMenuDefaultItem(menu, ID_UPDATE_OPEN, FALSE);         /* жирным — сразу видно */
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    }
    wchar_t open_text[64];
    StringCchPrintfW(open_text, ARRAYSIZE(open_text), app.view.hotkey[0] ? TR(L"Открыть полку\t%s") : TR(L"Открыть полку"),
                     app.view.hotkey);
    AppendMenuW(menu, MF_STRING, ID_OPEN, open_text);
    AppendMenuW(menu, MF_STRING, ID_SETTINGS, TR(L"Настройки…\tF9"));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, ID_EXIT, TR(L"Закрыть полку (значки вернутся на стол)"));
}

static void append_add_items(HMENU menu, int group)
{
    wchar_t text[80];
    StringCchPrintfW(text, ARRAYSIZE(text), TR(L"Добавить файл в «%s»…\tF7"), group_name(group));
    AppendMenuW(menu, MF_STRING, ID_ADD_FILE, text);
    StringCchPrintfW(text, ARRAYSIZE(text), TR(L"Добавить папку в «%s»…"), group_name(group));
    AppendMenuW(menu, MF_STRING, ID_ADD_FOLDER, text);
}

static void append_item_items(HMENU menu, const Item *item)
{
    AppendMenuW(menu, MF_STRING, ID_ITEM_OPEN, TR(L"Открыть\tEnter"));
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    for (int g = 0; g < GROUP_COUNT; g++) {
        wchar_t text[48];
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"В «%s»\tCtrl+%d"), group_name(g), g + 1);
        AppendMenuW(menu, MF_STRING, (UINT_PTR)(ID_MOVE_FIRST + g), text);
    }
    CheckMenuRadioItem(menu, ID_MOVE_FIRST, ID_MOVE_FIRST + GROUP_COUNT - 1,
                       (UINT)(ID_MOVE_FIRST + item->group), MF_BYCOMMAND);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    UINT file_only = items_is_file(item) ? 0 : MF_GRAYED;   /* у игры из Steam или Epic адрес, а не файл */
    AppendMenuW(menu, MF_STRING | file_only, ID_ITEM_LOCATE, TR(L"Показать в папке\tF6"));
    AppendMenuW(menu, MF_STRING | file_only, ID_ITEM_PROPS, TR(L"Свойства"));
    AppendMenuW(menu, MF_STRING, ID_ITEM_REMOVE, TR(L"Убрать с полки\tDel"));
}

static void append_row_items(HMENU menu, const Row *row)
{
    AppendMenuW(menu, MF_STRING, ID_ROW_OPEN, row->kind == ROW_CALC ? TR(L"Скопировать ответ\tEnter") : TR(L"Открыть\tEnter"));
    if (row->path[0])
        AppendMenuW(menu, MF_STRING, ID_ROW_LOCATE, TR(L"Показать в папке"));
    if (!row->path[0] && row->kind != ROW_SHELF)
        return;
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    for (int g = 0; g < GROUP_COUNT; g++) {
        wchar_t text[64];
        StringCchPrintfW(text, ARRAYSIZE(text), row->kind == ROW_SHELF ? TR(L"В «%s»\tCtrl+%d") : TR(L"На полку, в «%s»\tCtrl+%d"),
                         group_name(g), g + 1);
        AppendMenuW(menu, MF_STRING, (UINT_PTR)(ID_ROW_PIN_FIRST + g), text);
    }
}

/* ---------- Показать и выполнить ---------- */

static int run_menu(HMENU menu, POINT at)
{
    app.busy = TRUE;
    SetForegroundWindow(app.hwnd);  /* иначе меню у часов не закрывается щелчком мимо */
    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, app.hwnd, NULL);
    PostMessageW(app.hwnd, WM_NULL, 0, 0);
    app.busy = FALSE;
    DestroyMenu(menu);
    return cmd;
}

/* item — значок, о котором меню (может быть NULL), group — куда класть новое. */
static void run_command(int cmd, const Item *item, int group)
{
    if (cmd >= ID_MOVE_FIRST && cmd < ID_MOVE_FIRST + GROUP_COUNT) {
        action_move_item(item, cmd - ID_MOVE_FIRST);
        return;
    }
    switch (cmd) {
    case ID_OPEN:        shelf_show(); break;
    case ID_SETTINGS:    settings_page_open(); break;
    case ID_EXIT:        app_quit(TRUE); break;
    case ID_UPDATE_OPEN: app_update_open_window(); break;
    case ID_ITEM_OPEN:   action_open_item(item, NULL); break;
    case ID_ITEM_LOCATE: action_locate_item(item); break;
    case ID_ITEM_PROPS:  if (item) action_open_item(item, L"properties"); break;
    case ID_ITEM_REMOVE: action_remove_item(item); break;
    case ID_ADD_FILE:    action_add_to_shelf(FALSE, group); break;
    case ID_ADD_FOLDER:  action_add_to_shelf(TRUE, group); break;
    default: break;
    }
}

void menu_command(int id) { run_command(id, shelf_selected_item(), shelf_current_group()); }

void menu_tray(POINT screen)
{
    HMENU menu = CreatePopupMenu();
    append_main_items(menu);
    run_command(run_menu(menu, screen), NULL, -1);
}

/* Правая кнопка по найденному в поиске. */
static void row_menu(int pos, POINT screen)
{
    search_select(&app.search, pos);
    InvalidateRect(app.hwnd, NULL, FALSE);
    const Row *selected = search_selected(&app.search);
    if (!selected)
        return;
    Row row = *selected;                           /* копия: пока открыто меню, поиск может перестроиться */
    HMENU menu = CreatePopupMenu();
    append_row_items(menu, &row);
    int cmd = run_menu(menu, screen);
    if (cmd == ID_ROW_OPEN)
        action_open_row(&row);
    else if (cmd == ID_ROW_LOCATE)
        action_locate_path(row.path);
    else if (cmd >= ID_ROW_PIN_FIRST && cmd < ID_ROW_PIN_FIRST + GROUP_COUNT)
        action_pin_row(&row, cmd - ID_ROW_PIN_FIRST);
}

/* Правая кнопка внутри полки: по значку — меню значка, по найденному — его меню,
   по пустому месту или колонке — «добавить файл или папку» и общие пункты. */
void menu_context(POINT client)
{
    POINT screen = client;
    ClientToScreen(app.hwnd, &screen);
    Hit h = app.view.theme->hit(&app.view, client);

    if (h.kind == HIT_ROW) {
        row_menu(h.pos, screen);
        return;
    }
    HMENU menu = CreatePopupMenu();
    const Item *item = NULL;
    wchar_t path[MAX_PATH] = L"";                  /* о каком значке меню */
    if (h.kind == HIT_ITEM) {
        model_select(&app.view.model, h.pane, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        item = shelf_selected_item();
    }
    if (item) {
        StringCchCopyW(path, MAX_PATH, item->path);
        append_item_items(menu, item);
    } else {
        if (h.kind == HIT_PANE)
            model_select(&app.view.model, h.pane, app.view.model.pos);
        append_add_items(menu, shelf_current_group());
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        append_main_items(menu);
    }
    int cmd = run_menu(menu, screen);
    /* Пока меню было открыто, список могли заменить — ищем тот же значок заново, по пути. */
    run_command(cmd, shelf_find_item(path), shelf_current_group());
}
