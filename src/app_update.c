/* Обновления: когда спрашивать GitHub, что сказать человеку и как
   перезапуститься новой версией. Сама проверка, загрузка и проверка подписи —
   в update.c, окно «Есть обновление» — в update_window.c.

   Про новую версию Полка говорит сама ОДИН раз: показывает окно «что нового».
   Не во время игры (ждёт, пока закончится) и не забирая фокус. Закрыл — больше
   не пристаёт; обновиться можно, когда удобно: меню у часов или настройки. */
#include <windows.h>
#include <strsafe.h>
#include "app.h"
#include "prefs.h"
#include "tray.h"
#include "after_game.h"
#include "update_window.h"
#include "version.h"
#include "lang.h"

#define UPDATE_FIRST_CHECK_MS  (30 * 1000)           /* первый раз — через полминуты после запуска */
#define UPDATE_EVERY_MS        (6 * 60 * 60 * 1000)  /* потом раз в 6 часов */

void app_update_start(void)
{
    SetTimer(app.hwnd, TIMER_UPDATE, UPDATE_FIRST_CHECK_MS, NULL);
}

void app_update_on_timer(void)
{
    SetTimer(app.hwnd, TIMER_UPDATE, UPDATE_EVERY_MS, NULL);
    if (pref_on(PREF_UPDATE_AUTO) && !update_window_open())
        app_update_check(FALSE);
}

void app_update_check(BOOL manual)
{
    app.update_manual = manual;
    if (!update_check_start(app.hwnd, WM_APP_UPDATE) && manual)
        tray_note(APP_NAME, TR(L"Уже проверяю или качаю обновление — секунду."));
}

void app_update_open_window(void)
{
    if (app.update)
        update_window_show(app.inst, app.hwnd, WM_APP_UPDATE_UI, app.update, app.view.dpi, app.theme_index, TRUE);
}

static BOOL version_is(TextPref p, const wchar_t *version)
{
    wchar_t saved[32];
    return pref_text(p, saved, ARRAYSIZE(saved)) && !lstrcmpiW(saved, version);
}

/* Тот самый один раз: окно поверх всех, но без фокуса. Вызывается после игры. */
static void announce(void)
{
    if (!app.update || update_window_open())
        return;
    pref_set_text(TEXT_UPDATE_SEEN, app.update->version);
    update_window_show(app.inst, app.hwnd, WM_APP_UPDATE_UI, app.update, app.view.dpi, app.theme_index, FALSE);
}

/* Ответ GitHub. result — UPDATE_AVAILABLE (info — UpdateInfo*, теперь наш),
   UPDATE_NONE или ошибка (info — текст ошибки или NULL). */
void app_update_checked(WPARAM result, LPARAM info)
{
    BOOL manual = app.update_manual;
    wchar_t text[256];
    app.update_manual = FALSE;

    if (result == UPDATE_AVAILABLE) {
        UpdateInfo *found = (UpdateInfo *)info;
        /* «Пропустить эту версию» — молчим про неё, пока не выйдет следующая
           (а если проверяешь сам — всё равно покажем). */
        if (!manual && version_is(TEXT_UPDATE_SKIP, found->version)) {
            free(found);
            return;
        }
        free(app.update);
        app.update = found;
        settings_page_refresh();
        if (manual)
            app_update_open_window();
        else if (!version_is(TEXT_UPDATE_SEEN, found->version))
            after_game(announce);           /* про эту версию ещё не говорили */
        return;
    }
    if (!manual)
        return;
    if (result == UPDATE_NONE)
        StringCchPrintfW(text, ARRAYSIZE(text), TR(L"У тебя последняя версия — %s."), POLKA_VERSION);
    else
        StringCchCopyW(text, ARRAYSIZE(text), info ? (const wchar_t *)info : TR(L"Не получилось спросить GitHub."));
    tray_note(TR(L"Обновления"), text);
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
        update_window_finished(FALSE, TR(L"Новая Полка на месте, но не запустилась. Запусти Polka.exe сам."));
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    update_window_close();
    app_quit(FALSE);
}

/* Что нажали в окне обновления. */
void app_update_ui(WPARAM action)
{
    switch (action) {
    case UW_UPDATE:
        if (app.update && !update_install_start(app.hwnd, WM_APP_UPDATE_PROGRESS, WM_APP_UPDATE_DONE, app.update))
            update_window_finished(FALSE, TR(L"Уже что-то качаю — попробуй через минуту."));
        break;
    case UW_SKIP:                           /* и из меню у часов, и из настроек пропадает */
        if (app.update)
            pref_set_text(TEXT_UPDATE_SKIP, app.update->version);
        free(app.update);
        app.update = NULL;
        settings_page_refresh();
        break;
    case UW_RESTART:
        restart_updated();
        break;
    default:
        break;
    }
}
