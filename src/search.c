#include <windows.h>
#include <stdlib.h>
#include <shellapi.h>
#include <strsafe.h>
#include "search.h"
#include "text.h"
#include "model.h"
#include "calc.h"
#include "winsettings.h"

enum { MAX_SHELF = 8, MAX_APPS = 8, MAX_FILES = 12, MAX_SETTINGS = 6 };

const wchar_t *search_section_title(Section sec)
{
    static const wchar_t *const kTitles[SEC_COUNT] = {
        L"Калькулятор", L"На полке", L"Программы", L"Файлы и папки", L"Настройки Windows",
    };
    return kTitles[sec];
}

static Row *push(Search *s, RowKind kind, Section sec)
{
    if (s->count == s->cap) {
        int cap = s->cap ? s->cap * 2 : 64;
        Row *grown = realloc(s->rows, (size_t)cap * sizeof *grown);
        if (!grown)
            return NULL;
        s->rows = grown;
        s->cap = cap;
    }
    Row *r = &s->rows[s->count++];
    ZeroMemory(r, sizeof *r);
    r->kind = kind;
    r->section = sec;
    r->icon = -1;
    r->item = -1;
    return r;
}

static void header(Search *s, Section sec, const wchar_t *note)
{
    Row *r = push(s, ROW_HEADER, sec);
    if (!r)
        return;
    StringCchCopyW(r->name, ARRAYSIZE(r->name), search_section_title(sec));
    StringCchCopyW(r->detail, MAX_PATH, note ? note : L"");
}

/* Папка, в которой лежит файл: «C:\Users\v\Documents». */
static void parent_of(const wchar_t *path, wchar_t *out)
{
    StringCchCopyW(out, MAX_PATH, path);
    wchar_t *slash = wcsrchr(out, L'\\');
    if (slash)
        *slash = 0;
}

static BOOL g_calculator = TRUE, g_windows_settings = TRUE;

void search_set_options(BOOL calculator, BOOL windows_settings)
{
    g_calculator = calculator;
    g_windows_settings = windows_settings;
}

static void add_calc(Search *s, const wchar_t *query)
{
    double v;
    wchar_t answer[64];
    if (!calc_eval(query, &v))
        return;
    calc_format(v, answer, ARRAYSIZE(answer));
    header(s, SEC_CALC, NULL);
    Row *r = push(s, ROW_CALC, SEC_CALC);
    if (!r)
        return;
    StringCchPrintfW(r->name, ARRAYSIZE(r->name), L"%s = %s", query, answer);
    StringCchCopyW(r->detail, MAX_PATH, L"Enter — скопировать ответ");
    StringCchCopyW(r->target, ARRAYSIZE(r->target), answer);
}

static void add_shelf(Search *s, const wchar_t *query, const ItemList *items)
{
    int added = 0;
    for (int pass = 2; pass >= 1 && added < MAX_SHELF; pass--)
        for (int i = 0; i < items->count && added < MAX_SHELF; i++) {
            const Item *it = &items->items[i];
            if (model_match(it->name, query) != pass)
                continue;
            if (added++ == 0)
                header(s, SEC_SHELF, NULL);
            Row *r = push(s, ROW_SHELF, SEC_SHELF);
            if (!r)
                return;
            StringCchCopyW(r->name, ARRAYSIZE(r->name), it->name);
            StringCchCopyW(r->detail, MAX_PATH, it->source == SRC_STEAM ? L"Steam" : it->path);
            StringCchCopyW(r->target, ARRAYSIZE(r->target), it->path);
            if (it->source != SRC_STEAM)
                StringCchCopyW(r->path, MAX_PATH, it->path);
            r->icon = it->icon;
            r->picture = it->picture;
            r->item = i;
            r->folder = it->type == TYPE_FOLDER;
        }
}

static BOOL on_shelf(const Search *s, const wchar_t *name)
{
    for (int i = 0; i < s->count; i++)
        if (s->rows[i].kind == ROW_SHELF && lstrcmpiW(s->rows[i].name, name) == 0)
            return TRUE;
    return FALSE;
}

