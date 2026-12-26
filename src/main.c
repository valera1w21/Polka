/* «Полка» — чистый рабочий стол, а программы под рукой.
   По горячей клавише или если задержать мышь в углу экрана выезжает окно
   с группами Игры, Код, Остальное. Значки берутся с рабочего стола, из
   библиотеки Steam, из своих файлов и папок и свежее из Загрузок.
   Три вида: основной, Классика, DOS.

   Чего программа НЕ делает: не внедряется в чужие процессы, не ставит хуков
   на клавиатуру и мышь, не открывает чужие процессы, не требует прав
   администратора, не трогает файлы на столе. Поэтому античитам она не мешает.

   Этот файл — запуск и главное окно: раздаёт сообщения и таймеры частям
   (какие части есть и что делает каждая — в app.h). */
#define COBJMACROS
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <strsafe.h>
#include "app.h"
#include "model.h"
#include "desktop.h"
#include "settings.h"
#include "prefs.h"
#include "tray.h"
#include "after_game.h"
#include "hotkey.h"
#include "search.h"
#include "steam.h"
#include "games.h"
#include "drop.h"
#include "fswatch.h"
#include "update_window.h"
#include "ui.h"
#include "picture.h"
#include "version.h"

#define WINDOW_CLASS L"Polka.Shelf"
#define MUTEX_NAME   L"Local\\Polka.Running"
#define HOTKEY_ID    1

#define CORNER_TICK_MS     100    /* угол экрана проверяем 10 раз в секунду */
#define DESKTOP_RETRY_MS  2000    /* стола Проводника ещё нет — пробуем снова через 2 секунды */
#define DESKTOP_TRIES       30    /* …но не дольше минуты */
#define TRAY_CLICK_GAP_MS  400    /* см. on_tray */
#define FRONT_TRIES          5    /* сколько раз (раз в 100 мс) пробуем вывести полку на передний план */
#define PAINT_PREPARE_MS    12    /* сколько за одну перерисовку можно готовить новые картинки */

static const int kDelayTicks[] = { 2, 3, 6 };   /* задержка угла по 100 мс: быстро, обычно, медленно */
_Static_assert(sizeof kDelayTicks / sizeof kDelayTicks[0] == CORNER_DELAY_COUNT, "задержка для каждого варианта");

App app;

#ifdef POLKA_TEST
#include <stdio.h>
#include <stdarg.h>
#include "lang.h"
void app_trace(const char *format, ...)
{
    FILE *f = fopen("polka-trace.txt", "a");
    va_list args;
    if (!f)
        return;
    fprintf(f, "%lu ", GetTickCount());
    va_start(args, format);
    vfprintf(f, format, args);
    va_end(args);
    fputc('\n', f);
    fclose(f);
}
#endif

/* ---------- Настройки, значок у часов, горячая клавиша ---------- */

void app_apply_prefs(void)
{
    lang_set(lang_from_choice(pref_get(PREF_LANGUAGE)));
    app.view.icon_size = (int)pref_get(PREF_ICON_SIZE);
    app.corner_setting = (Corner)pref_get(PREF_CORNER);
    corner_set_dwell(kDelayTicks[pref_get(PREF_CORNER_DELAY)]);
    steam_set_prefer_icon(pref_on(PREF_GAME_PICTURES));
    games_set_enabled(pref_on(PREF_OTHER_GAMES));
    search_set_options(pref_on(PREF_SEARCH_CALC), pref_on(PREF_SEARCH_WINSET));
    tray_set_quiet(pref_on(PREF_QUIET_GAMES));
}

/* Подсказка у часов: версия и чем открыть — «Полка 1.3.2 — Alt+`». */
static void tray_tip_text(wchar_t *out, size_t cap)
{
    if (app.view.hotkey[0] && !app.view.hotkey_busy)
        StringCchPrintfW(out, cap, TR(L"Полка %s — %s"), POLKA_VERSION, app.view.hotkey);
    else
        StringCchPrintfW(out, cap, TR(L"Полка %s"), POLKA_VERSION);
}

void app_tray_tip(void)
{
    wchar_t tip[128];
    tray_tip_text(tip, ARRAYSIZE(tip));
    tray_set_tip(tip);
}

static void tray_add_icon(void)
{
    wchar_t tip[128];
    tray_tip_text(tip, ARRAYSIZE(tip));
    tray_add(tip);
}

