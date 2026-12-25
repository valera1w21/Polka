#include <windows.h>
#include <strsafe.h>
#include <stdlib.h>
#include "settings.h"

/* Где лежат настройки и запись автозапуска. Меняют только проверки (settings_use_root),
   до запуска потоков. */
static wchar_t g_root[48] = L"Software\\Polka";
static wchar_t g_run[80] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static BOOL g_test_root;
#define KEY_MAIN  g_root
#define KEY_RUN   g_run
#define RUN_VALUE L"Polka"
#define RECENT    L"Recent"

void settings_use_root(const wchar_t *key)
{
    StringCchCopyW(g_root, ARRAYSIZE(g_root), key);
    StringCchPrintfW(g_run, ARRAYSIZE(g_run), L"%s\\Run", key);   /* и автозапуск — понарошку, туда же */
    g_test_root = TRUE;
}

void settings_delete_root(void)
{
    if (g_test_root)                              /* настоящие настройки так не стереть */
        RegDeleteTreeW(HKEY_CURRENT_USER, g_root);
}

#define SUB_KEY_MAX 80   /* «Software\Polka\SearchFolders» и подобное — с запасом */

static BOOL sub_key(const wchar_t *sub, wchar_t *out, size_t cap)
{
    return SUCCEEDED(StringCchPrintfW(out, cap, L"%s\\%s", KEY_MAIN, sub));
}

static DWORD read_dword(const wchar_t *key, const wchar_t *name, DWORD fallback)
{
    DWORD value = 0, size = sizeof value;
    if (RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_DWORD,
                     NULL, &value, &size) == ERROR_SUCCESS)
        return value;
    return fallback;
}

static void write_value(const wchar_t *key, const wchar_t *name, DWORD type, const void *data, DWORD size)
{
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_SET_VALUE,
                        NULL, &k, NULL) != ERROR_SUCCESS)
        return;
    RegSetValueExW(k, name, 0, type, (const BYTE *)data, size);
    RegCloseKey(k);
}

DWORD settings_get(const wchar_t *name, DWORD fallback) { return read_dword(KEY_MAIN, name, fallback); }
void  settings_set(const wchar_t *name, DWORD value)    { write_value(KEY_MAIN, name, REG_DWORD, &value, sizeof value); }

BOOL settings_get_text(const wchar_t *name, wchar_t *out, DWORD cap)
{
    DWORD size = cap * (DWORD)sizeof(wchar_t);
    out[0] = 0;
    return RegGetValueW(HKEY_CURRENT_USER, KEY_MAIN, name, RRF_RT_REG_SZ, NULL, out, &size) == ERROR_SUCCESS &&
           out[0] != 0;
}

void settings_set_text(const wchar_t *name, const wchar_t *text)
{
    if (!text || !text[0]) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, KEY_MAIN, name);
        return;
    }
    write_value(KEY_MAIN, name, REG_SZ, text, (DWORD)((size_t)(lstrlenW(text) + 1) * sizeof(wchar_t)));
}

DWORD settings_sub_get(const wchar_t *sub, const wchar_t *name, DWORD fallback)
{
    wchar_t key[SUB_KEY_MAX];
    return sub_key(sub, key, SUB_KEY_MAX) ? read_dword(key, name, fallback) : fallback;
}

void settings_sub_set(const wchar_t *sub, const wchar_t *name, DWORD value)
{
    wchar_t key[SUB_KEY_MAX];
    if (sub_key(sub, key, SUB_KEY_MAX))
        write_value(key, name, REG_DWORD, &value, sizeof value);
}

void settings_sub_delete(const wchar_t *sub, const wchar_t *name)
{
    wchar_t key[SUB_KEY_MAX];
    if (sub_key(sub, key, SUB_KEY_MAX))
        RegDeleteKeyValueW(HKEY_CURRENT_USER, key, name);
}

void settings_sub_clear(const wchar_t *sub)
{
    wchar_t key[SUB_KEY_MAX];
    if (sub_key(sub, key, SUB_KEY_MAX))
        RegDeleteTreeW(HKEY_CURRENT_USER, key);
}

void settings_sub_enum(const wchar_t *sub, SettingsEnumFn fn, void *ctx)
{
    wchar_t key[SUB_KEY_MAX];
    HKEY k;
    if (!sub_key(sub, key, SUB_KEY_MAX) ||
        RegOpenKeyExW(HKEY_CURRENT_USER, key, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS)
        return;
    for (DWORD i = 0;; i++) {
        wchar_t name[MAX_PATH + 32];
        DWORD name_len = MAX_PATH + 32, type = 0, value = 0, size = sizeof value;
        LONG r = RegEnumValueW(k, i, name, &name_len, NULL, &type, (BYTE *)&value, &size);
        if (r == ERROR_NO_MORE_ITEMS)
            break;
        if (r == ERROR_SUCCESS && type == REG_DWORD)
            fn(name, value, ctx);
    }
    RegCloseKey(k);
}

wchar_t *settings_sub_get_list(const wchar_t *sub, const wchar_t *name)
{
    wchar_t key[SUB_KEY_MAX];
    DWORD size = 0;
    if (!sub_key(sub, key, SUB_KEY_MAX) ||
        RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_MULTI_SZ, NULL, NULL, &size) != ERROR_SUCCESS || !size)
        return NULL;
    /* Два лишних нуля в конце: чужая правка реестра не оставит список без конца. */
    wchar_t *list = calloc(size / sizeof(wchar_t) + 3, sizeof(wchar_t));
    if (list && RegGetValueW(HKEY_CURRENT_USER, key, name, RRF_RT_REG_MULTI_SZ, NULL, list, &size) != ERROR_SUCCESS) {
        free(list);                              /* между двумя чтениями список успели поменять */
        list = NULL;
    }
    return list;
}