static void add_apps(Search *s, const wchar_t *query, const AppList *apps)
{
    int added = 0;
    for (int pass = 2; pass >= 1 && added < MAX_APPS; pass--)
        for (int i = 0; i < apps->count && added < MAX_APPS; i++) {
            const AppEntry *a = &apps->apps[i];
            if (model_match(a->name, query) != pass || on_shelf(s, a->name))
                continue;
            if (added++ == 0)
                header(s, SEC_APPS, NULL);
            Row *r = push(s, ROW_APP, SEC_APPS);
            if (!r)
                return;
            StringCchCopyW(r->name, ARRAYSIZE(r->name), a->name);
            StringCchCopyW(r->detail, MAX_PATH, a->path[0] ? a->path : L"Приложение");
            StringCchCopyW(r->target, ARRAYSIZE(r->target), a->launch);
            StringCchCopyW(r->path, MAX_PATH, a->path);
            r->icon = a->icon;
        }
}

static void add_files(Search *s, const wchar_t *query, const FileResults *files, BOOL pending)
{
    /* Индекс Windows мог не ответить (служба выключена) — свои папки всё равно просмотрены. */
    header(s, SEC_FILES, pending ? L"ищу…"
                       : !files || !files->failed ? NULL
                       : files->count ? L"без индекса Windows — только Загрузки и свои папки"
                                      : L"поиск Windows недоступен");
    int shown = 0;
    if (files && !pending)
        for (int i = 0; i < files->count && shown < MAX_FILES; i++, shown++) {
            const FoundFile *f = &files->files[i];
            Row *r = push(s, ROW_FILE, SEC_FILES);
            if (!r)
                return;
            StringCchCopyW(r->name, ARRAYSIZE(r->name), f->name);
            text_strip_bidi(r->name);       /* скачанное с подвохом в имени — см. text.h */
            parent_of(f->path, r->detail);
            StringCchCopyW(r->target, ARRAYSIZE(r->target), f->path);
            StringCchCopyW(r->path, MAX_PATH, f->path);
            r->icon = f->icon;
            r->folder = f->folder;
        }
    Row *more = push(s, ROW_MORE, SEC_FILES);
    if (!more)
        return;
    StringCchPrintfW(more->name, ARRAYSIZE(more->name), L"Искать «%s» везде — в Проводнике", query);
    StringCchCopyW(more->detail, MAX_PATH, L"Откроется поиск Windows по твоей папке пользователя");
    filesearch_explorer_uri(query, more->target, ARRAYSIZE(more->target));
}

/* Значок для настройки: окно «Параметры» для ms-settings:, иначе сама программа
   из System32 (control.exe, mmc.exe для .msc, regedit.exe...). Запоминаем. */