void app_hotkey_apply(void)
{
    DWORD index = pref_get(PREF_HOTKEY);
    BOOL ok = hotkey_register(app.hwnd, HOTKEY_ID, index);
    app.view.hotkey[0] = 0;
    if (!hotkey_is_none(index))
        StringCchCopyW(app.view.hotkey, ARRAYSIZE(app.view.hotkey), hotkey_label(index));
    app.view.hotkey_busy = !ok;
}

void app_reload_prefs(void)
{
    app_apply_prefs();
    shelf_set_theme((int)pref_get(PREF_THEME));
    app_hotkey_apply();
    app_tray_tip();
    app.desktop_tries = 0;
    app_desktop_apply();
    data_search_dirs_changed();
    data_stats_restart();
    data_reload_items();
    settings_page_refresh();
    update_window_refresh();
}

/* ---------- Значки рабочего стола ---------- */

/* Ставит значки стола как в настройке. Сразу после входа в систему стола
   Проводника ещё может не быть — тогда пробуем ещё раз через пару секунд. */
void app_desktop_apply(void)
{
    if (desktop_icons_show(!pref_on(PREF_HIDE_ICONS)) || ++app.desktop_tries >= DESKTOP_TRIES) {
        KillTimer(app.hwnd, TIMER_DESKTOP);
        return;
    }
    SetTimer(app.hwnd, TIMER_DESKTOP, DESKTOP_RETRY_MS, NULL);
}

static void desktop_restore(void)
{
    if (pref_on(PREF_HIDE_ICONS))
        desktop_icons_show(TRUE);
}

void app_quit(BOOL restore_icons)
{
    if (restore_icons)
        desktop_restore();
    DestroyWindow(app.hwnd);
}

/* ---------- Угол экрана ---------- */

static void on_corner_timer(void)
{
    POINT pt;
    MONITORINFO mi = { .cbSize = sizeof mi };

    after_game_tick();
    if (!GetCursorPos(&pt))
        return;
    if (app.visible) {
        /* Подстраховка на случай, когда Windows не пустила полку на передний план. */
        RECT wr;
        GetWindowRect(app.hwnd, &wr);
        if (app.busy || GetForegroundWindow() == app.hwnd)
            return;
        if (app_mouse_held())                           /* что-то тащат (может, файл на полку): не прячемся и вперёд не лезем */
            return;
        if (!PtInRect(&wr, pt)) {                       /* мышь ушла, работают в другом окне — прячем */
            app_trace("timer: not in front and mouse away");
            shelf_hide();
        } else if (app.front_tries < FRONT_TRIES) {     /* мышь на полке — пробуем выйти вперёд ещё раз */
            app.front_tries++;
            shelf_bring_to_front();
        }
        return;
    }
    if (app.corner_setting == CORNER_OFF ||
        !GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST), &mi))
        return;

    BOOL in_zone = corner_hit(app.corner_setting, pt, &mi.rcMonitor);
    BOOL blocked = FALSE;
    /* Кнопка мыши зажата (двигают окно, выделяют) или игра на весь экран — полку не
       открывать. Исключение: мышью тащат что-то из другой программы — тогда угол
       открывает полку, чтобы на неё можно было положить файл. */
    if (in_zone)
        blocked = (app_mouse_held() && !drop_foreign_drag()) || fullscreen_app_in_front();
    if (corner_tick(&app.corner, in_zone, blocked))
        shelf_show();
}

/* ---------- Окно ---------- */

static void paint_shelf(HDC dc, const RECT *rc, void *ctx)
{
    (void)ctx;
    app.view.theme->paint(&app.view, dc, rc);
}

/* Перерисовка — в память и разом на экран, без мигания. На подготовку новых
   картинок даётся немного времени (picture.h): что не успели — следующей
   перерисовкой, а между ними окно успевает принять клавиши и мышь. */
static void paint(HWND hwnd)
{
    picture_frame_begin(PAINT_PREPARE_MS);
    ui_paint_buffered(hwnd, paint_shelf, NULL);
    input_painted();
    if (picture_frame_end())
        InvalidateRect(hwnd, NULL, FALSE);
}

static void on_tray(UINT event)
{
    if (event == WM_LBUTTONUP) {
        /* Щелчок по значку у часов сначала уводит фокус с полки (и она
           прячется), а потом приходит сюда — не открываем её тут же обратно. */
        if (!app.visible && GetTickCount() - app.hidden_at < TRAY_CLICK_GAP_MS)
            return;
        shelf_toggle();
    } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
        POINT pt;
        GetCursorPos(&pt);
        menu_tray(pt);
    }
}

