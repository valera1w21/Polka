/* Что сделать со значком полки или найденным в поиске: открыть, показать
   в папке, перенести в другую группу, поставить на своё место, убрать,
   добавить своё. И действия из настроек и меню, которые меняют полку, —
   вплоть до «сохранить полку в файл» и «загрузить из файла». */
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include "app.h"
#include "groups.h"
#include "settings.h"
#include "prefs.h"
#include "hotkey.h"
#include "glazok.h"
#include "pick.h"
#include "tray.h"
#include "order.h"
#include "backup.h"
#include "settings_window.h"
#include "lang.h"

/* ---------- Открыть и показать ---------- */

void action_open_item(const Item *item, const wchar_t *verb)
{
    wchar_t path[MAX_PATH], folder[MAX_PATH] = L"";
    if (!item)
        return;
    StringCchCopyW(path, MAX_PATH, item->path);   /* дальше item не трогаем: список могут заменить */
    /* Как двойной щелчок в Проводнике: программа стартует «в своей папке». Иначе
       игра, запущенная прямо своим exe, не находит свои файлы рядом. У ярлыка с
       заданной рабочей папкой действует она. */
    if (items_is_file(item)) {
        StringCchCopyW(folder, MAX_PATH, path);
        PathRemoveFileSpecW(folder);
    }
    app_trace("open %ls", path);
    if (!verb)
        settings_recent_push(path);
    shelf_hide();

    SHELLEXECUTEINFOW sei = { .cbSize = sizeof sei };
    sei.fMask = verb ? SEE_MASK_INVOKEIDLIST : 0;
    sei.lpVerb = verb;
    sei.lpFile = path;
    sei.lpDirectory = folder[0] ? folder : NULL;
    sei.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&sei);                         /* при ошибке Windows сама покажет, что не так */
}

void action_locate_path(const wchar_t *path)
{
    if (!path || !path[0])
        return;
    PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(path);
    shelf_hide();
    if (pidl) {
        SHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
        ILFree(pidl);
    }
}

void action_locate_item(const Item *item)
{
    if (item && items_is_file(item))                /* у игры из Steam или Epic адрес, а не файл */
        action_locate_path(item->path);
}

static void copy_text(const wchar_t *text)
{
    size_t bytes = ((size_t)lstrlenW(text) + 1) * sizeof(wchar_t);
    if (!OpenClipboard(app.hwnd))
        return;
    EmptyClipboard();
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    void *p = mem ? GlobalLock(mem) : NULL;
    if (p) {
        CopyMemory(p, text, bytes);
        GlobalUnlock(mem);
        if (!SetClipboardData(CF_UNICODETEXT, mem))
            GlobalFree(mem);
    } else if (mem) {
        GlobalFree(mem);
    }
    CloseClipboard();
}

/* Открыть найденное: значок полки — как обычно, калькулятор — скопировать ответ,
   остальное (программа, файл, настройка Windows) — через ShellExecute. */
void action_open_row(const Row *row)
{
    wchar_t target[MAX_PATH * 2], folder[MAX_PATH] = L"", msg[160];
    if (!row)
        return;
    switch (row->kind) {
    case ROW_SHELF:
        action_open_item(shelf_find_item(row->target), NULL);   /* у строки с полки target — путь значка */
        return;
    case ROW_CALC:
        copy_text(row->target);
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Ответ %s скопирован — можно вставить Ctrl+V."), row->target);
        shelf_status(msg);
        return;
    case ROW_HEADER:
        return;
    default:
        StringCchCopyW(target, ARRAYSIZE(target), row->target);
        /* Найденный файл — как двойной щелчок в Проводнике: программа стартует
           «в своей папке», иначе не находит свои файлы рядом (как и значок полки). */
        if (row->kind == ROW_FILE && SUCCEEDED(StringCchCopyW(folder, MAX_PATH, row->target)))
            PathRemoveFileSpecW(folder);
        app_trace("open row %ls (in %ls)", target, folder);
        shelf_hide();
        ShellExecuteW(NULL, NULL, target, NULL, folder[0] ? folder : NULL, SW_SHOWNORMAL);
        return;
    }
}

void action_open_desktop_folder(void)
{
    PWSTR dir = NULL;
    shelf_hide();
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, NULL, &dir))) {
        ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
        CoTaskMemFree(dir);
    }
}

void action_open_glazok(void)
{
    shelf_hide();
    glazok_open(&app.items);
}

/* ---------- Перенести, закрепить, убрать ---------- */

void action_move_item(const Item *item, int group)
{
    wchar_t msg[200];
    if (!item || group < 0 || group >= GROUP_COUNT)
        return;
    if (item->source == SRC_NEW)                    /* свежее из Загрузок в группах не живёт — кладём на полку */
        items_pin(item->path, group);
    else
        items_set_group(item->path, group);
    StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"«%s» теперь в группе «%s»."), item->name, group_name(group));
    data_reload_items();                            /* значок переедет, когда придёт перечитанный список */
    shelf_status(msg);
}