static int settings_icon(const wchar_t *target)
{
    static struct { wchar_t exe[MAX_PATH]; int icon; } cache[12];
    static int used;
    wchar_t sys[MAX_PATH], exe[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    if (wcsncmp(target, L"ms-settings:", 12) == 0) {
        GetWindowsDirectoryW(exe, MAX_PATH);
        StringCchCatW(exe, MAX_PATH, L"\\ImmersiveControlPanel\\SystemSettings.exe");
    } else if (wcsstr(target, L".msc")) {
        StringCchPrintfW(exe, MAX_PATH, L"%s\\mmc.exe", sys);
    } else if (wcsncmp(target, L"windowsdefender:", 16) == 0) {
        StringCchPrintfW(exe, MAX_PATH, L"%s\\SecurityHealthSystray.exe", sys);
    } else if (wcsstr(target, L".cpl") || !lstrcmpiW(target, L"control")) {
        StringCchPrintfW(exe, MAX_PATH, L"%s\\control.exe", sys);
    } else {
        StringCchPrintfW(exe, MAX_PATH, L"%s\\%s.exe", sys, target);
        if (GetFileAttributesW(exe) == INVALID_FILE_ATTRIBUTES) {   /* regedit.exe лежит в C:\Windows */
            GetWindowsDirectoryW(exe, MAX_PATH);
            StringCchCatW(exe, MAX_PATH, L"\\");
            StringCchCatW(exe, MAX_PATH, target);
            StringCchCatW(exe, MAX_PATH, L".exe");
        }
    }
    for (int i = 0; i < used; i++)
        if (!lstrcmpiW(cache[i].exe, exe))
            return cache[i].icon;
    SHFILEINFOW info = { 0 };
    int icon = SHGetFileInfoW(exe, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : -1;
    if (used < (int)ARRAYSIZE(cache)) {
        StringCchCopyW(cache[used].exe, MAX_PATH, exe);
        cache[used++].icon = icon;
    }
    return icon;
}

static void add_settings(Search *s, const wchar_t *query)
{
    int count, added = 0;
    const WinSetting *all = winsettings_all(&count);
    /* 3 — совпало начало названия, 2 — внутри названия, 1 — по словам-подсказкам */
    for (int pass = 3; pass >= 1 && added < MAX_SETTINGS; pass--)
        for (int i = 0; i < count && added < MAX_SETTINGS; i++) {
            int by_name = model_match(all[i].name, query);
            int score = by_name == 2 ? 3 : by_name == 1 ? 2 : (model_match(all[i].words, query) == 2 ? 1 : 0);
            if (score != pass)
                continue;
            if (added++ == 0)
                header(s, SEC_SETTINGS, NULL);
            Row *r = push(s, ROW_SETTING, SEC_SETTINGS);
            if (!r)
                return;
            StringCchCopyW(r->name, ARRAYSIZE(r->name), all[i].name);
            StringCchCopyW(r->detail, MAX_PATH, L"Настройка Windows");
            StringCchCopyW(r->target, ARRAYSIZE(r->target), all[i].target);
            r->icon = settings_icon(all[i].target);
        }
}

void search_build(Search *s, const wchar_t *query, const ItemList *items, const AppList *apps,
                  const FileResults *files, BOOL files_pending)
{
    /* Запомнить, что было выбрано, чтобы после пересборки (пришли файлы) не прыгало. */
    RowKind keep_kind = ROW_HEADER;
    wchar_t keep_target[MAX_PATH * 2] = L"";
    const Row *was = search_selected(s);
    if (was) {
        keep_kind = was->kind;
        StringCchCopyW(keep_target, ARRAYSIZE(keep_target), was->target);
    }

    s->count = 0;
    s->sel = -1;
    if (!query[0])
        return;
    if (g_calculator)
        add_calc(s, query);
    add_shelf(s, query, items);
    add_apps(s, query, apps);
    add_files(s, query, files, files_pending);
    if (g_windows_settings)
        add_settings(s, query);

    for (int i = 0; i < s->count && keep_target[0]; i++)
        if (s->rows[i].kind == keep_kind && lstrcmpiW(s->rows[i].target, keep_target) == 0)
            s->sel = i;
    if (s->sel < 0)
        search_move(s, 1);
    if (s->scroll >= s->count)
        s->scroll = 0;
}

void search_free(Search *s)
{
    free(s->rows);
    ZeroMemory(s, sizeof *s);
}

const Row *search_selected(const Search *s)
{
    return (s->sel >= 0 && s->sel < s->count) ? &s->rows[s->sel] : NULL;
}

static BOOL selectable(const Search *s, int i) { return i >= 0 && i < s->count && s->rows[i].kind != ROW_HEADER; }

void search_select(Search *s, int row)
{
    if (selectable(s, row))
        s->sel = row;
}

void search_move(Search *s, int delta)
{
    int step = delta < 0 ? -1 : 1, left = delta < 0 ? -delta : delta;
    int i = s->sel, last = s->sel;
    while (left > 0) {
        i += step;
        if (i < 0 || i >= s->count)
            break;
        if (selectable(s, i)) {
            last = i;
            left--;
        }
    }
    if (last < 0)   /* ещё ничего не выбрано — первая строка, которую можно выбрать */
        for (int k = 0; k < s->count && last < 0; k++)
            if (selectable(s, k))
                last = k;
    s->sel = last;
}

void search_next_section(Search *s, int dir)
{
    if (s->count == 0)
        return;
    Section cur = s->sel >= 0 ? s->rows[s->sel].section : SEC_CALC;
    for (int tries = 0; tries < SEC_COUNT; tries++) {
        cur = (Section)(((int)cur + dir + SEC_COUNT) % SEC_COUNT);
        for (int i = 0; i < s->count; i++)
            if (s->rows[i].section == cur && selectable(s, i)) {
                s->sel = i;
                return;
            }
    }
}

void search_ensure_visible(Search *s, int rows)
{
    if (rows < 1 || s->sel < 0)
        return;
    int target = s->sel;
    /* если выбрана первая строка раздела — показать и его заголовок */
    if (target > 0 && s->rows[target - 1].kind == ROW_HEADER)
        target--;
    if (target < s->scroll)
        s->scroll = target;
    if (s->sel >= s->scroll + rows)
        s->scroll = s->sel - rows + 1;
    int top = s->count > rows ? s->count - rows : 0;
    if (s->scroll > top) s->scroll = top;
    if (s->scroll < 0) s->scroll = 0;
}

BOOL search_scroll(Search *s, int delta, int rows)
{
    int top = s->count > rows ? s->count - rows : 0;
    int next = s->scroll + delta;
    if (next < 0) next = 0;
    if (next > top) next = top;
    if (next == s->scroll)
        return FALSE;
    s->scroll = next;
    return TRUE;
}
