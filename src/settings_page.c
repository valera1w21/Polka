/* Окно настроек: какие строки показать и что делает каждая.
   Само окно (settings_window.c) только рисует строки и сообщает, что нажали:
   WM_APP_SETTINGS с номером строки и шагом (0 — нажали, −1/+1 — листнули выбор). */
#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "app.h"
#include "prefs.h"
#include "hotkey.h"
#include "glazok.h"
#include "settings.h"
#include "settings_window.h"
#include "steam.h"
#include "version.h"
#include "lang.h"

typedef enum {
    SID_THEME = 1, SID_ICON_SIZE, SID_GAME_PICTURES, SID_CLASSIC_ICONS, SID_SHOW_STATS, SID_GLAZOK,
    SID_HOTKEY, SID_CORNER, SID_CORNER_DELAY,
    SID_QUIET, SID_DND,
    SID_HIDE_ICONS, SID_UNHIDE, SID_DESKTOP_FOLDER,
    SID_CALC, SID_WINSET, SID_SEARCH_ADD,
    SID_UPDATE_AUTO, SID_UPDATE_CHECK,
    SID_AUTOSTART, SID_RESET_GROUPS, SID_EXIT,
    SID_OTHER_GAMES, SID_RESET_ORDER, SID_BACKUP_SAVE, SID_BACKUP_LOAD,   /* новые — в конец: номера старых не меняются */
    SID_LANGUAGE,
    SID_SEARCH_DIR_FIRST = 100,                   /* + номер своей папки: «не искать здесь» */
} SettingId;

static const wchar_t *const kSizeNames[] = { TR_LATER(L"Маленькие"), TR_LATER(L"Обычные"), TR_LATER(L"Крупные") };
static const wchar_t *const kCornerNames[] = {
    TR_LATER(L"Выключен"), TR_LATER(L"Левый верхний"), TR_LATER(L"Правый верхний"),
    TR_LATER(L"Левый нижний"), TR_LATER(L"Правый нижний"),
};
static const wchar_t *const kDelayNames[] = {
    TR_LATER(L"0,2 сек — быстро"), TR_LATER(L"0,3 сек — обычно"), TR_LATER(L"0,6 сек — медленно"),
};
/* Названия самих языков не переводятся: «Русский» и «English» поймёт тот, кому они нужны. */
static const wchar_t *const kLanguageNames[] = { TR_LATER(L"Как в Windows"), NO_TR(L"Русский"), L"English" };
_Static_assert(ARRAYSIZE(kSizeNames) == ICON_SIZE_COUNT, "название у каждого размера");
_Static_assert(ARRAYSIZE(kCornerNames) == CORNER_COUNT, "название у каждого угла");
_Static_assert(ARRAYSIZE(kDelayNames) == CORNER_DELAY_COUNT, "название у каждой задержки");
_Static_assert(ARRAYSIZE(kLanguageNames) == LANGUAGE_COUNT, "название у каждого выбора языка");

/* ---------- Строки ---------- */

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

static void header(SettingRows *r, const wchar_t *title)                { add_row(r, 0, SR_HEADER, title, NULL, FALSE); }
static void toggle(SettingRows *r, int id, const wchar_t *label, Pref p) { add_row(r, id, SR_TOGGLE, label, NULL, pref_on(p)); }
static void choice(SettingRows *r, int id, const wchar_t *label, const wchar_t *value) { add_row(r, id, SR_CHOICE, label, value, FALSE); }
static void button(SettingRows *r, int id, const wchar_t *label, const wchar_t *note)  { add_row(r, id, SR_BUTTON, label, note, FALSE); }

static void look_section(SettingRows *r)
{
    wchar_t file[MAX_PATH], glazok[MAX_PATH];
    header(r, TR(L"Внешний вид"));
    /* Подпись сразу на двух языках: её должен найти и тот, кто нынешнего языка не понимает. */
    choice(r, SID_LANGUAGE, NO_TR(L"Язык · Language"), TR(kLanguageNames[pref_get(PREF_LANGUAGE)]));
    choice(r, SID_THEME, TR(L"Вид полки"), TR(app.view.theme->name));
    choice(r, SID_ICON_SIZE, TR(L"Размер значков"), TR(kSizeNames[pref_get(PREF_ICON_SIZE)]));
    choice(r, SID_GAME_PICTURES, TR(L"Картинки игр"), pref_on(PREF_GAME_PICTURES) ? TR(L"Значки Steam") : TR(L"Чёткие обложки"));
    toggle(r, SID_OTHER_GAMES, TR(L"Игры из Epic, GOG, Ubisoft и Riot"), PREF_OTHER_GAMES);
    choice(r, SID_CLASSIC_ICONS, TR(L"Значки Классики"),
           pref_text(TEXT_CLASSIC_ICONS, file, MAX_PATH) ? TR(L"Из файла") : TR(L"Свои, в стиле 95"));
    toggle(r, SID_SHOW_STATS, TR(L"Показывать загрузку компьютера"), PREF_SHOW_STATS);
    glazok_find(&app.items, glazok, MAX_PATH);
    /* Коротко: длинное пояснение в виде DOS не помещается и обрезается с начала. */
    button(r, SID_GLAZOK, TR(L"«Посмотреть всё» открывает"), glazok[0] ? glazok : TR(L"Диспетчер задач"));
}

