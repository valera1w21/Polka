/* Общее состояние Полки и то, чем её части пользуются друг у друга.

   Как устроено главное окно (каждая часть — одно дело):
     main.c          — запуск, окно, раздача сообщений и таймеров, угол экрана, значки стола;
     shelf.c         — полка на экране: показать, спрятать, вид, колонки и строки поиска;
     shelf_data.c    — откуда полка берёт то, что показывает: всё читается в фоне;
     actions.c       — что сделать со значком или найденным: открыть, перенести, убрать…;
     menus.c         — меню у часов и по правой кнопке;
     input.c         — клавиатура, мышь, вспышка после щелчка;
     drag.c          — перетаскивание: значок мышью на своё место, файлы из Проводника — на полку;
     settings_page.c — окно настроек: какие строки показать и что делает каждая;
     app_update.c    — проверка и установка обновлений.
   Части без общего состояния живут отдельно: prefs (настройки), tray (значок
   у часов), after_game («после игры»), worker (фоновый работник), hotkey,
   glazok, search_dirs, pick (окна выбора файла), order (свой порядок значков),
   games (игры из Epic, GOG…), backup (полка в файл и обратно), drop и другие.

   Главное правило: поток окна не читает диск и не ждёт систему. Всё такое
   делают фоновые потоки, а окну присылают готовый результат (shelf_data.c).
   Поэтому указатель на значок из списка (const Item *) живёт только до
   следующего сообщения: список могут заменить. Нужно дольше (пока открыто
   меню или вопрос) — запомни путь или сделай копию. */
#pragma once
#include <windows.h>
#include "items.h"
#include "view.h"
#include "trigger.h"
#include "search.h"
#include "apps.h"
#include "filesearch.h"
#include "search_dirs.h"
#include "update.h"
#include "sysstat.h"
#include "lang.h"

#define APP_NAME TR(L"Полка")

/* Свои сообщения главного окна. */
enum {
    WM_APP_TRAY = WM_APP + 1,             /* что сделали со значком у часов (tray.c) */
    WM_APP_SHOW = WM_APP + 2,             /* вторая копия Полки просит открыться */
    WM_APP_FILES = WM_APP + 3,            /* поиск файлов закончил (filesearch.c) */
    WM_APP_UPDATE = WM_APP + 4,           /* ответ GitHub: есть ли новая версия */
    WM_APP_UPDATE_PROGRESS = WM_APP + 5,  /* проценты загрузки */
    WM_APP_UPDATE_DONE = WM_APP + 6,      /* установка закончилась */
    WM_APP_UPDATE_UI = WM_APP + 7,        /* что нажали в окне обновления */
    WM_APP_SETTINGS = WM_APP + 8,         /* что нажали в окне настроек */
    WM_APP_FS = WM_APP + 11,              /* на столе или в Загрузках что-то поменялось (fswatch.c) */
    WM_APP_ITEMS = WM_APP + 13,           /* из фона: значки перечитаны, lParam — ItemList* (теперь наш) */
    WM_APP_APPS = WM_APP + 14,            /* из фона: список программ, lParam — AppList* */
    WM_APP_STATS = WM_APP + 15,           /* из фона: загрузка компьютера, lParam — SysStat* */
};                                        /* + 9, 10, 12, 20, 21 — проверки (POLKA_TEST, main.c) */

/* Таймеры главного окна; в скобках — чей. */
enum {
    TIMER_CORNER = 1,   /* угол экрана, раз в 100 мс (main.c) */
    TIMER_DESKTOP,      /* повтор: спрятать значки стола (main.c) */
    TIMER_STATUS,       /* погасить сообщение внизу полки (shelf.c) */
    TIMER_FILES,        /* запустить поиск файлов, когда перестали печатать (shelf_data.c) */
    TIMER_UPDATE,       /* пора проверить обновления (app_update.c) */
    TIMER_PULSE,        /* кадр вспышки после щелчка (input.c) */
    TIMER_STATS,        /* пора замерить «Компьютер» (shelf_data.c) */
    TIMER_FS,           /* изменения в папках улеглись — перечитать (shelf_data.c) */
};

typedef enum { AFTER_NONE, AFTER_OPEN_ITEM, AFTER_OPEN_ROW } After;   /* что сделать после вспышки */