/* Найденное — на полку: значок полки переносим в группу, файл или программу закрепляем. */
void action_pin_row(const Row *row, int group)
{
    wchar_t msg[260];
    if (!row || group < 0 || group >= GROUP_COUNT)
        return;
    if (row->kind == ROW_SHELF) {
        action_move_item(shelf_find_item(row->target), group);
        return;
    }
    if (!row->path[0]) {
        shelf_status(TR(L"Это нельзя положить на полку: у него нет файла на диске."));
        return;
    }
    StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"«%s» теперь на полке, в группе «%s»."), row->name, group_name(group));
    items_pin(row->path, group);
    data_reload_items();
    shelf_status(msg);
}

void action_remove_item(const Item *selected)
{
    wchar_t msg[260];
    if (!selected)
        return;
    Item item = *selected;                          /* копия: пока спрашиваем, список могут заменить */
    BOOL pinned = item.source == SRC_PIN;
    if (pinned) {
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Убрать «%s» с полки?\nСам файл или папка останутся на месте."), item.name);
        app.busy = TRUE;
        int answer = MessageBoxW(app.hwnd, msg, APP_NAME, MB_YESNO | MB_ICONQUESTION);
        app.busy = FALSE;
        if (answer != IDYES)
            return;
    }
    items_remove(&item);
    data_reload_items();
    StringCchPrintfW(msg, ARRAYSIZE(msg), pinned ? TR(L"«%s» убрано с полки.")
                     : TR(L"«%s» убрано с полки (файл на месте). Вернуть: F9 → «Вернуть значки»."), item.name);
    shelf_status(msg);
}

void action_unhide_all(void)
{
    items_unhide_all();
    data_reload_items();                                 /* сразу, даже если полка закрыта */
}

void action_add_to_shelf(BOOL folder, int group)
{
    wchar_t path[MAX_PATH], title[80], msg[300];
    StringCchPrintfW(title, ARRAYSIZE(title), folder ? TR(L"Папка в группу «%s»") : TR(L"Файл в группу «%s»"), group_name(group));
    shelf_hide();
    app.busy = TRUE;
    BOOL picked = folder ? pick_folder(app.hwnd, title, path)
                         : pick_file(app.hwnd, title, TR(L"Программы, ярлыки и файлы\0*.*\0"), TRUE, path);
    app.busy = FALSE;
    if (!picked)
        return;
    items_pin(path, group);
    shelf_show();
    StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Добавлено в «%s»: %s"), group_name(group), path);
    shelf_status(msg);
}

/* Файлы и папки, которые притащили мышью из Проводника. */
void action_add_files(const wchar_t (*paths)[MAX_PATH], int count, int group)
{
    wchar_t msg[300];
    if (count <= 0)
        return;
    BOOL chosen = group >= 0 && group < GROUP_COUNT;
    for (int i = 0; i < count; i++)
        items_pin(paths[i], chosen ? group : PIN_AUTO);
    data_reload_items();
    if (count > 1)
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"На полку положено: %d. Сами файлы остались где лежали."), count);
    else if (chosen)
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"«%s» теперь на полке, в группе «%s»."), PathFindFileNameW(paths[0]), group_name(group));
    else
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"«%s» теперь на полке."), PathFindFileNameW(paths[0]));
    shelf_status(msg);
}

/* ---------- Своё место значка ---------- */

void action_place_item(const Item *item, int group, const wchar_t *before)
{
    wchar_t path[MAX_PATH], before_path[MAX_PATH] = L"", name[128], msg[240];
    if (!item || group < 0 || group >= GROUP_COUNT)
        return;
    /* Копии: список сейчас пересортируется, и указатели на его значки станут чужими. */
    StringCchCopyW(path, MAX_PATH, item->path);
    StringCchCopyW(name, ARRAYSIZE(name), item->name);
    if (before)
        StringCchCopyW(before_path, MAX_PATH, before);
    BOOL fresh = item->source == SRC_NEW, regrouped = fresh || item->group != group;

    if (fresh)
        items_pin(path, group);                     /* свежее из Загрузок — сначала на полку */
    else if (regrouped)
        items_set_group(path, group);
    order_place(&app.items, path, group, before_path);
    items_sort(&app.items);
    shelf_items_resorted(path);                     /* новый порядок — на экране сразу */
    data_items_edited();                            /* и сверка с диском в фоне */
    if (regrouped) {
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"«%s» теперь в группе «%s»."), name, group_name(group));
        shelf_status(msg);
    }
}

