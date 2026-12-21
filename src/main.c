/* «Полка» 1.2 — чистый рабочий стол, а программы под рукой.
   По горячей клавише или если задержать мышь в углу экрана выезжает окно
   с группами Игры, Код, Остальное. Значки берутся с рабочего стола, из
   библиотеки Steam и из своих файлов/папок. Три вида: основной, Классика, DOS.

   Чего программа НЕ делает: не внедряется в чужие процессы, не ставит хуков
   на клавиатуру и мышь, не открывает чужие процессы, не требует прав
   администратора, не трогает файлы на столе. Поэтому античитам она не мешает. */
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <commdlg.h>
#include <commctrl.h>
#include <strsafe.h>
#include "groups.h"
#include "items.h"
#include "model.h"
#include "view.h"
#include "trigger.h"
#include "desktop.h"
#include "settings.h"
#include "search.h"
#include "apps.h"
#include "filesearch.h"
#include "update.h"
#include "update_window.h"
#include "version.h"
#include "settings_window.h"
#include "steam.h"
#include "sysdll.h"

#define APP_NAME     L"Полка"
#define WINDOW_CLASS L"Polka.Shelf"
#define MUTEX_NAME   L"Local\\Polka.Running"

/* Имена настроек в HKCU\Software\Polka. */
#define SET_CORNER     L"Corner"
#define SET_HIDE_ICONS L"HideDesktopIcons"
#define SET_WELCOMED   L"Welcomed"
#define SET_THEME      L"Theme"
#define SET_HOTKEY     L"Hotkey"
#define SET_ICON_SIZE      L"IconSize"              /* основной вид: 0 маленькие, 1 обычные, 2 крупные */
#define SET_GAME_PICTURES  L"GamePictures"          /* 0 — чёткие (обложка вместо мелкого значка), 1 — значки Steam */
#define SET_CORNER_DELAY   L"CornerDelay"           /* 0 быстро, 1 обычно, 2 медленно */
#define SET_SEARCH_CALC    L"SearchCalculator"      /* 1 — калькулятор в поиске */
#define SET_SEARCH_WINSET  L"SearchWindowsSettings" /* 1 — раздел «Настройки Windows» в поиске */

enum {
    WM_APP_TRAY = WM_APP + 1, WM_APP_SHOW = WM_APP + 2, WM_APP_FILES = WM_APP + 3,
    WM_APP_UPDATE = WM_APP + 4,           /* ответ GitHub: есть ли новая версия */
    WM_APP_UPDATE_PROGRESS = WM_APP + 5,  /* проценты загрузки */
    WM_APP_UPDATE_DONE = WM_APP + 6,      /* установка закончилась */
    WM_APP_UPDATE_UI = WM_APP + 7,        /* что нажали в окне обновления */
    WM_APP_SETTINGS = WM_APP + 8,         /* что нажали в окне настроек */
};
enum { TIMER_CORNER = 1, TIMER_DESKTOP = 2, TIMER_STATUS = 3, TIMER_FILES = 4, TIMER_UPDATE = 5, TIMER_PULSE = 6 };

#define PULSE_FRAME_MS 15     /* вспышка после щелчка: кадр раз в 15 мс */
#define PULSE_STEP     40     /* яркость 255 → 0 за ~7 кадров, это около 0,1 с */
enum { AFTER_NONE, AFTER_OPEN_ITEM, AFTER_OPEN_ROW };

#define UPDATE_FIRST_CHECK_MS  (30 * 1000)           /* первый раз — через полминуты после запуска */
#define UPDATE_EVERY_MS        (6 * 60 * 60 * 1000)  /* потом раз в 6 часов */
enum { HOTKEY_ID = 1, TRAY_ID = 1 };
enum {
    ID_OPEN = 100, ID_HIDE_ICONS, ID_AUTOSTART, ID_DESKTOP_FOLDER, ID_UNHIDE, ID_EXIT,
    ID_CORNER_FIRST = 120,                       /* + Corner */
    ID_THEME_FIRST = 130,                        /* + номер вида */
    ID_HOTKEY_FIRST = 140,                       /* + номер сочетания */
    ID_ITEM_OPEN = 160, ID_ITEM_LOCATE, ID_ITEM_PROPS, ID_ITEM_REMOVE,
    ID_MOVE_FIRST = 170,                         /* + группа */
    ID_ADD_FILE = 180, ID_ADD_FOLDER,
    ID_CLASSIC_ICONS_FILE = 190, ID_CLASSIC_ICONS_OWN,
    ID_ROW_OPEN = 200, ID_ROW_LOCATE, ID_ROW_PIN_FIRST,           /* + группа */
    ID_SEARCH_DIR_ADD = 210, ID_SEARCH_DIR_FIRST,                 /* + номер папки: убрать */
    ID_UPDATE_OPEN = 230, ID_UPDATE_CHECK, ID_UPDATE_AUTO,
    ID_SETTINGS = 240,
};

static const Theme *const kThemes[] = { &THEME_MAIN, &THEME_CLASSIC, &THEME_DOS };
#define THEME_COUNT 3

/* Горячие клавиши на выбор. Alt+` — клавиша под Esc (там, где «ё»). */
static const struct { UINT mods; UINT vk; const wchar_t *label; } kHotkeys[] = {
    { MOD_ALT, VK_OEM_3, L"Alt+`" },
    { MOD_CONTROL | MOD_ALT, VK_SPACE, L"Ctrl+Alt+Пробел" },
    { MOD_CONTROL | MOD_WIN | MOD_ALT, VK_SPACE, L"Ctrl+Win+Alt+Пробел" },
    { 0, 0, L"Без горячей клавиши" },
};
#define HOTKEY_COUNT 4

typedef struct {
    HINSTANCE   inst;
    HWND        hwnd;
    HICON       tray_icon;
    UINT        msg_taskbar_created;  /* Проводник перезапустился — значок у часов пропал */
    View        view;
    ItemList    items;
    CornerState corner;
    Corner      corner_setting;
    int         theme_index;
    BOOL        visible;
    BOOL        busy;                 /* открыто наше меню или диалог */
    Search      search;               /* результаты поиска по разделам */
    AppList     apps;                 /* все программы (как в «Пуске»), читаются при первом поиске */
    BOOL        apps_loaded;
    FileResults *files;               /* последний ответ поиска файлов */
    LONG        files_gen;            /* номер запроса — чтобы выбросить устаревшие ответы */
    BOOL        files_pending;
    wchar_t     search_dirs[FILESEARCH_DIRS_MAX][MAX_PATH];   /* свои папки для поиска файлов */
    UpdateInfo *update;               /* найденная новая версия (NULL — нет) */
    BOOL        update_manual;        /* проверку запустили из меню — сказать результат */
    BOOL        balloon_is_update;    /* последняя подсказка у часов — про обновление */
    int         after;                /* AFTER_*: что сделать, когда вспышка погаснет */
    int         unhidden_note;        /* сколько значков только что вернули (для окна настроек) */
    int         after_item;           /* номер в app.items */
    Row         after_row;            /* копия строки поиска (поиск может перестроиться) */
    int         search_dir_count;
    DWORD       hidden_at;            /* когда полка спряталась (GetTickCount) */
    int         desktop_tries;
} App;

static App app;

#ifdef POLKA_TEST
#include <stdio.h>
static void trace(const char *what)
{
    FILE *f = fopen("polka-trace.txt", "a");
    if (f) { fprintf(f, "%lu %s\n", GetTickCount(), what); fclose(f); }
}
#else
#define trace(what) ((void)0)
#endif

static void shelf_show(void);
static void shelf_hide(void);
static void launch_selected(void);
static void settings_open(void);
static void settings_refresh(void);

/* ---------- Значок у часов ---------- */

static void tray_fill(NOTIFYICONDATAW *nid)
{
    ZeroMemory(nid, sizeof *nid);
    nid->cbSize = sizeof *nid;
    nid->hWnd = app.hwnd;
    nid->uID = TRAY_ID;
}

static void tray_update(DWORD action)
{
    NOTIFYICONDATAW nid;
    tray_fill(&nid);
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = app.tray_icon;
    /* Подсказка у часов: версия и чем открыть — «Полка 1.2.1 — Alt+`». */
    if (app.view.hotkey[0] && !app.view.hotkey_busy)
        StringCchPrintfW(nid.szTip, ARRAYSIZE(nid.szTip), L"Полка %s — %s", POLKA_VERSION, app.view.hotkey);
    else
        StringCchPrintfW(nid.szTip, ARRAYSIZE(nid.szTip), L"Полка %s", POLKA_VERSION);
    Shell_NotifyIconW(action, &nid);
}