void settings_sub_set_list(const wchar_t *sub, const wchar_t *name, const wchar_t *const *lines, int count)
{
    wchar_t key[SUB_KEY_MAX];
    size_t chars = 1;
    for (int i = 0; i < count; i++)
        chars += (size_t)lstrlenW(lines[i]) + 1;
    wchar_t *list = calloc(chars, sizeof(wchar_t));
    if (!list || !sub_key(sub, key, SUB_KEY_MAX)) {
        free(list);
        return;
    }
    size_t at = 0;
    for (int i = 0; i < count; i++) {
        size_t len = (size_t)lstrlenW(lines[i]) + 1;
        CopyMemory(list + at, lines[i], len * sizeof(wchar_t));
        at += len;
    }
    write_value(key, name, REG_MULTI_SZ, list, (DWORD)(chars * sizeof(wchar_t)));
    free(list);
}

/* «Недавние» хранятся одной строкой REG_MULTI_SZ: путь\0путь\0\0 */
int settings_recent_get(wchar_t out[][MAX_PATH], int cap)
{
    static wchar_t buf[RECENT_MAX * MAX_PATH + 2];
    DWORD size = sizeof buf;
    int n = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, KEY_MAIN, RECENT, RRF_RT_REG_MULTI_SZ,
                     NULL, buf, &size) != ERROR_SUCCESS)
        return 0;
    for (const wchar_t *p = buf; *p && n < cap; p += lstrlenW(p) + 1)
        StringCchCopyW(out[n++], MAX_PATH, p);
    return n;
}

static void recent_save(wchar_t list[][MAX_PATH], int n)
{
    static wchar_t buf[RECENT_MAX * MAX_PATH + 2];
    size_t at = 0;
    for (int i = 0; i < n; i++) {
        size_t len = (size_t)lstrlenW(list[i]) + 1;
        CopyMemory(buf + at, list[i], len * sizeof(wchar_t));
        at += len;
    }
    buf[at++] = 0;
    write_value(KEY_MAIN, RECENT, REG_MULTI_SZ, buf, (DWORD)(at * sizeof(wchar_t)));
}

void settings_recent_push(const wchar_t *path)
{
    static wchar_t list[RECENT_MAX + 1][MAX_PATH];
    int n = settings_recent_get(list + 1, RECENT_MAX);
    StringCchCopyW(list[0], MAX_PATH, path);
    int kept = 1;
    for (int i = 1; i <= n && kept < RECENT_MAX; i++)
        if (lstrcmpiW(list[i], path) != 0)
            StringCchCopyW(list[kept++], MAX_PATH, list[i]);
    recent_save(list, kept);
}

void settings_recent_clear(void) { RegDeleteKeyValueW(HKEY_CURRENT_USER, KEY_MAIN, RECENT); }

void settings_recent_remove(const wchar_t *path)
{
    static wchar_t list[RECENT_MAX][MAX_PATH];
    int n = settings_recent_get(list, RECENT_MAX), kept = 0;
    for (int i = 0; i < n; i++)
        if (lstrcmpiW(list[i], path) != 0)
            StringCchCopyW(list[kept++], MAX_PATH, list[i]);
    recent_save(list, kept);
}

/* Строка для Run: путь к нашему exe в кавычках (в пути бывают пробелы). */
static BOOL our_command(wchar_t *out, size_t cap)
{
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH)
        return FALSE;
    return SUCCEEDED(StringCchPrintfW(out, cap, L"\"%s\"", exe));
}

BOOL settings_autostart_get(void)
{
    wchar_t want[MAX_PATH + 4], have[MAX_PATH + 4];
    DWORD size = sizeof have;
    if (!our_command(want, MAX_PATH + 4))
        return FALSE;
    if (RegGetValueW(HKEY_CURRENT_USER, KEY_RUN, RUN_VALUE, RRF_RT_REG_SZ,
                     NULL, have, &size) != ERROR_SUCCESS)
        return FALSE;
    /* Если exe перенесли в другую папку, старая запись уже не наша. */
    return lstrcmpiW(want, have) == 0;
}

void settings_autostart_set(BOOL on)
{
    if (!on) {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, KEY_RUN, RUN_VALUE);
        return;
    }
    wchar_t cmd[MAX_PATH + 4];
    if (our_command(cmd, MAX_PATH + 4))
        write_value(KEY_RUN, RUN_VALUE, REG_SZ, cmd,
                    (DWORD)((size_t)(lstrlenW(cmd) + 1) * sizeof(wchar_t)));
}