typedef struct {
    HINSTANCE   inst;
    HWND        hwnd;
    View        view;                 /* что и как рисуем */
    ItemList    items;                /* все значки полки (последний список из фона) */
    int         theme_index;          /* номер вида (0 основной, 1 Классика, 2 DOS) */
    BOOL        visible;
    BOOL        busy;                 /* открыто наше меню или окно выбора — полку не прятать */
    DWORD       hidden_at;            /* когда полка спряталась (GetTickCount) */
    int         front_tries;          /* сколько раз после показа пробовали выйти на передний план */

    /* поиск (shelf.c, shelf_data.c) */
    Search      search;               /* результаты по разделам */
    AppList     apps;                 /* программы из «Пуска» (последний список из фона) */
    FileResults *files;               /* последний ответ поиска файлов */
    LONG        files_gen;            /* номер запроса — устаревшие ответы выбрасываем */
    BOOL        files_pending;
    SearchDirs  search_dirs;          /* свои папки для поиска файлов */
    SysStat     stats;                /* загрузка компьютера */

    /* угол экрана (main.c) */
    CornerState corner;
    Corner      corner_setting;
    int         desktop_tries;

    /* обновления (app_update.c) */
    UpdateInfo *update;               /* найденная новая версия, NULL — нет */
    BOOL        update_manual;        /* проверку запустили руками — сказать ответ */

    /* вспышка после щелчка (input.c) */
    After       after;
    wchar_t     after_path[MAX_PATH]; /* путь значка (не номер: список могут заменить) */
    Row         after_row;            /* копия строки поиска (поиск может перестроиться) */

    /* окно настроек (settings_page.c) */
    int         unhidden_note;        /* сколько значков только что вернули */
} App;

extern App app;

/* ---- main.c ---- */
void app_quit(BOOL restore_icons);   /* закрыть Полку; TRUE — вернуть значки на стол */
void app_desktop_apply(void);        /* значки стола — как в настройке */
void app_hotkey_apply(void);         /* горячая клавиша — как в настройке */
void app_tray_tip(void);             /* подсказка у часов: версия и чем открыть */
void app_apply_prefs(void);          /* раздать настройки частям: размер значков, угол, поиск, тишина… */
void app_reload_prefs(void);         /* настройки заменили целиком (полку загрузили из файла) или сменили язык — применить всё заново */

/* Держат ли сейчас кнопку мыши. Пока держат — что-то тащат (может быть, файл на
   полку), и полка сама ни к кому в очередь ввода не лезет и не прячется. */
static inline BOOL app_mouse_held(void)
{
    return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) || (GetAsyncKeyState(VK_RBUTTON) & 0x8000);
}

#ifdef POLKA_TEST
void app_trace(const char *format, ...);   /* проверки: что происходило, в polka-trace.txt */
#else
#define app_trace(...) ((void)0)
#endif

/* ---- shelf.c ---- */
void shelf_show(void);
void shelf_hide(void);
void shelf_toggle(void);
void shelf_bring_to_front(void);     /* на передний план, чтобы сразу можно было печатать */
void shelf_rebuild(void);            /* колонки и поиск заново, перерисовать */
void shelf_search_refresh(void);     /* только строки поиска заново (пришли файлы или программы) */
void shelf_query_changed(void);      /* поменялась строка поиска */
void shelf_replace_items(ItemList *fresh);   /* новый список значков вместо старого; выбор — на том же значке */
void shelf_items_resorted(const wchar_t *select);   /* список пересортировали на месте; выбрать значок с этим путём */
void shelf_status(const wchar_t *text);   /* сообщение внизу, гаснет через 4 секунды */
void shelf_status_expired(void);     /* TIMER_STATUS */
void shelf_set_theme(int index);
void shelf_reload_theme(void);       /* вид заново (например, сменились значки Классики) */
const Item *shelf_selected_item(void);               /* живёт до следующего сообщения */
const Item *shelf_find_item(const wchar_t *path);    /* значок с таким путём в нынешнем списке или NULL */
int  shelf_current_group(void);      /* в какую группу класть новое */
int  shelf_pane_group(int pane);     /* группа колонки или вкладки; -1 — это не группа («Новое», «Недавние», «Все») */