static void on_timer(UINT_PTR id)
{
    switch (id) {
    case TIMER_CORNER:  on_corner_timer(); break;
    case TIMER_DESKTOP: app_desktop_apply(); break;
    case TIMER_PULSE:   input_pulse_tick(); break;
    case TIMER_UPDATE:  app_update_on_timer(); break;
    case TIMER_STATUS:  shelf_status_expired(); break;
    default:            data_on_timer(id); break;
    }
}

#ifdef POLKA_TEST
/* Проверки: test/poke.exe шлёт эти сообщения, чтобы нажимать без мыши. */
static BOOL on_test_message(UINT msg, WPARAM wp)
{
    switch (msg) {
    case WM_APP + 9:                      /* пункт меню по номеру */
        menu_command((int)wp);
        return TRUE;
    case WM_APP + 10: {                   /* будто GitHub ответил «есть 9.9.N»: wp = N*2 + (1 — проверял руками) */
        UpdateInfo *info = calloc(1, sizeof *info);
        if (!info)
            return TRUE;
        StringCchPrintfW(info->version, ARRAYSIZE(info->version), L"9.9.%u", (unsigned)(wp >> 1));
        StringCchCopyW(info->notes, ARRAYSIZE(info->notes),      /* на двух языках, как бывает у выпуска */
                       NO_TR(L"— Поиск находит файлы в Загрузках и на других дисках\n"
                             L"— Обновление в один клик, с проверкой подписи\n— Мелкие исправления\n||\n"
                             L"— Search finds files in Downloads and on other drives\n"
                             L"— One-click update with a signature check\n— Small fixes"));
        StringCchCopyW(info->exe_url, ARRAYSIZE(info->exe_url), L"https://example.invalid/Polka.exe");
        StringCchCopyW(info->sig_url, ARRAYSIZE(info->sig_url), L"https://example.invalid/Polka.exe.sig2");
        app.update_manual = (wp & 1) != 0;
        app_update_checked(UPDATE_AVAILABLE, (LPARAM)info);
        return TRUE;
    }
    case WM_APP + 12:                     /* вид по номеру */
        shelf_set_theme((int)wp);
        return TRUE;
    case WM_APP + 20:                     /* будто окно задумалось на wp миллисекунд */
        Sleep((DWORD)wp);
        return TRUE;
    case WM_APP + 21:                     /* будто Windows не пустила полку вперёд: активным остаётся окно wp */
        shelf_show();
        app.front_tries = FRONT_TRIES;    /* и больше не пробуем */
        app.busy = TRUE;                  /* чтобы полка не спряталась, пока активируем другое окно */
        SetForegroundWindow((HWND)wp);
        app.busy = FALSE;
        return TRUE;
    default:
        return FALSE;
    }
}
#endif

static POINT lparam_point(LPARAM lp) { POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; return pt; }

static UINT g_msg_taskbar_created;   /* Проводник перезапустился — значок у часов пропал */

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == g_msg_taskbar_created && msg != 0) {
        tray_add_icon();
        app.desktop_tries = 0;
        app_desktop_apply();
        return 0;
    }
#ifdef POLKA_TEST
    if (on_test_message(msg, wp))
        return 0;