static void open_section(SettingRows *r)
{
    wchar_t text[64];
    header(r, TR(L"Открытие"));
    StringCchPrintfW(text, ARRAYSIZE(text), app.view.hotkey_busy ? TR(L"%s (занята!)") : L"%s",
                     hotkey_label(pref_get(PREF_HOTKEY)));
    choice(r, SID_HOTKEY, TR(L"Горячая клавиша"), text);
    choice(r, SID_CORNER, TR(L"Угол экрана"), TR(kCornerNames[app.corner_setting]));
    choice(r, SID_CORNER_DELAY, TR(L"Сколько держать мышь в углу"), TR(kDelayNames[pref_get(PREF_CORNER_DELAY)]));
}

static void games_section(SettingRows *r)
{
    header(r, TR(L"Во время игры"));
    toggle(r, SID_QUIET, TR(L"Полка молчит, пока игра на весь экран"), PREF_QUIET_GAMES);
    button(r, SID_DND, TR(L"«Не беспокоить» от самой Windows"), TR(L"откроет Параметры"));
}

static void desktop_section(SettingRows *r)
{
    wchar_t text[64];
    header(r, TR(L"Рабочий стол"));
    toggle(r, SID_HIDE_ICONS, TR(L"Прятать значки на столе"), PREF_HIDE_ICONS);
    /* Del на полке убирает значок с полки (с рабочего стола он не удаляется).
       Эта кнопка возвращает все такие значки обратно. */
    int hidden = items_hidden_count();
    if (app.unhidden_note > 0)
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"вернула: %d"), app.unhidden_note);
    else if (hidden > 0)
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"убрано: %d"), hidden);
    else
        StringCchCopyW(text, ARRAYSIZE(text), TR(L"ничего не убрано"));
    button(r, SID_UNHIDE, TR(L"Вернуть значки, убранные с полки"), text);
    button(r, SID_DESKTOP_FOLDER, TR(L"Открыть папку рабочего стола"), NULL);
}

static void search_section(SettingRows *r)
{
    header(r, TR(L"Поиск"));
    toggle(r, SID_CALC, TR(L"Калькулятор"), PREF_SEARCH_CALC);
    toggle(r, SID_WINSET, TR(L"Настройки Windows в поиске"), PREF_SEARCH_WINSET);
    search_dirs_load(&app.search_dirs);
    for (int i = 0; i < app.search_dirs.count; i++)
        button(r, SID_SEARCH_DIR_FIRST + i, TR(L"Не искать в папке"), app.search_dirs.path[i]);
    button(r, SID_SEARCH_ADD, TR(L"Искать ещё в папке…"), TR(L"Загрузки, стол, Документы — всегда"));
}

static void update_section(SettingRows *r)
{
    wchar_t text[64];
    header(r, TR(L"Обновления"));
    toggle(r, SID_UPDATE_AUTO, TR(L"Проверять самой (раз в 6 часов)"), PREF_UPDATE_AUTO);
    if (app.update)
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"есть %s"), app.update->version);
    else
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"у тебя %s"), POLKA_VERSION);
    button(r, SID_UPDATE_CHECK, app.update ? TR(L"Обновить…") : TR(L"Проверить сейчас"), text);
}

/* Полка в файл и обратно — чтобы пережить переустановку Windows. */
static void backup_section(SettingRows *r)
{
    header(r, TR(L"Копия полки"));
    button(r, SID_BACKUP_SAVE, TR(L"Сохранить полку в файл…"), TR(L"группы, порядок, настройки"));
    button(r, SID_BACKUP_LOAD, TR(L"Загрузить полку из файла…"), TR(L"заменит нынешнюю"));
}

static void system_section(SettingRows *r)
{
    header(r, TR(L"Система"));
    add_row(r, SID_AUTOSTART, SR_TOGGLE, TR(L"Запускать вместе с Windows"), NULL, settings_autostart_get());
    button(r, SID_RESET_GROUPS, TR(L"Разложить по группам заново"), TR(L"забыть переносы"));
    button(r, SID_RESET_ORDER, TR(L"Расставить по алфавиту заново"), TR(L"забыть свой порядок"));
    button(r, SID_EXIT, TR(L"Закрыть Полку"), TR(L"значки вернутся на стол"));
    r->rows[r->count - 1].danger = TRUE;
}

static void build(SettingRows *r)
{
    r->count = 0;
    look_section(r);
    open_section(r);
    games_section(r);
    desktop_section(r);
    search_section(r);
    update_section(r);
    backup_section(r);
    system_section(r);
}

void settings_page_refresh(void)
{
    static SettingRows rows;
    if (!settings_window_open())
        return;
    build(&rows);
    settings_window_update(&rows, app.theme_index);
}