/* ---- shelf_data.c ---- (всё читается в фоне; ответы приходят сообщениями) */
void data_start(void);               /* запустить фоновых работников и первое чтение */
void data_stop(void);
void data_reload_items(void);        /* попросить перечитать значки; полка обновится, когда придёт ответ */
void data_items_edited(void);        /* список в памяти поправили сами: прежние ответы не брать, перечитать */
void data_shelf_shown(void);         /* полку открыли: освежить значки и программы, начать замеры */
void data_shelf_hidden(void);
void data_query_changed(void);       /* набрали другое: найденные файлы устарели */
void data_search_dirs_changed(void); /* поменяли свои папки для поиска */
void data_stats_restart(void);       /* включили или выключили «Компьютер» */
void data_files_changed(void);       /* на столе или в Загрузках что-то поменялось */
void data_arrived(UINT msg, WPARAM number, LPARAM result);   /* WM_APP_ITEMS, _APPS, _STATS, _FILES */
BOOL data_on_timer(UINT_PTR id);     /* TIMER_FILES, TIMER_STATS, TIMER_FS; FALSE — таймер не наш */

/* ---- actions.c ---- */
void action_open_item(const Item *item, const wchar_t *verb);   /* verb NULL — открыть, «properties» — свойства */
void action_open_row(const Row *row);
void action_locate_item(const Item *item);
void action_locate_path(const wchar_t *path);
void action_move_item(const Item *item, int group);
void action_place_item(const Item *item, int group, const wchar_t *before);   /* на своё место: перед значком before (NULL — в конец) */
void action_shift_selected(int dx, int dy);   /* сдвинуть выбранный значок среди соседей: на dx мест и dy рядов */
void action_add_files(const wchar_t (*paths)[MAX_PATH], int count, int group);   /* файлы на полку; group < 0 — подобрать самой */
void action_reset_order(void);       /* забыть свой порядок — снова по алфавиту */
void action_backup_save(void);       /* сохранить полку в файл */
void action_backup_load(void);       /* загрузить полку из файла */
void action_pin_row(const Row *row, int group);
void action_remove_item(const Item *item);
void action_add_to_shelf(BOOL folder, int group);
void action_unhide_all(void);
void action_open_desktop_folder(void);
void action_choose_classic_icons(void);
void action_reset_classic_icons(void);
void action_add_search_dir(void);
void action_remove_search_dir(int index);
void action_set_hotkey(DWORD index);
void action_toggle_hide_icons(void);
void action_open_glazok(void);
void action_show_help(void);

/* ---- menus.c ---- */
void menu_tray(POINT screen);
void menu_context(POINT client);     /* правая кнопка внутри полки */
void menu_command(int id);           /* пункт меню по номеру (для проверок) */

/* ---- input.c ---- */
void input_key(WPARAM vk, LPARAM lp);
void input_char(wchar_t ch);
void input_fkey(int n);
void input_click(POINT pt, BOOL dbl);
void input_painted(void);            /* полку только что нарисовали: с этой картинкой сверяются клики */
void input_button_down(void);        /* настоящее нажатие кнопки мыши (не то, которым активировали окно) */
LRESULT input_mouse_activate(void);  /* WM_MOUSEACTIVATE: клик по неактивной полке только активирует её */
BOOL input_click_counts(void);       /* FALSE — отпускание кнопки не считать кликом (см. input.c) */
void input_wheel(POINT screen, int delta);
void input_mouse_move(POINT pt);
void input_pulse_tick(void);

/* ---- drag.c ---- */
void drag_start(void);               /* начать принимать файлы из Проводника */
void drag_stop(void);
void drag_press(POINT pt);           /* нажали левую кнопку (может быть, на значке) */
BOOL drag_move(POINT pt);            /* TRUE — значок тащат: подсветку под мышью не трогать */
BOOL drag_release(POINT pt);         /* TRUE — это было перетаскивание, щелчком не считать */
BOOL drag_cancel(void);              /* Esc, полка спряталась, мышь отобрали; TRUE — значок тащили */
void drag_refresh(void);             /* полку прокрутили, пока тащат, — метку на новое место */

/* ---- settings_page.c ---- */
void settings_page_open(void);
void settings_page_refresh(void);    /* перерисовать значения, если окно открыто */
void settings_page_on_change(int id, int step);

/* ---- app_update.c ---- */
void app_update_start(void);         /* первая проверка — через полминуты после запуска */
void app_update_check(BOOL manual);
void app_update_open_window(void);
void app_update_checked(WPARAM result, LPARAM info);
void app_update_ui(WPARAM action);
void app_update_on_timer(void);