#endif

    switch (msg) {
    case WM_PAINT:      paint(hwnd); return 0;
    case WM_ERASEBKGND: return 1;

    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !app.busy) {
            app_trace("deactivated");
            shelf_hide();
        }
        return 0;

    case WM_MOUSEMOVE:
        if (!drag_move(lparam_point(lp)))              /* значок тащат — подсветка под мышью подождёт */
            input_mouse_move(lparam_point(lp));
        return 0;
    case WM_MOUSELEAVE:
        if (app.view.hover >= 0) {
            app.view.hover = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_MOUSEACTIVATE: return input_mouse_activate();
    case WM_LBUTTONDOWN:   input_button_down(); drag_press(lparam_point(lp)); return 0;
    case WM_RBUTTONDOWN:   input_button_down(); return 0;
    case WM_LBUTTONUP:
        if (drag_release(lparam_point(lp)))            /* значок перетащили — это не щелчок */
            return 0;
        if (input_click_counts())
            input_click(lparam_point(lp), FALSE);
        return 0;
    case WM_CAPTURECHANGED: if ((HWND)lp != hwnd) drag_cancel(); return 0;   /* мышь отобрали посреди перетаскивания */
    case WM_LBUTTONDBLCLK: if (input_click_counts()) input_click(lparam_point(lp), TRUE); return 0;
    case WM_RBUTTONUP:     if (input_click_counts()) menu_context(lparam_point(lp)); return 0;
    case WM_MOUSEWHEEL:
        input_wheel(lparam_point(lp), GET_WHEEL_DELTA_WPARAM(wp));
        drag_refresh();                                /* крутят колесо, пока тащат значок, — метка переезжает */
        return 0;

    case WM_KEYDOWN:       input_key(wp, lp); return 0;
    case WM_CHAR:          input_char((wchar_t)wp); return 0;
    case WM_SYSKEYDOWN:
        if (wp == VK_F10) { input_fkey(10); return 0; }   /* F10 Windows считает «системной» клавишей */
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_CLOSE) { shelf_hide(); return 0; }  /* Alt+F4 прячет, а не закрывает */
        break;

    case WM_HOTKEY:
        if (wp == HOTKEY_ID)
            shelf_toggle();
        return 0;
    case WM_TIMER:                     on_timer(wp); return 0;
    case WM_APP_TRAY:                  on_tray(LOWORD(lp)); return 0;
    case WM_APP_SHOW:                  shelf_show(); return 0;
    case WM_APP_FILES:
    case WM_APP_ITEMS:
    case WM_APP_APPS:
    case WM_APP_STATS:                 data_arrived(msg, wp, lp); return 0;
    case WM_APP_FS:                    data_files_changed(); return 0;
    case WM_APP_UPDATE:                app_update_checked(wp, lp); return 0;
    case WM_APP_UPDATE_PROGRESS:       update_window_progress((int)wp); return 0;
    case WM_APP_UPDATE_DONE:           update_window_finished((BOOL)wp, (const wchar_t *)lp); return 0;
    case WM_APP_UPDATE_UI:             app_update_ui(wp); return 0;
    case WM_APP_SETTINGS:              settings_page_on_change((int)wp, (int)lp); return 0;

    case WM_CLOSE:
        /* Закрыли снаружи (например, «Снять задачу») — вернуть значки на стол. */
        app_quit(TRUE);
        return 0;

    case WM_ENDSESSION:
        /* Выход из системы или выключение. Если полка не запустится сама при
           следующем входе, возвращаем значки на стол — иначе стол останется пустым. */
        if (wp && !settings_autostart_get())
            desktop_restore();
        return 0;

    case WM_DESTROY:
        drag_stop();                                   /* пока окно ещё есть */
        UnregisterHotKey(hwnd, HOTKEY_ID);
        KillTimer(hwnd, TIMER_CORNER);
        KillTimer(hwnd, TIMER_DESKTOP);
        tray_remove();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------- Запуск ---------- */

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

    /* Системные списки значков разных размеров (как у Проводника). */
    static const GUID kIidImageList =
        { 0x46EB5926, 0x582E, 0x4017, { 0x9F, 0xDF, 0xE8, 0x99, 0x8D, 0xAA, 0x09, 0x50 } };
    void *list = NULL;
    if (SUCCEEDED(SHGetImageList(SHIL_JUMBO, &kIidImageList, &list)))        /* 256 точек */
        app.view.icons256 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(SHIL_EXTRALARGE, &kIidImageList, &list)))   /* 48 */
        app.view.icons48 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(SHIL_LARGE, &kIidImageList, &list)))        /* 32 */
        app.view.icons32 = (HIMAGELIST)list;
    if (SUCCEEDED(SHGetImageList(SHIL_SMALL, &kIidImageList, &list)))        /* 16 */
        app.view.icons16 = (HIMAGELIST)list;

    shelf_set_theme((int)pref_get(PREF_THEME));
}