static void tray_remove(void)
{
    NOTIFYICONDATAW nid;
    tray_fill(&nid);
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void tray_balloon(const wchar_t *title, const wchar_t *text)
{
    app.balloon_is_update = FALSE;
    NOTIFYICONDATAW nid;
    tray_fill(&nid);
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    StringCchCopyW(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), title);
    StringCchCopyW(nid.szInfo, ARRAYSIZE(nid.szInfo), text);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

/* ---------- Горячая клавиша ---------- */

static void hotkey_apply(void)
{
    DWORD i = settings_get(SET_HOTKEY, 0);
    if (i >= HOTKEY_COUNT)
        i = 0;
    UnregisterHotKey(app.hwnd, HOTKEY_ID);
    app.view.hotkey[0] = 0;
    app.view.hotkey_busy = FALSE;
    if (kHotkeys[i].vk) {
        StringCchCopyW(app.view.hotkey, ARRAYSIZE(app.view.hotkey), kHotkeys[i].label);
        app.view.hotkey_busy = !RegisterHotKey(app.hwnd, HOTKEY_ID, kHotkeys[i].mods | MOD_NOREPEAT, kHotkeys[i].vk);
    }
}

/* ---------- Сообщение внизу полки (гаснет через 4 секунды) ---------- */

static void set_status(const wchar_t *text)
{
    StringCchCopyW(app.view.status, ARRAYSIZE(app.view.status), text);
    SetTimer(app.hwnd, TIMER_STATUS, 4000, NULL);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* ---------- Значки рабочего стола ---------- */

/* Ставит значки стола как в настройке. Сразу после входа в систему стола
   Проводника ещё может не быть — тогда пробуем ещё раз каждые 2 секунды. */
static void desktop_apply(void)
{
    BOOL hide = settings_get(SET_HIDE_ICONS, 1) != 0;
    if (desktop_icons_show(!hide) || ++app.desktop_tries >= 30) {
        KillTimer(app.hwnd, TIMER_DESKTOP);
        return;
    }
    SetTimer(app.hwnd, TIMER_DESKTOP, 2000, NULL);
}

static void desktop_restore(void)
{
    if (settings_get(SET_HIDE_ICONS, 1))
        desktop_icons_show(TRUE);
}

/* ---------- Модель и раскладка ---------- */

/* Результаты поиска по разделам (если что-то набрано), иначе обычная полка. */
static void search_refresh(void)
{
    const wchar_t *q = app.view.model.query;
    if (!q[0]) {
        app.view.search = NULL;
        return;
    }
    if (!app.apps_loaded) {           /* список программ читаем один раз за открытие полки */
        apps_load(&app.apps);
        app.apps_loaded = TRUE;
    }
    search_build(&app.search, q, &app.items, &app.apps, app.files, app.files_pending);
    app.view.search = &app.search;
    search_ensure_visible(&app.search, app.view.theme->result_rows(&app.view));
}

static void rebuild(void)
{
    static wchar_t recent[RECENT_MAX][MAX_PATH];
    int n = settings_recent_get(recent, RECENT_MAX);
    model_build(&app.view.model, &app.items, recent, n);
    model_ensure_visible(&app.view.model, app.view.theme->per_row(&app.view), app.view.theme->rows(&app.view));
    search_refresh();
    InvalidateRect(app.hwnd, NULL, FALSE);
}

/* Изменилась строка поиска: старые найденные файлы выбрасываем, а новый поиск
   файлов запускаем через четверть секунды — пока человек печатает, не дёргаем. */
static void query_changed(void)
{
    free(app.files);
    app.files = NULL;
    app.files_gen++;
    app.files_pending = app.view.model.query[0] != 0;
    app.search.scroll = 0;
    app.search.sel = -1;
    KillTimer(app.hwnd, TIMER_FILES);
    if (app.files_pending)
        SetTimer(app.hwnd, TIMER_FILES, 250, NULL);
    rebuild();
}

/* ---------- Свои папки для поиска файлов (диск D:, папка с проектами...) ---------- */

static void collect_search_dir(const wchar_t *name, DWORD value, void *ctx)
{
    (void)value; (void)ctx;
    if (app.search_dir_count < FILESEARCH_DIRS_MAX)
        StringCchCopyW(app.search_dirs[app.search_dir_count++], MAX_PATH, name);
}

static void load_search_dirs(void)
{
    app.search_dir_count = 0;
    settings_sub_enum(SUB_SEARCH_DIRS, collect_search_dir, NULL);
}

static void start_file_search(void)
{
    KillTimer(app.hwnd, TIMER_FILES);
    if (!app.files_pending || !app.view.model.query[0])
        return;
    if (!filesearch_start(app.hwnd, WM_APP_FILES, app.view.model.query, app.files_gen,
                          (const wchar_t (*)[MAX_PATH])app.search_dirs, app.search_dir_count))
        SetTimer(app.hwnd, TIMER_FILES, 150, NULL);   /* прошлый поиск ещё идёт — чуть позже */
}

static void on_files_found(WPARAM gen, LPARAM lp)
{
    FileResults *res = (FileResults *)lp;
    if ((LONG)gen != app.files_gen || !app.view.model.query[0]) {
        free(res);
        return;
    }
    for (int i = 0; i < res->count; i++) {
        SHFILEINFOW info = { 0 };
        res->files[i].icon = SHGetFileInfoW(res->files[i].path, 0, &info, sizeof info, SHGFI_SYSICONINDEX)
                                 ? info.iIcon : -1;
    }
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

/* Вид DOS рисуется целыми точками: на экране от 1300x820 — вдвое крупнее. */
static int dos_scale_for(const RECT *work)
{
    return (work->right - work->left >= 1300 && work->bottom - work->top >= 820) ? 2 : 1;
}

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

static void set_theme(int index)
{
    if (index < 0 || index >= THEME_COUNT)
        index = 0;
    const Theme *next = kThemes[index];
    if (app.view.theme) {
        app.view.theme->close(&app.view);
        if (app.view.theme->mode != next->mode) {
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
    update_window_set_style(index);   /* окна обновления и настроек — в том же виде (индексы совпадают) */
    settings_refresh();
    app.view.theme->open(&app.view);
    settings_set(SET_THEME, (DWORD)index);
    if (app.visible) {
        rebuild();
        place_window();
    }
}

/* ---------- Показ и прятание полки ---------- */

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

static void shelf_show(void)
{
    items_scan(&app.items);           /* стол, свои файлы и Steam могли поменяться */
    app.view.hover = -1;
    app.view.status[0] = 0;
    model_clear_query(&app.view.model);
    ZeroMemory(app.view.model.scroll, sizeof app.view.model.scroll);
    app.apps_loaded = FALSE;
    load_search_dirs();
    app.visible = TRUE;
    query_changed();
    if (app.update) {
        wchar_t hint[128];
        StringCchPrintfW(hint, ARRAYSIZE(hint), L"Есть обновление %s — правая кнопка по значку у часов", app.update->version);
        set_status(hint);
    }
    place_window();
    InvalidateRect(app.hwnd, NULL, FALSE);
    bring_to_front(app.hwnd);
    trace("show");
}

static void shelf_hide(void)
{
    if (!app.visible)
        return;
    trace("hide");
    app.visible = FALSE;
    app.hidden_at = GetTickCount();
    ShowWindow(app.hwnd, SW_HIDE);
}

static void shelf_toggle(void)
{
    if (app.visible)
        shelf_hide();
    else
        shelf_show();
}

/* ---------- Действия со значками ---------- */

static const Item *selected_item(void)
{
    int i = model_selected(&app.view.model);
    return i >= 0 ? &app.items.items[i] : NULL;
}

/* В какую группу класть новое: колонка, на которой стоим. */
static int current_group(void)
{
    const Model *m = &app.view.model;
    if (m->mode == PANES_GROUPS)
        return m->pane;
    if (m->pane >= TAB_GAMES && m->pane <= TAB_OTHER)
        return m->pane - TAB_GAMES;
    const Item *it = selected_item();
    return it ? it->group : GROUP_OTHER;
}

static void open_item(const Item *item, const wchar_t *verb)
{
    wchar_t path[MAX_PATH];
    if (!item)
        return;
    StringCchCopyW(path, MAX_PATH, item->path);
    if (!verb)
        settings_recent_push(path);
    shelf_hide();

    SHELLEXECUTEINFOW sei = { .cbSize = sizeof sei };
    sei.fMask = verb ? SEE_MASK_INVOKEIDLIST : 0;
    sei.lpVerb = verb;
    sei.lpFile = path;
    sei.nShow = SW_SHOWNORMAL;
    ShellExecuteExW(&sei);   /* при ошибке Windows сама покажет, что не так */
}

static void locate_item(const Item *item)
{
    if (!item || item->source == SRC_STEAM)
        return;
    PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(item->path);
    shelf_hide();
    if (pidl) {
        SHOpenFolderAndSelectItems(pidl, 0, NULL, 0);
        ILFree(pidl);
    }
}

static void locate_path(const wchar_t *path)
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

static void move_item(const Item *item, int group);

/* Открыть найденное: значок полки — как обычно, калькулятор — скопировать ответ,
   остальное (программа, файл, настройка Windows) — через ShellExecute. */
static void open_row(const Row *row)
{
    wchar_t target[MAX_PATH * 2], msg[160];
    if (!row)
        return;
    switch (row->kind) {
    case ROW_SHELF:
        if (row->item >= 0 && row->item < app.items.count)
            open_item(&app.items.items[row->item], NULL);
        return;
    case ROW_CALC:
        copy_text(row->target);
        StringCchPrintfW(msg, 160, L"Ответ %s скопирован — можно вставить Ctrl+V.", row->target);
        set_status(msg);
        return;
    case ROW_HEADER:
        return;
    default:
        StringCchCopyW(target, ARRAYSIZE(target), row->target);
        shelf_hide();
        ShellExecuteW(NULL, NULL, target, NULL, NULL, SW_SHOWNORMAL);
        return;
    }
}

/* Найденное — на полку: значок полки переносим в группу, файл/программу закрепляем. */
static void pin_row(const Row *row, int group)
{
    wchar_t msg[260];
    if (!row || group < 0 || group >= GROUP_COUNT)
        return;
    if (row->kind == ROW_SHELF) {
        if (row->item >= 0 && row->item < app.items.count)
            move_item(&app.items.items[row->item], group);
        return;
    }
    if (!row->path[0]) {
        set_status(L"Это нельзя положить на полку: у него нет файла на диске.");
        return;
    }
    StringCchPrintfW(msg, 260, L"«%s» теперь на полке, в группе «%s».", row->name, group_name(group));
    items_pin(row->path, group);
    items_scan(&app.items);
    rebuild();
    set_status(msg);
}

static void move_item(const Item *item, int group)
{
    if (!item || group < 0 || group >= GROUP_COUNT)
        return;
    wchar_t msg[200];
    items_set_group(item->path, group);
    StringCchPrintfW(msg, 200, L"«%s» теперь в группе «%s».", item->name, group_name(group));
    items_scan(&app.items);
    rebuild();
    set_status(msg);
}

static void remove_item(const Item *item)
{
    wchar_t msg[260], name[128];
    if (!item)
        return;
    StringCchCopyW(name, 128, item->name);
    BOOL pinned = item->source == SRC_PIN;  /* после items_scan указатель item уже о другом */
    if (pinned) {
        StringCchPrintfW(msg, 260, L"Убрать «%s» с полки?\nСам файл или папка останутся на месте.", name);
        app.busy = TRUE;
        int answer = MessageBoxW(app.hwnd, msg, APP_NAME, MB_YESNO | MB_ICONQUESTION);
        app.busy = FALSE;
        if (answer != IDYES)
            return;
    }
    items_remove(item);
    items_scan(&app.items);
    rebuild();
    StringCchPrintfW(msg, 260, pinned ? L"«%s» убрано с полки."
                     : L"«%s» убрано с полки (файл на месте). Вернуть: меню → «Вернуть убранные значки».", name);
    set_status(msg);
}

static BOOL pick_file(wchar_t *out, const wchar_t *title)
{
    OPENFILENAMEW ofn = { .lStructSize = sizeof ofn };
    out[0] = 0;
    ofn.hwndOwner = app.hwnd;
    ofn.lpstrFilter = L"Программы, ярлыки и файлы\0*.*\0";
    ofn.lpstrFile = out;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    /* NODEREFERENCELINKS: если выбрали ярлык, берём сам ярлык, а не то, куда он ведёт. */
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NODEREFERENCELINKS | OFN_HIDEREADONLY;
    return GetOpenFileNameW(&ofn);
}

static BOOL pick_folder(wchar_t *out, const wchar_t *title)
{
    IFileOpenDialog *dlg = NULL;
    IShellItem *result = NULL;
    PWSTR path = NULL;
    BOOL ok = FALSE;
    DWORD opts = 0;

    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IFileOpenDialog, (void **)&dlg)))
        return FALSE;
    IFileOpenDialog_GetOptions(dlg, &opts);
    IFileOpenDialog_SetOptions(dlg, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    IFileOpenDialog_SetTitle(dlg, title);
    if (SUCCEEDED(IFileOpenDialog_Show(dlg, app.hwnd)) &&
        SUCCEEDED(IFileOpenDialog_GetResult(dlg, &result)) &&
        SUCCEEDED(IShellItem_GetDisplayName(result, SIGDN_FILESYSPATH, &path))) {
        ok = SUCCEEDED(StringCchCopyW(out, MAX_PATH, path));
        CoTaskMemFree(path);
    }
    if (result)
        IShellItem_Release(result);
    IFileOpenDialog_Release(dlg);
    return ok;
}

static void add_to_shelf(BOOL folder, int group)
{
    wchar_t path[MAX_PATH], title[80], msg[300];
    StringCchPrintfW(title, 80, folder ? L"Папка в группу «%s»" : L"Файл в группу «%s»", group_name(group));
    shelf_hide();
    app.busy = TRUE;
    BOOL picked = folder ? pick_folder(path, title) : pick_file(path, title);
    app.busy = FALSE;
    if (!picked)
        return;
    items_pin(path, group);
    shelf_show();
    StringCchPrintfW(msg, 300, L"Добавлено в «%s»: %s", group_name(group), path);
    set_status(msg);
}

/* Обновить вид, если он уже открыт (например, сменились значки Классики). */
static void reload_theme(void)
{
    app.view.theme->close(&app.view);
    app.view.theme->open(&app.view);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

static void choose_classic_icons(void)
{
    wchar_t path[MAX_PATH] = L"";
    OPENFILENAMEW ofn = { .lStructSize = sizeof ofn };
    ofn.hwndOwner = app.hwnd;
    ofn.lpstrFilter = L"Файлы со значками (*.dll, *.mun, *.exe, *.icl)\0*.dll;*.mun;*.exe;*.icl\0Все файлы\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Файл со значками для вида «Классика» (например, shell32.dll от Windows 98)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    shelf_hide();
    app.busy = TRUE;
    BOOL picked = GetOpenFileNameW(&ofn);
    if (picked && ExtractIconExW(path, -1, NULL, NULL, 0) < 30) {
        /* В Windows 10/11 у shell32.dll значков нет — они в SystemResources\shell32.dll.mun. */
        MessageBoxW(NULL, L"В этом файле нет нужных значков.\n\n"
                    L"В Windows 10 и 11 значки shell32 лежат не в самом shell32.dll, а в\n"
                    L"C:\\Windows\\SystemResources\\shell32.dll.mun (но они уже современные).\n"
                    L"Значки Windows 95 — в shell32.dll от самой Windows 95 или 98.",
                    APP_NAME, MB_ICONINFORMATION);
        picked = FALSE;
    }
    app.busy = FALSE;
    if (picked) {
        settings_set_text(SET_CLASSIC_ICONS, path);
        reload_theme();
    }
}

static void open_desktop_folder(void)
{
    PWSTR dir = NULL;
    shelf_hide();
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Desktop, 0, NULL, &dir))) {
        ShellExecuteW(NULL, L"open", dir, NULL, NULL, SW_SHOWNORMAL);
        CoTaskMemFree(dir);
    }
}

static void show_help(void)
{
    app.busy = TRUE;
    MessageBoxW(app.hwnd,
                L"Стрелки — выбор значка, Tab — следующая группа\n"
                L"Enter — запустить, Esc — стереть поиск / закрыть полку\n"
                L"Просто печатай — это поиск, Backspace — стереть букву\n\n"
                L"F1 — эта справка          F2 — сменить вид\n"
                L"F3 — очистить поиск       F4 — перенести в следующую группу\n"
                L"F5 — запустить            F6 — показать в папке\n"
                L"F7 — добавить файл        F8 или Del — убрать с полки\n"
                L"F9 — меню                 F10 — спрятать полку\n"
                L"Ctrl+1 / 2 / 3 — перенести в Игры / Код / Остальное",
                L"Полка — клавиши", MB_ICONINFORMATION);
    app.busy = FALSE;
}

static void quit(BOOL restore_icons)
{
    if (restore_icons)
        desktop_restore();
    DestroyWindow(app.hwnd);
}

/* ---------- Обновления с GitHub ---------- */

static void update_check(BOOL manual)
{
    app.update_manual = manual;
    if (!update_check_start(app.hwnd, WM_APP_UPDATE) && manual)
        tray_balloon(L"Полка", L"Уже проверяю или качаю обновление — секунду.");
}

static void update_open_window(void)
{
    if (app.update)
        update_window_show(app.inst, app.hwnd, WM_APP_UPDATE_UI, app.update, app.view.dpi, app.theme_index);
}

static void on_update_checked(WPARAM result, LPARAM lp)
{
    BOOL manual = app.update_manual;
    wchar_t text[256], skip[32];
    app.update_manual = FALSE;

    if (result == UPDATE_AVAILABLE) {
        UpdateInfo *info = (UpdateInfo *)lp;
        /* «Пропустить эту версию» — молчим про неё, пока не выйдет следующая
           (а если проверяешь сам из меню — всё равно покажем). */
        if (!manual && settings_get_text(SET_UPDATE_SKIP, skip, ARRAYSIZE(skip)) && !lstrcmpiW(skip, info->version)) {
            free(info);
            return;
        }
        free(app.update);
        app.update = info;
        if (manual) {
            update_open_window();
        } else {
            StringCchPrintfW(text, ARRAYSIZE(text), L"Вышла Полка %s. Нажми сюда, чтобы посмотреть, что нового.",
                             info->version);
            tray_balloon(L"Есть обновление", text);
            app.balloon_is_update = TRUE;
        }
    } else if (manual) {
        if (result == UPDATE_NONE)
            StringCchPrintfW(text, ARRAYSIZE(text), L"У тебя последняя версия — %s.", POLKA_VERSION);
        else
            StringCchCopyW(text, ARRAYSIZE(text), lp ? (const wchar_t *)lp : L"Не получилось спросить GitHub.");
        tray_balloon(L"Обновления", text);
        app.balloon_is_update = FALSE;
    }
}

/* Запустить новую Полку и закрыться. Значки стола не возвращаем —
   новая копия через секунду сама их спрячет, без мигания. */
static void restart_updated(void)
{
    wchar_t self[MAX_PATH], cmd[MAX_PATH + 32];
    STARTUPINFOW si = { .cb = sizeof si };
    PROCESS_INFORMATION pi;
    GetModuleFileNameW(NULL, self, MAX_PATH);
    StringCchPrintfW(cmd, ARRAYSIZE(cmd), L"\"%s\" --updated", self);
    if (!CreateProcessW(self, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        update_window_finished(FALSE, L"Новая Полка на месте, но не запустилась. Запусти Polka.exe сам.");
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    update_window_close();
    quit(FALSE);
}

static void on_update_ui(WPARAM action)
{
    switch (action) {
    case UW_UPDATE:
        if (app.update && !update_install_start(app.hwnd, WM_APP_UPDATE_PROGRESS, WM_APP_UPDATE_DONE, app.update))
            update_window_finished(FALSE, L"Уже что-то качаю — попробуй через минуту.");
        break;
    case UW_SKIP:
        if (app.update)
            settings_set_text(SET_UPDATE_SKIP, app.update->version);
        break;
    case UW_RESTART:
        restart_updated();
        break;
    default:
        break;
    }
}

/* ---------- Меню ---------- */

static void add_search_dir(void)
{
    wchar_t path[MAX_PATH], msg[MAX_PATH + 64];
    if (!pick_folder(path, L"Где ещё искать файлы"))
        return;
    settings_sub_set(SUB_SEARCH_DIRS, path, 1);
    load_search_dirs();
    StringCchPrintfW(msg, ARRAYSIZE(msg), L"Теперь ищу и в %s", path);
    set_status(msg);
    if (app.view.model.query[0])
        query_changed();
}

static void remove_search_dir(int index)
{
    wchar_t msg[MAX_PATH + 64];
    if (index < 0 || index >= app.search_dir_count)
        return;
    StringCchPrintfW(msg, ARRAYSIZE(msg), L"Больше не ищу в %s", app.search_dirs[index]);
    settings_sub_delete(SUB_SEARCH_DIRS, app.search_dirs[index]);
    load_search_dirs();
    set_status(msg);
    if (app.view.model.query[0])
        query_changed();
}

/* Короткое меню у часов: всё остальное — в окне настроек. */
static void append_main_items(HMENU menu)
{
    if (app.update) {
        wchar_t update_text[64];
        StringCchPrintfW(update_text, 64, L"Есть обновление: Полка %s…", app.update->version);
        AppendMenuW(menu, MF_STRING, ID_UPDATE_OPEN, update_text);
        SetMenuDefaultItem(menu, ID_UPDATE_OPEN, FALSE);         /* жирным — сразу видно */
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    }
    wchar_t open_text[64];
    StringCchPrintfW(open_text, 64, app.view.hotkey[0] ? L"Открыть полку\t%s" : L"Открыть полку", app.view.hotkey);
    AppendMenuW(menu, MF_STRING, ID_OPEN, open_text);
    AppendMenuW(menu, MF_STRING, ID_SETTINGS, L"Настройки…\tF9");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING, ID_EXIT, L"Закрыть полку (значки вернутся на стол)");
}

static void append_add_items(HMENU menu, int group)
{
    wchar_t text[80];
    StringCchPrintfW(text, 80, L"Добавить файл в «%s»…\tF7", group_name(group));
    AppendMenuW(menu, MF_STRING, ID_ADD_FILE, text);
    StringCchPrintfW(text, 80, L"Добавить папку в «%s»…", group_name(group));
    AppendMenuW(menu, MF_STRING, ID_ADD_FOLDER, text);
}

static void append_item_items(HMENU menu, const Item *item)
{
    AppendMenuW(menu, MF_STRING, ID_ITEM_OPEN, L"Открыть\tEnter");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    for (int g = 0; g < GROUP_COUNT; g++) {
        wchar_t text[48];
        StringCchPrintfW(text, 48, L"В «%s»\tCtrl+%d", group_name(g), g + 1);
        AppendMenuW(menu, MF_STRING, (UINT_PTR)(ID_MOVE_FIRST + g), text);
    }
    CheckMenuRadioItem(menu, ID_MOVE_FIRST, ID_MOVE_FIRST + GROUP_COUNT - 1,
                       (UINT)(ID_MOVE_FIRST + item->group), MF_BYCOMMAND);
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    UINT file_only = item->source == SRC_STEAM ? MF_GRAYED : 0;
    AppendMenuW(menu, MF_STRING | file_only, ID_ITEM_LOCATE, L"Показать в папке\tF6");
    AppendMenuW(menu, MF_STRING | file_only, ID_ITEM_PROPS, L"Свойства");
    AppendMenuW(menu, MF_STRING, ID_ITEM_REMOVE, L"Убрать с полки\tDel");
}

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

static void do_command(int cmd, const Item *item, int group)
{
    if (cmd >= ID_SEARCH_DIR_FIRST && cmd < ID_SEARCH_DIR_FIRST + FILESEARCH_DIRS_MAX) {
        remove_search_dir(cmd - ID_SEARCH_DIR_FIRST);
        return;
    }
    if (cmd >= ID_CORNER_FIRST && cmd <= ID_CORNER_FIRST + CORNER_BOTTOM_RIGHT) {
        app.corner_setting = (Corner)(cmd - ID_CORNER_FIRST);
        settings_set(SET_CORNER, (DWORD)app.corner_setting);
        return;
    }
    if (cmd >= ID_THEME_FIRST && cmd < ID_THEME_FIRST + THEME_COUNT) {
        set_theme(cmd - ID_THEME_FIRST);
        return;
    }
    if (cmd >= ID_HOTKEY_FIRST && cmd < ID_HOTKEY_FIRST + HOTKEY_COUNT) {
        settings_set(SET_HOTKEY, (DWORD)(cmd - ID_HOTKEY_FIRST));
        hotkey_apply();
        tray_update(NIM_MODIFY);
        if (app.view.hotkey_busy) {
            wchar_t msg[160];
            StringCchPrintfW(msg, 160, L"%s уже занято другой программой. Выбери другое сочетание.", app.view.hotkey);
            tray_balloon(L"Горячая клавиша занята", msg);
        }
        InvalidateRect(app.hwnd, NULL, FALSE);
        return;
    }
    if (cmd >= ID_MOVE_FIRST && cmd < ID_MOVE_FIRST + GROUP_COUNT) {
        move_item(item, cmd - ID_MOVE_FIRST);
        return;
    }
    switch (cmd) {
    case ID_OPEN:           shelf_show(); break;
    case ID_HIDE_ICONS:
        settings_set(SET_HIDE_ICONS, settings_get(SET_HIDE_ICONS, 1) ? 0 : 1);
        app.desktop_tries = 0;
        desktop_apply();
        break;
    case ID_UNHIDE:
        items_unhide_all();
        if (app.visible) {
            items_scan(&app.items);
            rebuild();
        }
        break;
    case ID_AUTOSTART:      settings_autostart_set(!settings_autostart_get()); break;
    case ID_DESKTOP_FOLDER: open_desktop_folder(); break;
    case ID_EXIT:           quit(TRUE); break;
    case ID_ITEM_OPEN:      open_item(item, NULL); break;
    case ID_ITEM_LOCATE:    locate_item(item); break;
    case ID_ITEM_PROPS:     if (item) open_item(item, L"properties"); break;
    case ID_ITEM_REMOVE:    remove_item(item); break;
    case ID_ADD_FILE:       add_to_shelf(FALSE, group); break;
    case ID_ADD_FOLDER:     add_to_shelf(TRUE, group); break;
    case ID_SEARCH_DIR_ADD: add_search_dir(); break;
    case ID_UPDATE_OPEN:    update_open_window(); break;
    case ID_UPDATE_CHECK:   update_check(TRUE); break;
    case ID_UPDATE_AUTO:    settings_set(SET_UPDATE_AUTO, !settings_get(SET_UPDATE_AUTO, 1)); break;
    case ID_SETTINGS:       settings_open(); break;
    case ID_CLASSIC_ICONS_FILE: choose_classic_icons(); break;
    case ID_CLASSIC_ICONS_OWN:
        settings_set_text(SET_CLASSIC_ICONS, NULL);
        reload_theme();
        break;
    default: break;
    }
}

/* ---------- Окно настроек ----------
   Строки строятся тут, по текущим значениям; окно только рисует их и
   сообщает, что нажали (WM_APP_SETTINGS: id строки, шаг -1/0/+1). */

enum {
    SID_THEME = 1, SID_ICON_SIZE, SID_GAME_PICTURES, SID_CLASSIC_ICONS,
    SID_HOTKEY, SID_CORNER, SID_CORNER_DELAY,
    SID_HIDE_ICONS, SID_UNHIDE, SID_DESKTOP_FOLDER,
    SID_CALC, SID_WINSET, SID_SEARCH_ADD,
    SID_UPDATE_AUTO, SID_UPDATE_CHECK,
    SID_AUTOSTART, SID_RESET_GROUPS, SID_EXIT,
    SID_SEARCH_DIR_FIRST = 100,                   /* + номер своей папки: «не искать здесь» */
};

static const wchar_t *const kCornerNames[] = {
    L"Выключен", L"Левый верхний", L"Правый верхний", L"Левый нижний", L"Правый нижний",
};
static const wchar_t *const kSizeNames[] = { L"Маленькие", L"Обычные", L"Крупные" };
static const wchar_t *const kDelayNames[] = { L"0,2 сек — быстро", L"0,3 сек — обычно", L"0,6 сек — медленно" };
static const int kDelayTicks[] = { 2, 3, 6 };        /* по 100 мс */

static void add_row(SettingRows *r, int id, SettingKind kind, const wchar_t *label, const wchar_t *value, BOOL on)
{
    if (r->count >= SETTINGS_ROWS_MAX)
        return;
    SettingRow *row = &r->rows[r->count++];
    ZeroMemory(row, sizeof *row);
    row->id = id;
    row->kind = kind;
    row->on = on;
    StringCchCopyW(row->label, ARRAYSIZE(row->label), label);
    if (value)
        StringCchCopyW(row->value, ARRAYSIZE(row->value), value);
}

static void build_settings(SettingRows *r)
{
    wchar_t text[128], icons_file[MAX_PATH];
    r->count = 0;

    add_row(r, 0, SR_HEADER, L"Внешний вид", NULL, FALSE);
    add_row(r, SID_THEME, SR_CHOICE, L"Вид полки", kThemes[app.theme_index]->name, FALSE);
    add_row(r, SID_ICON_SIZE, SR_CHOICE, L"Размер значков", kSizeNames[app.view.icon_size], FALSE);
    add_row(r, SID_GAME_PICTURES, SR_CHOICE, L"Картинки игр",
            settings_get(SET_GAME_PICTURES, 0) ? L"Значки Steam" : L"Чёткие обложки", FALSE);
    add_row(r, SID_CLASSIC_ICONS, SR_CHOICE, L"Значки Классики",
            settings_get_text(SET_CLASSIC_ICONS, icons_file, MAX_PATH) ? L"Из файла" : L"Свои, в стиле 95", FALSE);

    add_row(r, 0, SR_HEADER, L"Открытие", NULL, FALSE);
    DWORD hk = settings_get(SET_HOTKEY, 0);
    StringCchPrintfW(text, ARRAYSIZE(text), app.view.hotkey_busy ? L"%s (занята!)" : L"%s",
                     kHotkeys[hk < HOTKEY_COUNT ? hk : 0].label);
    add_row(r, SID_HOTKEY, SR_CHOICE, L"Горячая клавиша", text, FALSE);
    add_row(r, SID_CORNER, SR_CHOICE, L"Угол экрана", kCornerNames[app.corner_setting], FALSE);
    DWORD delay = settings_get(SET_CORNER_DELAY, 1);
    add_row(r, SID_CORNER_DELAY, SR_CHOICE, L"Сколько держать мышь в углу", kDelayNames[delay < 3 ? delay : 1], FALSE);

    add_row(r, 0, SR_HEADER, L"Рабочий стол", NULL, FALSE);
    add_row(r, SID_HIDE_ICONS, SR_TOGGLE, L"Прятать значки на столе", NULL, settings_get(SET_HIDE_ICONS, 1) != 0);
    /* Del на полке убирает значок с полки (с рабочего стола он не удаляется).
       Эта кнопка возвращает все такие значки обратно. */
    int hidden = items_hidden_count();
    if (app.unhidden_note > 0)
        StringCchPrintfW(text, ARRAYSIZE(text), L"вернула: %d", app.unhidden_note);
    else if (hidden > 0)
        StringCchPrintfW(text, ARRAYSIZE(text), L"убрано: %d", hidden);
    else
        StringCchCopyW(text, ARRAYSIZE(text), L"нечего — ничего не убирали (Del)");
    add_row(r, SID_UNHIDE, SR_BUTTON, L"Вернуть значки, убранные с полки", text, FALSE);
    add_row(r, SID_DESKTOP_FOLDER, SR_BUTTON, L"Открыть папку рабочего стола", NULL, FALSE);

    add_row(r, 0, SR_HEADER, L"Поиск", NULL, FALSE);
    add_row(r, SID_CALC, SR_TOGGLE, L"Калькулятор", NULL, settings_get(SET_SEARCH_CALC, 1) != 0);
    add_row(r, SID_WINSET, SR_TOGGLE, L"Настройки Windows в поиске", NULL, settings_get(SET_SEARCH_WINSET, 1) != 0);
    load_search_dirs();
    for (int i = 0; i < app.search_dir_count; i++)
        add_row(r, SID_SEARCH_DIR_FIRST + i, SR_BUTTON, L"Не искать в папке", app.search_dirs[i], FALSE);
    add_row(r, SID_SEARCH_ADD, SR_BUTTON, L"Искать ещё в папке…", L"Загрузки, стол и Документы — всегда",
            FALSE);

    add_row(r, 0, SR_HEADER, L"Обновления", NULL, FALSE);
    add_row(r, SID_UPDATE_AUTO, SR_TOGGLE, L"Проверять самой (раз в 6 часов)", NULL, settings_get(SET_UPDATE_AUTO, 1) != 0);
    if (app.update)
        StringCchPrintfW(text, ARRAYSIZE(text), L"есть %s", app.update->version);
    else
        StringCchPrintfW(text, ARRAYSIZE(text), L"у тебя %s", POLKA_VERSION);
    add_row(r, SID_UPDATE_CHECK, SR_BUTTON, app.update ? L"Обновить…" : L"Проверить сейчас", text, FALSE);

    add_row(r, 0, SR_HEADER, L"Система", NULL, FALSE);
    add_row(r, SID_AUTOSTART, SR_TOGGLE, L"Запускать вместе с Windows", NULL, settings_autostart_get());
    add_row(r, SID_RESET_GROUPS, SR_BUTTON, L"Разложить по группам заново", L"забыть переносы", FALSE);
    add_row(r, SID_EXIT, SR_BUTTON, L"Закрыть Полку", L"значки вернутся на стол", FALSE);
    r->rows[r->count - 1].danger = TRUE;
}

static void settings_refresh(void)
{
    static SettingRows rows;
    if (!settings_window_open())
        return;
    build_settings(&rows);
    settings_window_update(&rows, app.theme_index);
}

static void settings_open(void)
{
    static SettingRows rows;
    app.unhidden_note = 0;
    build_settings(&rows);
    settings_window_show(app.inst, app.hwnd, WM_APP_SETTINGS, app.view.dpi, app.theme_index, &rows);
}

/* Применить то, что в настройках, — при запуске и после изменений. */
static void apply_preferences(void)
{
    DWORD size = settings_get(SET_ICON_SIZE, 1), delay = settings_get(SET_CORNER_DELAY, 1);
    app.view.icon_size = size < 3 ? (int)size : 1;
    corner_set_dwell(kDelayTicks[delay < 3 ? delay : 1]);
    steam_set_prefer_icon(settings_get(SET_GAME_PICTURES, 0) != 0);
    search_set_options(settings_get(SET_SEARCH_CALC, 1) != 0, settings_get(SET_SEARCH_WINSET, 1) != 0);
}

/* Шаг по кругу: (value + step) в пределах 0..count-1. */
static DWORD cycle(DWORD value, int step, int count)
{
    int v = ((int)value + step) % count;
    return (DWORD)(v < 0 ? v + count : v);
}

static void toggle_setting(const wchar_t *name, DWORD fallback)
{
    settings_set(name, settings_get(name, fallback) ? 0 : 1);
}

static void on_setting(int id, int step)
{
    switch (id) {
    case SID_THEME:
        set_theme((int)cycle((DWORD)app.theme_index, step, THEME_COUNT));
        break;
    case SID_ICON_SIZE:
        settings_set(SET_ICON_SIZE, cycle((DWORD)app.view.icon_size, step, 3));
        apply_preferences();
        rebuild();
        break;
    case SID_GAME_PICTURES:
        settings_set(SET_GAME_PICTURES, cycle(settings_get(SET_GAME_PICTURES, 0), step, 2));
        apply_preferences();
        steam_forget_pictures();                /* картинки перечитаются уже по-новому */
        items_scan(&app.items);
        rebuild();
        break;
    case SID_CLASSIC_ICONS: {
        wchar_t file[MAX_PATH];
        if (settings_get_text(SET_CLASSIC_ICONS, file, MAX_PATH))
            do_command(ID_CLASSIC_ICONS_OWN, NULL, -1);
        else
            do_command(ID_CLASSIC_ICONS_FILE, NULL, -1);
        break;
    }
    case SID_HOTKEY:
        do_command(ID_HOTKEY_FIRST + (int)cycle(settings_get(SET_HOTKEY, 0), step, HOTKEY_COUNT), NULL, -1);
        break;
    case SID_CORNER:
        do_command(ID_CORNER_FIRST + (int)cycle((DWORD)app.corner_setting, step, CORNER_BOTTOM_RIGHT + 1), NULL, -1);
        break;
    case SID_CORNER_DELAY:
        settings_set(SET_CORNER_DELAY, cycle(settings_get(SET_CORNER_DELAY, 1), step, 3));
        apply_preferences();
        break;
    case SID_HIDE_ICONS:     do_command(ID_HIDE_ICONS, NULL, -1); break;
    case SID_UNHIDE:
        app.unhidden_note = items_hidden_count();
        do_command(ID_UNHIDE, NULL, -1);
        items_scan(&app.items);              /* сразу, даже если полка закрыта */
        rebuild();
        break;
    case SID_DESKTOP_FOLDER: do_command(ID_DESKTOP_FOLDER, NULL, -1); break;
    case SID_CALC:
        toggle_setting(SET_SEARCH_CALC, 1);
        apply_preferences();
        break;
    case SID_WINSET:
        toggle_setting(SET_SEARCH_WINSET, 1);
        apply_preferences();
        break;
    case SID_SEARCH_ADD:     add_search_dir(); break;
    case SID_UPDATE_AUTO:    do_command(ID_UPDATE_AUTO, NULL, -1); break;
    case SID_UPDATE_CHECK:
        if (app.update)
            update_open_window();
        else
            update_check(TRUE);
        break;
    case SID_AUTOSTART:      do_command(ID_AUTOSTART, NULL, -1); break;
    case SID_RESET_GROUPS:
        /* Это нельзя отменить — спросить. */
        if (MessageBoxW(settings_window_hwnd(), L"Забыть все переносы между группами?\n"
                        L"Значки разложатся заново, как в первый раз.", L"Полка",
                        MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
            settings_sub_clear(SUB_GROUPS);
            items_scan(&app.items);
            rebuild();
        }
        break;
    case SID_EXIT:
        settings_window_close();
        quit(TRUE);
        return;
    default:
        if (id >= SID_SEARCH_DIR_FIRST && id < SID_SEARCH_DIR_FIRST + FILESEARCH_DIRS_MAX)
            remove_search_dir(id - SID_SEARCH_DIR_FIRST);
        break;
    }
    settings_refresh();
}

static void show_main_menu(POINT screen)
{
    HMENU menu = CreatePopupMenu();
    append_main_items(menu);
    do_command(run_menu(menu, screen), NULL, -1);
}

/* Правая кнопка внутри полки: по значку — меню значка, по колонке —
   «добавить файл/папку» и общие настройки. */
static void on_right_click(POINT client)
{
    POINT screen = client;
    ClientToScreen(app.hwnd, &screen);
    Hit h = app.view.theme->hit(&app.view, client);
    HMENU menu = CreatePopupMenu();
    const Item *item = NULL;

    if (h.kind == HIT_ROW) {
        search_select(&app.search, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        const Row *row = search_selected(&app.search);
        AppendMenuW(menu, MF_STRING, ID_ROW_OPEN, row->kind == ROW_CALC ? L"Скопировать ответ\tEnter" : L"Открыть\tEnter");
        if (row->path[0])
            AppendMenuW(menu, MF_STRING, ID_ROW_LOCATE, L"Показать в папке");
        if (row->path[0] || row->kind == ROW_SHELF) {
            AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
            for (int g = 0; g < GROUP_COUNT; g++) {
                wchar_t text[64];
                StringCchPrintfW(text, 64, row->kind == ROW_SHELF ? L"В «%s»\tCtrl+%d" : L"На полку, в «%s»\tCtrl+%d",
                                 group_name(g), g + 1);
                AppendMenuW(menu, MF_STRING, (UINT_PTR)(ID_ROW_PIN_FIRST + g), text);
            }
        }
        int cmd = run_menu(menu, screen);
        row = search_selected(&app.search);
        if (cmd == ID_ROW_OPEN)
            open_row(row);
        else if (cmd == ID_ROW_LOCATE && row)
            locate_path(row->path);
        else if (cmd >= ID_ROW_PIN_FIRST && cmd < ID_ROW_PIN_FIRST + GROUP_COUNT)
            pin_row(row, cmd - ID_ROW_PIN_FIRST);
        return;
    }
    if (h.kind == HIT_ITEM) {
        model_select(&app.view.model, h.pane, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        item = selected_item();
        append_item_items(menu, item);
    } else {
        if (h.kind == HIT_PANE)
            model_select(&app.view.model, h.pane, app.view.model.pos);
        append_add_items(menu, current_group());
        AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
        append_main_items(menu);
    }
    int cmd = run_menu(menu, screen);
    /* Значок мог смениться за время меню — берём заново по выбору. */
    do_command(cmd, item ? selected_item() : NULL, current_group());
}

static void on_tray(LPARAM event)
{
    if (event == WM_LBUTTONUP) {
        /* Щелчок по значку у часов сначала уводит фокус с полки (и она
           прячется), а потом приходит сюда — не открываем её тут же обратно. */
        if (!app.visible && GetTickCount() - app.hidden_at < 400)
            return;
        shelf_toggle();
    } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
        POINT pt;
        GetCursorPos(&pt);
        show_main_menu(pt);
    } else if (event == NIN_BALLOONUSERCLICK && app.balloon_is_update) {
        update_open_window();
    }
}

/* ---------- Клавиатура ---------- */

static void fkey(int n)
{
    const Item *item = selected_item();
    switch (n) {
    case 1:  show_help(); break;
    case 2:  set_theme((app.theme_index + 1) % THEME_COUNT); break;
    case 3:
        if (model_clear_query(&app.view.model))
            query_changed();
        set_status(L"Поиск: просто начни печатать — программы, файлы, настройки, калькулятор.");
        break;
    case 4:  if (item) move_item(item, (item->group + 1) % GROUP_COUNT); break;
    case 5:  if (item) launch_selected(); break;
    case 6:  locate_item(item); break;
    case 7:  add_to_shelf(FALSE, current_group()); break;
    case 8:  remove_item(item); break;
    case 9:  settings_open(); break;
    case 10: shelf_hide(); break;
    default: break;
    }
}

/* ---------- Вспышка после щелчка ----------
   Запуск ждёт, пока вспышка погаснет (около 0,1 с), — иначе полка пропадёт
   раньше, чем её видно. Если в Windows выключена анимация («Специальные
   возможности → Эффекты анимации»), вспышки нет и всё запускается сразу. */

static BOOL animations_on(void)
{
    BOOL on = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &on, 0);
    return on;
}

static void run_after(void)
{
    int what = app.after;
    app.after = AFTER_NONE;
    if (what == AFTER_OPEN_ITEM && app.after_item >= 0 && app.after_item < app.items.count)
        open_item(&app.items.items[app.after_item], NULL);
    else if (what == AFTER_OPEN_ROW)
        open_row(&app.after_row);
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

static void pulse_tick(void)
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
    const Item *item = selected_item();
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

/* Клавиши, пока на экране результаты поиска. */
static void on_search_key(WPARAM vk, BOOL ctrl, BOOL shift)
{
    Search *s = &app.search;
    int rows = app.view.theme->result_rows(&app.view);
    if (ctrl && vk >= '1' && vk <= '3') {
        pin_row(search_selected(s), (int)(vk - '1'));
        return;
    }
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
    case VK_F6:     if (search_selected(s)) locate_path(search_selected(s)->path); return;
    case VK_BACK:
        if (model_backspace(&app.view.model))
            query_changed();
        return;
    case VK_ESCAPE:
    case VK_F3:
        if (model_clear_query(&app.view.model))
            query_changed();
        return;
    case VK_F1: case VK_F2: case VK_F9: case VK_F10:
        fkey((int)(vk - VK_F1) + 1);
        return;
    default:
        return;
    }
    search_ensure_visible(s, rows);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

static void on_key(WPARAM vk, LPARAM lp)
{
    /* Зажатая клавиша повторяется. Перенос и удаление — только по одному
       нажатию, иначе удержание Ctrl+1 перетаскивает всю колонку. */
    BOOL repeat = (lp & (1L << 30)) != 0;
    Model *m = &app.view.model;
    int per_row = app.view.theme->per_row(&app.view), rows = app.view.theme->rows(&app.view);
    BOOL ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    app.view.status[0] = 0;

    if (ctrl && vk >= '1' && vk <= '3') {
        if (!repeat)
            move_item(selected_item(), (int)(vk - '1'));
        return;
    }
    if (repeat && (vk == VK_DELETE || vk == VK_RETURN || (vk >= VK_F1 && vk <= VK_F10)))
        return;
    if (app.view.search) {
        on_search_key(vk, ctrl, shift);
        return;
    }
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
    case VK_DELETE: remove_item(selected_item()); return;
    case VK_BACK:
        if (model_backspace(m))
            query_changed();
        return;
    case VK_ESCAPE:
        if (model_clear_query(m))
            query_changed();
        else
            shelf_hide();
        return;
    default:
        if (vk >= VK_F1 && vk <= VK_F10)
            fkey((int)(vk - VK_F1) + 1);
        return;
    }
    model_ensure_visible(m, per_row, rows);
    InvalidateRect(app.hwnd, NULL, FALSE);
}

static void on_char(wchar_t ch)
{
    if (GetKeyState(VK_CONTROL) < 0 || ch < L' ')
        return;
    if (model_type(&app.view.model, ch))
        query_changed();
}

/* ---------- Мышь ---------- */

static void on_click(POINT pt, BOOL dbl)
{
    Hit h = app.view.theme->hit(&app.view, pt);
    BOOL dos = app.view.theme == &THEME_DOS;
    switch (h.kind) {
    case HIT_ROW:
        search_select(&app.search, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        if (!dos || dbl)
            launch_row();
        break;
    case HIT_ITEM:
        model_select(&app.view.model, h.pane, h.pos);
        InvalidateRect(app.hwnd, NULL, FALSE);
        /* В DOS, как в Norton Commander: щелчок выбирает, двойной — запускает. */
        if (!dos || dbl)
            launch_selected();
        break;
    case HIT_PANE:
        model_select(&app.view.model, h.pane, app.view.model.pane == h.pane ? app.view.model.pos : 0);
        pulse_start(HIT_PANE, h.pane, 0);
        break;
    case HIT_VIEW:
        set_theme((app.theme_index + 1) % THEME_COUNT);
        pulse_start(HIT_VIEW, 0, 0);
        break;
    case HIT_SETTINGS:
        pulse_start(HIT_SETTINGS, 0, 0);
        UpdateWindow(app.hwnd);                    /* показать нажатие до того, как откроется окно */
        settings_open();
        break;
    case HIT_KEY:   fkey(h.key); break;
    case HIT_CLOSE: shelf_hide(); break;
    default: break;
    }
}

static void on_wheel(POINT screen, int delta)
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

static void on_mouse_move(POINT pt)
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

/* ---------- Угол экрана (раз в 100 мс) ---------- */

static void on_corner_timer(void)
{
    POINT pt;
    MONITORINFO mi = { .cbSize = sizeof mi };

    if (!GetCursorPos(&pt))
        return;
    if (app.visible) {
        /* Подстраховка: если окно так и не стало активным, прячем его,
           когда мышь ушла с полки и пользователь работает в другом окне. */
        RECT wr;
        GetWindowRect(app.hwnd, &wr);
        if (!app.busy && GetForegroundWindow() != app.hwnd && !PtInRect(&wr, pt)) {
            trace("timer: not in front and mouse away");
            shelf_hide();
        }
        return;
    }
    if (app.corner_setting == CORNER_OFF ||
        !GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi))
        return;

    BOOL in_zone = corner_hit(app.corner_setting, pt, &mi.rcMonitor);
    BOOL blocked = FALSE;
    if (in_zone)
        blocked = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000) ||
                  fullscreen_app_in_front();
    if (corner_tick(&app.corner, in_zone, blocked))
        shelf_show();
}

/* ---------- Окно ---------- */

static void paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    RECT rc;
    HDC dc = BeginPaint(hwnd, &ps);
    GetClientRect(hwnd, &rc);

    /* Рисуем сначала в память, потом разом на экран — без мерцания. */
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP bmp = CreateCompatibleBitmap(dc, rc.right, rc.bottom);
    HGDIOBJ old = SelectObject(mem, bmp);
    app.view.theme->paint(&app.view, mem, &rc);
    BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static POINT lparam_point(LPARAM lp) { POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; return pt; }

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == app.msg_taskbar_created && msg != 0) {
        tray_update(NIM_ADD);
        app.desktop_tries = 0;
        desktop_apply();
        return 0;
    }

    switch (msg) {
    case WM_PAINT:      paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !app.busy) {
            trace("deactivated");
            shelf_hide();
        }
        return 0;

    case WM_MOUSEMOVE:     on_mouse_move(lparam_point(lp)); return 0;
    case WM_MOUSELEAVE:
        if (app.view.hover >= 0) {
            app.view.hover = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_LBUTTONUP:     on_click(lparam_point(lp), FALSE); return 0;
    case WM_LBUTTONDBLCLK: on_click(lparam_point(lp), TRUE); return 0;
    case WM_RBUTTONUP:     on_right_click(lparam_point(lp)); return 0;
    case WM_MOUSEWHEEL:    on_wheel(lparam_point(lp), GET_WHEEL_DELTA_WPARAM(wp)); return 0;

    case WM_KEYDOWN:       on_key(wp, lp); return 0;
    case WM_CHAR:          on_char((wchar_t)wp); return 0;
    case WM_SYSKEYDOWN:
        if (wp == VK_F10) { fkey(10); return 0; }   /* F10 Windows считает «системной» клавишей */
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_CLOSE) { shelf_hide(); return 0; }  /* Alt+F4 прячет, а не закрывает */
        break;

    case WM_HOTKEY:
        if (wp == HOTKEY_ID)
            shelf_toggle();
        return 0;
    case WM_TIMER:
        if (wp == TIMER_CORNER)
            on_corner_timer();
        else if (wp == TIMER_DESKTOP)
            desktop_apply();
        else if (wp == TIMER_FILES)
            start_file_search();
        else if (wp == TIMER_PULSE)
            pulse_tick();
        else if (wp == TIMER_UPDATE) {
            SetTimer(hwnd, TIMER_UPDATE, UPDATE_EVERY_MS, NULL);
            if (settings_get(SET_UPDATE_AUTO, 1) && !update_window_open())
                update_check(FALSE);
        }
        else if (wp == TIMER_STATUS) {
            KillTimer(hwnd, TIMER_STATUS);
            app.view.status[0] = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_APP_TRAY:  on_tray(LOWORD(lp)); return 0;
    case WM_APP_SHOW:  shelf_show(); return 0;
    case WM_APP_FILES: on_files_found(wp, lp); return 0;
    case WM_APP_UPDATE:          on_update_checked(wp, lp); return 0;
    case WM_APP_UPDATE_PROGRESS: update_window_progress((int)wp); return 0;
    case WM_APP_UPDATE_DONE:     update_window_finished((BOOL)wp, (const wchar_t *)lp); return 0;
    case WM_APP_UPDATE_UI:       on_update_ui(wp); return 0;
    case WM_APP_SETTINGS:        on_setting((int)wp, (int)lp); return 0;
#ifdef POLKA_TEST
    case WM_APP + 9:   /* тесты: выполнить пункт меню по номеру */
        do_command((int)wp, selected_item(), current_group());
        return 0;
    case WM_APP + 10: {  /* тесты: будто GitHub ответил «есть 1.3.0» */
        UpdateInfo *info = calloc(1, sizeof *info);
        StringCchCopyW(info->version, 32, L"1.3.0");
        StringCchCopyW(info->notes, 2048, L"— Поиск находит файлы в Загрузках и на других дисках\n"
                                          L"— Обновление в один клик, с проверкой подписи\n— Мелкие исправления");
        StringCchCopyW(info->exe_url, 512, L"https://example.invalid/Polka.exe");
        StringCchCopyW(info->sig_url, 512, L"https://example.invalid/Polka.exe.sig");
        on_update_checked(UPDATE_AVAILABLE, (LPARAM)info);
        if (wp) update_open_window();
        return 0;
    }
#endif

    case WM_CLOSE:
        /* Закрыли снаружи (например, «Снять задачу») — вернуть значки на стол. */
        quit(TRUE);
        return 0;

    case WM_ENDSESSION:
        /* Выход из системы или выключение. Если полка не запустится сама при
           следующем входе, возвращаем значки на стол — иначе стол останется пустым. */
        if (wp && !settings_autostart_get())
            desktop_restore();
        return 0;

    case WM_DESTROY:
        UnregisterHotKey(hwnd, HOTKEY_ID);
        KillTimer(hwnd, TIMER_CORNER);
        KillTimer(hwnd, TIMER_DESKTOP);
        tray_remove();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* Полка уже запущена: просим её открыться и выходим. */
static void wake_other_copy(void)
{
    HWND other = FindWindowW(WINDOW_CLASS, NULL);
    if (!other)
        return;
    DWORD pid = 0;
    GetWindowThreadProcessId(other, &pid);
    AllowSetForegroundWindow(pid);
    PostMessageW(other, WM_APP_SHOW, 0, 0);
}

static BOOL create_window(void)
{
    WNDCLASSEXW wc = { .cbSize = sizeof wc };
    wc.style = CS_DROPSHADOW | CS_DBLCLKS;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = app.inst;
    wc.hIcon = LoadIconW(app.inst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = WINDOW_CLASS;
    if (!RegisterClassExW(&wc))
        return FALSE;

    /* TOOLWINDOW — без кнопки на панели задач и без Alt+Tab. */
    app.hwnd = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, WINDOW_CLASS, APP_NAME,
                               WS_POPUP, 0, 0, 100, 100, NULL, NULL, app.inst, NULL);
    return app.hwnd != NULL;
}

static void init_view(void)
{
    HDC screen = GetDC(NULL);
    app.view.dpi = GetDeviceCaps(screen, LOGPIXELSY);
    ReleaseDC(NULL, screen);
    app.view.scale = 1;
    app.view.hover = -1;
    app.view.list = &app.items;
    model_init(&app.view.model);

    /* Системные списки значков: 48x48 и 32x32 (как у Проводника). */
    static const GUID kIidImageList =
        { 0x46EB5926, 0x582E, 0x4017, { 0x9F, 0xDF, 0xE8, 0x99, 0x8D, 0xAA, 0x09, 0x50 } };
    void *list = NULL;
    if (SUCCEEDED(SHGetImageList(4 /* SHIL_JUMBO, 256 точек */, &kIidImageList, &list)))
        app.view.icons256 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(2 /* SHIL_EXTRALARGE */, &kIidImageList, &list)))
        app.view.icons48 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(0 /* SHIL_LARGE */, &kIidImageList, &list)))
        app.view.icons32 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(1 /* SHIL_SMALL */, &kIidImageList, &list)))
        app.view.icons16 = (HIMAGELIST)list;

    set_theme((int)settings_get(SET_THEME, 0));
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)show;
    /* DLL — только из System32. Если Polka.exe лежит, например, в Загрузках, а рядом
       кто-то положил свою winhttp.dll, она не подхватится. Это для DLL, которые
       грузятся по ходу работы; для тех, что нужны сразу при запуске, то же самое
       говорит флаг сборки --dependent-load-flag (build.bat). */
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetDllDirectoryW(L"");
    BOOL updated = cmd && wcsstr(cmd, L"--updated") != NULL;

    HANDLE mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    /* После обновления старая Полка ещё закрывается — подождём её до 10 секунд. */
    if (updated && GetLastError() == ERROR_ALREADY_EXISTS && mutex) {
        DWORD r = WaitForSingleObject(mutex, 10000);
        if (r == WAIT_OBJECT_0 || r == WAIT_ABANDONED)
            SetLastError(0);
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        wake_other_copy();
        if (mutex)
            CloseHandle(mutex);
        return 0;
    }

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    app.inst = inst;
    app.corner_setting = (Corner)settings_get(SET_CORNER, CORNER_TOP_LEFT);
    if (app.corner_setting > CORNER_BOTTOM_RIGHT)
        app.corner_setting = CORNER_TOP_LEFT;
    apply_preferences();
    app.tray_icon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);

    if (!create_window()) {
        MessageBoxW(NULL, L"Не удалось создать окно полки.", APP_NAME, MB_ICONERROR);
        return 1;
    }
    init_view();

    app.msg_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    hotkey_apply();
    tray_update(NIM_ADD);
    if (!settings_get(SET_WELCOMED, 0)) {
        wchar_t text[200];
        StringCchPrintfW(text, 200, L"Открыть: %s или задержи мышь в левом верхнем углу. "
                         L"Настройки — правой кнопкой по этому значку.",
                         app.view.hotkey[0] ? app.view.hotkey : L"значок у часов");
        tray_balloon(L"Полка работает", text);
        settings_set(SET_WELCOMED, 1);
    }
    if (app.view.hotkey_busy) {
        wchar_t text[200];
        StringCchPrintfW(text, 200, L"%s занято другой программой. Выбери другое: правая кнопка по значку → «Горячая клавиша».",
                         app.view.hotkey);
        tray_balloon(L"Горячая клавиша занята", text);
    }
    if (updated) {
        update_cleanup_old();
        wchar_t text[96];
        StringCchPrintfW(text, ARRAYSIZE(text), L"Теперь у тебя Полка %s.", POLKA_VERSION);
        tray_balloon(L"Полка обновилась", text);
    }
    desktop_apply();
    SetTimer(app.hwnd, TIMER_CORNER, 100, NULL);
    SetTimer(app.hwnd, TIMER_UPDATE, UPDATE_FIRST_CHECK_MS, NULL);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    app.view.theme->close(&app.view);
    model_free(&app.view.model);
    items_free(&app.items);
    search_free(&app.search);
    apps_free(&app.apps);
    free(app.files);
    free(app.update);
    CoUninitialize();
    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return 0;
}