void action_shift_selected(int dx, int dy)
{
    const Model *m = &app.view.model;
    const Item *item = shelf_selected_item();
    int group = shelf_pane_group(m->pane), n = m->count[m->pane];
    if (!item || app.view.search)
        return;
    if (group < 0 || item->source == SRC_NEW) {
        shelf_status(item->source == SRC_NEW
                     ? TR(L"Свежее из Загрузок стоит по времени. Оставить его на полке — Ctrl+1, 2 или 3.")
                     : TR(L"Своё место у значка — внутри группы: открой «Игры», «Код» или «Остальное»."));
        return;
    }
    int first = 0;                                  /* свежее из Загрузок стоит в колонке сверху — выше него не встать */
    while (first < n && app.items.items[m->idx[m->pane][first]].source == SRC_NEW)
        first++;
    int to = m->pos + dx + dy * app.view.theme->per_row(&app.view);
    to = to < first ? first : to > n - 1 ? n - 1 : to;
    if (to == m->pos)
        return;
    /* Встать на место to: перед тем, кто там сейчас (если идём к началу), или перед следующим за ним. */
    int next = to > m->pos ? to + 1 : to;
    action_place_item(item, group, next < n ? app.items.items[m->idx[m->pane][next]].path : NULL);
}

void action_reset_order(void)
{
    if (MessageBoxW(settings_window_hwnd(), TR(L"Забыть свой порядок значков?\n"
                    L"В каждой группе они снова встанут по алфавиту."), APP_NAME,
                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    order_reset();
    data_reload_items();
}

/* ---------- Настройки, которые меняют полку ---------- */

/* Чьё окно «выбрать файл»: если открыты настройки — их (оттуда и спросили; когда
   окно выбора закроется, клавиатура вернётся туда же), иначе — полки. */
static HWND dialog_owner(void)
{
    HWND settings = settings_window_hwnd();
    return settings ? settings : app.hwnd;
}

void action_choose_classic_icons(void)
{
    wchar_t path[MAX_PATH];
    shelf_hide();
    app.busy = TRUE;
    BOOL picked = pick_file(dialog_owner(), TR(L"Файл со значками для вида «Классика» (например, shell32.dll от Windows 98)"),
                            TR(L"Файлы со значками (*.dll, *.mun, *.exe, *.icl)\0*.dll;*.mun;*.exe;*.icl\0Все файлы\0*.*\0"),
                            FALSE, path);
    if (picked && ExtractIconExW(path, -1, NULL, NULL, 0) < 30) {
        /* В Windows 10/11 у shell32.dll значков нет — они в SystemResources\shell32.dll.mun. */
        MessageBoxW(dialog_owner(), TR(L"В этом файле нет нужных значков.\n\n"
                    L"В Windows 10 и 11 значки shell32 лежат не в самом shell32.dll, а в\n"
                    L"C:\\Windows\\SystemResources\\shell32.dll.mun (но они уже современные).\n"
                    L"Значки Windows 95 — в shell32.dll от самой Windows 95 или 98."),
                    APP_NAME, MB_ICONINFORMATION);
        picked = FALSE;
    }
    app.busy = FALSE;
    if (picked) {
        pref_set_text(TEXT_CLASSIC_ICONS, path);
        shelf_reload_theme();
    }
}

void action_reset_classic_icons(void)
{
    pref_set_text(TEXT_CLASSIC_ICONS, NULL);
    shelf_reload_theme();
}

void action_add_search_dir(void)
{
    wchar_t path[MAX_PATH], msg[MAX_PATH + 64];
    app.busy = TRUE;
    BOOL picked = pick_folder(dialog_owner(), TR(L"Где ещё искать файлы"), path);
    app.busy = FALSE;
    if (!picked)
        return;
    search_dirs_add(path);
    data_search_dirs_changed();
    StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Теперь ищу и в %s"), path);
    shelf_status(msg);
}

void action_remove_search_dir(int index)
{
    wchar_t msg[MAX_PATH + 64];
    if (index < 0 || index >= app.search_dirs.count)
        return;
    StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Больше не ищу в %s"), app.search_dirs.path[index]);
    search_dirs_remove(app.search_dirs.path[index]);
    data_search_dirs_changed();
    shelf_status(msg);
}

void action_set_hotkey(DWORD index)
{
    pref_set(PREF_HOTKEY, index);
    app_hotkey_apply();
    app_tray_tip();
    if (app.view.hotkey_busy) {
        wchar_t msg[160];
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"%s уже занято другой программой. Выбери другое сочетание."), app.view.hotkey);
        tray_note(TR(L"Горячая клавиша занята"), msg);
    }
    InvalidateRect(app.hwnd, NULL, FALSE);
}