/* Подсказки у часов при запуске: первый раз, занятая клавиша, после обновления. */
static void startup_notes(BOOL updated)
{
    wchar_t text[200];
    if (!pref_on(PREF_WELCOMED)) {
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"Открыть: %s или задержи мышь в левом верхнем углу. "
                         L"Настройки — правой кнопкой по этому значку."),
                         app.view.hotkey[0] ? app.view.hotkey : TR(L"значок у часов"));
        tray_note(TR(L"Полка работает"), text);
        pref_set(PREF_WELCOMED, 1);
    }
    if (app.view.hotkey_busy) {
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"%s занято другой программой. Выбери другое: правая кнопка по значку → «Настройки…»."),
                         app.view.hotkey);
        tray_note(TR(L"Горячая клавиша занята"), text);
    }
    if (updated) {
        update_cleanup_old();
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"Теперь у тебя Полка %s."), POLKA_VERSION);
        tray_note(TR(L"Полка обновилась"), text);
    }
}

/* Отдать сообщение окну. В сборке для проверок заодно следим, чтобы окно нигде
   не задумывалось: любая обработка дольше 50 мс попадает в журнал. */
static void dispatch(const MSG *msg)
{
#ifdef POLKA_TEST
    DWORD started = GetTickCount();
    DispatchMessageW(msg);
    DWORD took = GetTickCount() - started;
    if (took >= 50)
        app_trace("SLOW: message 0x%04X took %lu ms", msg->message, took);
#else
    DispatchMessageW(msg);
#endif
}

/* Язык при первом запуске версии, которая умеет по-английски. У кого Полка уже
   стояла (приветствие он видел), тот привык к русскому — у него язык сам не
   меняется. Новому человеку — как в его Windows. Выбор записывается сразу, поэтому
   спрашиваем себя об этом один раз. */
static void language_first_run(void)
{
    if (!pref_is_set(PREF_LANGUAGE))
        pref_set(PREF_LANGUAGE, pref_on(PREF_WELCOMED) ? LANG_CHOICE_RUSSIAN : LANG_CHOICE_WINDOWS);
}

/* Одна Полка на пользователя. TRUE — запускаемся мы (mutex — наш); FALSE — Полка
   уже работает, её попросили открыться. После обновления старая копия ещё
   закрывается — её ждём до 10 секунд. */
static BOOL claim_single_instance(BOOL updated, HANDLE *mutex)
{
    *mutex = CreateMutexW(NULL, TRUE, MUTEX_NAME);
    BOOL running = GetLastError() == ERROR_ALREADY_EXISTS;
    if (running && updated && *mutex) {
        DWORD r = WaitForSingleObject(*mutex, 10000);
        running = r != WAIT_OBJECT_0 && r != WAIT_ABANDONED;
    }
    if (!running)
        return TRUE;
    wake_other_copy();
    if (*mutex)
        CloseHandle(*mutex);
    *mutex = NULL;
    return FALSE;
}

static BOOL start_up(HINSTANCE inst, BOOL updated)
{
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    app.inst = inst;
    language_first_run();
    app_apply_prefs();
    if (!create_window()) {
        MessageBoxW(NULL, TR(L"Не удалось создать окно полки."), APP_NAME, MB_ICONERROR);
        return FALSE;
    }
    init_view();
    data_start();                     /* значки и программы читаются в фоне — к первому открытию будут готовы */
    drag_start();                     /* на полку можно тащить файлы из Проводника */

    g_msg_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    app_hotkey_apply();
    HICON tray_icon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    tray_init(app.hwnd, WM_APP_TRAY, tray_icon);
    tray_add_icon();
    startup_notes(updated);
    app_desktop_apply();
    SetTimer(app.hwnd, TIMER_CORNER, CORNER_TICK_MS, NULL);
    app_update_start();
    fswatch_start(app.hwnd, WM_APP_FS);
    return TRUE;
}

static void shut_down(void)
{
    fswatch_stop();
    data_stop();
    app.view.theme->close(&app.view);
    model_free(&app.view.model);
    items_free(&app.items);
    search_free(&app.search);
    apps_free(&app.apps);
    free(app.files);
    free(app.update);
    CoUninitialize();
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmd, int show)
{
    (void)prev; (void)show;
    /* DLL — только из System32. Если Polka.exe лежит, например, в Загрузках, а рядом
       кто-то положил свою winhttp.dll, она не подхватится (см. SECURITY.md). */
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    SetDllDirectoryW(L"");

    BOOL updated = cmd && wcsstr(cmd, L"--updated") != NULL;
    HANDLE mutex;
    if (!claim_single_instance(updated, &mutex))
        return 0;
    if (!start_up(inst, updated))
        return 1;

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        dispatch(&msg);
    }

    shut_down();
    if (mutex) {
        ReleaseMutex(mutex);
        CloseHandle(mutex);
    }
    return 0;
}