void settings_page_open(void)
{
    static SettingRows rows;
    app.unhidden_note = 0;
    build(&rows);
    settings_window_show(app.inst, app.hwnd, WM_APP_SETTINGS, app.view.dpi, app.theme_index, &rows);
}

/* ---------- Что делает каждая строка ---------- */

/* «Разложить заново» отменить нельзя — сначала спросить. */
static void reset_groups(void)
{
    if (MessageBoxW(settings_window_hwnd(), TR(L"Забыть все переносы между группами?\n"
                    L"Значки разложатся заново, как в первый раз."), APP_NAME,
                    MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return;
    settings_sub_clear(SUB_GROUPS);
    data_reload_items();
}

/* Строки, которым больше ничего не нужно: поменять настройку и раздать её частям. */
static const struct { SettingId id; Pref pref; } kPlainRows[] = {
    { SID_CORNER_DELAY, PREF_CORNER_DELAY },
    { SID_QUIET, PREF_QUIET_GAMES },
    { SID_CALC, PREF_SEARCH_CALC },
    { SID_WINSET, PREF_SEARCH_WINSET },
    { SID_UPDATE_AUTO, PREF_UPDATE_AUTO },
};

static BOOL plain_row(int id, int step)
{
    for (size_t i = 0; i < ARRAYSIZE(kPlainRows); i++) {
        if ((int)kPlainRows[i].id != id)
            continue;
        pref_step(kPlainRows[i].pref, step ? step : 1);   /* у «да/нет» шаг вперёд и есть переключение */
        app_apply_prefs();
        return TRUE;
    }
    return FALSE;
}

static void special_row(SettingId id, int step)
{
    switch (id) {
    case SID_LANGUAGE:
        pref_step(PREF_LANGUAGE, step ? step : 1);
        app_reload_prefs();                          /* надписи есть везде — применяем всё заново */
        break;
    case SID_THEME:
        shelf_set_theme((int)pref_step(PREF_THEME, step));
        break;
    case SID_ICON_SIZE:
        pref_step(PREF_ICON_SIZE, step);
        app_apply_prefs();
        shelf_rebuild();
        break;
    case SID_GAME_PICTURES:
        pref_step(PREF_GAME_PICTURES, step);
        app_apply_prefs();
        data_reload_items();                         /* картинки перечитаются уже по-новому */
        break;
    case SID_CLASSIC_ICONS: {
        wchar_t file[MAX_PATH];
        if (pref_text(TEXT_CLASSIC_ICONS, file, MAX_PATH))
            action_reset_classic_icons();
        else
            action_choose_classic_icons();
        break;
    }
    case SID_SHOW_STATS:
        pref_toggle(PREF_SHOW_STATS);
        data_stats_restart();
        break;
    case SID_GLAZOK:
        app.busy = TRUE;
        glazok_choose(settings_window_hwnd());
        app.busy = FALSE;
        break;
    case SID_HOTKEY:
        action_set_hotkey(pref_step(PREF_HOTKEY, step));
        break;
    case SID_CORNER:
        app.corner_setting = (Corner)pref_step(PREF_CORNER, step);
        break;
    case SID_DND:
        /* Включить «Не беспокоить» за другого Windows не даёт (разве что
           недокументированно — а такое ломается с обновлениями Windows).
           Открываем страницу, где это одна галочка: «Включать автоматически → Во время игры». */
        ShellExecuteW(NULL, NULL, L"ms-settings:notifications", NULL, NULL, SW_SHOWNORMAL);
        break;
    case SID_HIDE_ICONS:
        action_toggle_hide_icons();
        break;
    case SID_UNHIDE:
        app.unhidden_note = items_hidden_count();
        action_unhide_all();
        break;
    case SID_DESKTOP_FOLDER:
        action_open_desktop_folder();
        break;
    case SID_SEARCH_ADD:
        action_add_search_dir();
        break;
    case SID_UPDATE_CHECK:
        if (app.update)
            app_update_open_window();
        else
            app_update_check(TRUE);
        break;
    case SID_AUTOSTART:
        settings_autostart_set(!settings_autostart_get());
        break;
    case SID_RESET_GROUPS:
        reset_groups();
        break;
    case SID_RESET_ORDER:
        action_reset_order();
        break;
    case SID_OTHER_GAMES:
        pref_toggle(PREF_OTHER_GAMES);
        app_apply_prefs();
        data_reload_items();                         /* игры появятся или пропадут при перечитывании */
        break;
    case SID_BACKUP_SAVE:
        action_backup_save();
        break;
    case SID_BACKUP_LOAD:
        action_backup_load();
        break;
    case SID_EXIT:
        settings_window_close();
        app_quit(TRUE);
        break;
    default:
        if (id >= SID_SEARCH_DIR_FIRST && id < SID_SEARCH_DIR_FIRST + FILESEARCH_DIRS_MAX)
            action_remove_search_dir((int)id - SID_SEARCH_DIR_FIRST);
        break;
    }
}

void settings_page_on_change(int id, int step)
{
    if (!plain_row(id, step))
        special_row((SettingId)id, step);
    settings_page_refresh();                  /* окно уже закрыто («Закрыть Полку») — ничего не делает */
}