void action_toggle_hide_icons(void)
{
    pref_toggle(PREF_HIDE_ICONS);
    app.desktop_tries = 0;
    app_desktop_apply();
}

void action_show_help(void)
{
    app.busy = TRUE;
    MessageBoxW(app.hwnd,
                TR(L"Стрелки — выбор значка, Tab — следующая группа\n"
                L"Enter — запустить, Esc — стереть поиск / закрыть полку\n"
                L"Просто печатай — это поиск, Backspace — стереть букву\n\n"
                L"F1 — эта справка          F2 — сменить вид\n"
                L"F3 — очистить поиск       F4 — перенести в следующую группу\n"
                L"F5 — запустить            F6 — показать в папке\n"
                L"F7 — добавить файл        F8 или Del — убрать с полки\n"
                L"F9 — настройки            F10 — спрятать полку\n"
                L"Ctrl+1 / 2 / 3 — перенести в Игры / Код / Остальное\n"
                L"Ctrl+стрелки — переставить значок среди соседей\n\n"
                L"Мышью: значок можно перетащить на другое место или в другую группу,\n"
                L"а файл или папку из Проводника — прямо на полку."),
                TR(L"Полка — клавиши"), MB_ICONINFORMATION);
    app.busy = FALSE;
}

/* ---------- Полка в файл и обратно ---------- */

#define BACKUP_FILTER TR(L"Сохранённая полка (*.polka)\0*.polka\0Все файлы\0*.*\0")

void action_backup_save(void)
{
    wchar_t file[MAX_PATH], msg[MAX_PATH + 120];
    app.busy = TRUE;
    BOOL picked = pick_save_file(settings_window_hwnd(), TR(L"Сохранить полку в файл"), BACKUP_FILTER, TR(L"Моя полка"), L"polka", file);
    app.busy = FALSE;
    if (!picked)
        return;
    if (backup_save(file)) {
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Полка сохранена в файл:\n%s\n\n"
                         L"В нём группы, свой порядок, свои значки и настройки. Положи его туда, где он "
                         L"переживёт переустановку Windows: на другой диск, флешку или в облако."), file);
        MessageBoxW(settings_window_hwnd(), msg, APP_NAME, MB_ICONINFORMATION);
    } else {
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Не получилось записать файл:\n%s\n\nВыбери другую папку."), file);
        MessageBoxW(settings_window_hwnd(), msg, APP_NAME, MB_ICONWARNING);
    }
}

void action_backup_load(void)
{
    wchar_t file[MAX_PATH], msg[600], skipped[120] = L"";
    BackupReport r;
    app.busy = TRUE;
    BOOL picked = pick_file(settings_window_hwnd(), TR(L"Загрузить полку из файла"), BACKUP_FILTER, FALSE, file) &&
                  MessageBoxW(settings_window_hwnd(),
                              TR(L"Загрузить полку из этого файла?\n\n"
                              L"Нынешние группы, свой порядок, свои значки и настройки заменятся теми, что в файле. "
                              L"Сами программы и файлы на компьютере не трогаются.\n\n"
                              L"Хочешь сначала сохранить нынешнюю полку — нажми «Нет» и выбери «Сохранить полку в файл»."),
                              APP_NAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
    app.busy = FALSE;
    if (!picked)
        return;
    switch (backup_load(file, &r)) {
    case BACKUP_OK:
        app_reload_prefs();
        if (r.skipped)
            StringCchPrintfW(skipped, ARRAYSIZE(skipped),
                             TR(L"\n\nПропущено строк: %d (сетевые пути и то, что не удалось понять)."), r.skipped);
        StringCchPrintfW(msg, ARRAYSIZE(msg), TR(L"Полка загружена из файла.\n\n"
                         L"Своих значков: %d\nПереносов между группами: %d\nЗначков со своим местом: %d\n"
                         L"Убранных значков: %d\nПапок для поиска: %d\nНастроек: %d%s"),
                         r.pins, r.groups, r.ordered, r.hidden, r.folders, r.settings, skipped);
        MessageBoxW(settings_window_hwnd(), msg, APP_NAME, MB_ICONINFORMATION);
        break;
    case BACKUP_NEWER:
        MessageBoxW(settings_window_hwnd(), TR(L"Этот файл сохранён более новой Полкой.\nСначала обнови Полку, потом загрузи его."),
                    APP_NAME, MB_ICONWARNING);
        break;
    case BACKUP_NOT_OURS:
        MessageBoxW(settings_window_hwnd(), TR(L"Это не сохранённая полка.\nНужен файл, который сделала кнопка «Сохранить полку в файл»."),
                    APP_NAME, MB_ICONWARNING);
        break;
    default:
        MessageBoxW(settings_window_hwnd(), TR(L"Не получилось прочитать файл."), APP_NAME, MB_ICONWARNING);
        break;
    }
}
