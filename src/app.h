/* Общее состояние Полки и то, чем её части пользуются друг у друга.

   Как устроено главное окно (каждая часть — одно дело):
     main.c          — запуск, окно, раздача сообщений и таймеров, угол экрана, значки стола;
     shelf.c         — полка на экране: показать, спрятать, вид, поиск, «Компьютер», «Новое»;
     actions.c       — что сделать со значком или найденным: открыть, перенести, убрать…;
     menus.c         — меню у часов и по правой кнопке;
     input.c         — клавиатура, мышь, вспышка после щелчка;
     settings_page.c — окно настроек: какие строки показать и что делает каждая;
     app_update.c    — проверка и установка обновлений.
   Части без общего состояния живут отдельно: prefs (настройки), tray (значок
   у часов), after_game («после игры»), hotkey, glazok, search_dirs, pick
   (окна выбора файла) и другие. */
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

#define APP_NAME L"Полка"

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
};

/* Таймеры главного окна; в скобках — чей. */
enum {
    TIMER_CORNER = 1,   /* угол экрана, раз в 100 мс (main.c) */
    TIMER_DESKTOP,      /* повтор: спрятать значки стола (main.c) */
    TIMER_STATUS,       /* погасить сообщение внизу полки (shelf.c) */
    TIMER_FILES,        /* запустить поиск файлов, когда перестали печатать (shelf.c) */
    TIMER_UPDATE,       /* пора проверить обновления (app_update.c) */
    TIMER_PULSE,        /* кадр вспышки после щелчка (input.c) */
    TIMER_STATS,        /* обновить «Компьютер» (shelf.c) */
    TIMER_FS,           /* изменения в папках улеглись — перечитать (shelf.c) */
};

typedef enum { AFTER_NONE, AFTER_OPEN_ITEM, AFTER_OPEN_ROW } After;   /* что сделать после вспышки */

typedef struct {
    HINSTANCE   inst;
    HWND        hwnd;
    View        view;                 /* что и как рисуем */
    ItemList    items;                /* все значки полки */
    int         theme_index;          /* номер вида (0 основной, 1 Классика, 2 DOS) */
    BOOL        visible;
    BOOL        busy;                 /* открыто наше меню или окно выбора — полку не прятать */
    DWORD       hidden_at;            /* когда полка спряталась (GetTickCount) */

    /* поиск (shelf.c) */
    Search      search;               /* результаты по разделам */
    AppList     apps;                 /* программы из «Пуска», читаются при первом поиске */
    BOOL        apps_loaded;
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
    int         after_item;           /* номер в app.items */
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

#ifdef POLKA_TEST
void app_trace(const char *what);    /* проверки: что происходило, в polka-trace.txt */
#else
#define app_trace(what) ((void)0)
#endif

/* ---- shelf.c ---- */
void shelf_show(void);
void shelf_hide(void);
void shelf_toggle(void);
void shelf_rebuild(void);            /* колонки и поиск заново, перерисовать */
void shelf_reload(void);             /* перечитать значки (стол, Steam, своё) и перестроить */
void shelf_query_changed(void);      /* поменялась строка поиска */
void shelf_status(const wchar_t *text);   /* сообщение внизу, гаснет через 4 секунды */
void shelf_set_theme(int index);
void shelf_reload_theme(void);       /* вид заново (например, сменились значки Классики) */
void shelf_stats_restart(void);      /* включили или выключили «Компьютер» */
void shelf_on_timer(UINT_PTR id);    /* TIMER_STATUS, TIMER_FILES, TIMER_STATS, TIMER_FS */
void shelf_files_found(WPARAM gen, LPARAM results);
void shelf_files_changed(void);
void shelf_search_dirs_changed(void);
const Item *shelf_selected_item(void);
int  shelf_current_group(void);      /* в какую группу класть новое */

/* ---- actions.c ---- */
void action_open_item(const Item *item, const wchar_t *verb);   /* verb NULL — открыть, «properties» — свойства */
void action_open_row(const Row *row);
void action_locate_item(const Item *item);
void action_locate_path(const wchar_t *path);
void action_move_item(const Item *item, int group);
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
void input_wheel(POINT screen, int delta);
void input_mouse_move(POINT pt);
void input_pulse_tick(void);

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
