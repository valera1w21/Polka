#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <stdarg.h>
#include <stdlib.h>
#include "backup.h"
#include "groups.h"
#include "items.h"
#include "prefs.h"
#include "settings.h"
#include "search_dirs.h"
#include "filetext.h"
#include "lang.h"

#define MAGIC        L"polka-backup"
#define VERSION      1
#define FILE_MAX     (8u << 20)       /* сохранённая полка — килобайты; 8 МБ — с большим запасом */
#define ENTRIES_MAX  6000             /* больше строк из файла не берём */
#define PROFILE_MARK L"%USERPROFILE%"
#define AUTOSTART    L"Autostart"     /* строка в [settings]: запускать ли вместе с Windows */
#define PIN_AUTO_TEXT L"auto"         /* в [Pins] вместо номера группы: «подобрать самой» */

/* Что попадает в файл кроме настроек-чисел. Служебное (уже показанное
   приветствие, какую версию пропустить) с собой не берём. */
static const Pref kNotSaved[] = { PREF_WELCOMED };
static const TextPref kTexts[] = { TEXT_CLASSIC_ICONS };
/* Путь к «Глазку» — это «какую программу запустить по кнопке „Посмотреть всё“».
   Из файла такое не берём: файл мог прислать кто угодно. Полка 1.3.4 этот путь
   сохраняла — такую строку в старом файле молча пропускаем, это не ошибка. */
static const TextPref kNeverLoaded[] = { TEXT_GLAZOK };

typedef enum {
    SEC_NONE, SEC_SETTINGS, SEC_TEXTS, SEC_GROUPS, SEC_PINS, SEC_HIDDEN, SEC_FOLDERS, SEC_RECENT,
    SEC_ORDER,                        /* + номер группы */
} Section;

/* Разделы «число <Tab> путь» — как подразделы реестра. */
static const struct { Section section; const wchar_t *name; } kTables[] = {
    { SEC_GROUPS, SUB_GROUPS }, { SEC_PINS, SUB_PINS }, { SEC_HIDDEN, SUB_HIDDEN }, { SEC_FOLDERS, SUB_SEARCH_DIRS },
};

/* ---------- Пути ---------- */

void backup_pack_path(const wchar_t *path, const wchar_t *profile, wchar_t *out, size_t cap)
{
    int len = lstrlenW(profile);
    if (len > 0 && StrCmpNIW(path, profile, len) == 0 && (path[len] == L'\\' || path[len] == 0))
        StringCchPrintfW(out, cap, L"%s%s", PROFILE_MARK, path + len);   /* метка — словом, а не в формате: в ней знаки % */
    else
        StringCchCopyW(out, cap, path);
}

void backup_unpack_path(const wchar_t *text, const wchar_t *profile, wchar_t *out, size_t cap)
{
    int len = lstrlenW(PROFILE_MARK);
    out[0] = 0;
    if (StrCmpNIW(text, PROFILE_MARK, len) == 0 && (text[len] == L'\\' || text[len] == 0)) {
        if (FAILED(StringCchPrintfW(out, cap, L"%s%s", profile, text + len)))
            out[0] = 0;                           /* не влезло — такой путь не годится */
    } else if (FAILED(StringCchCopyW(out, cap, text))) {
        out[0] = 0;
    }
}

static BOOL scheme_char(wchar_t c)
{
    return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') ||
           c == L'.' || c == L'-' || c == L'+';
}

BOOL backup_path_ok(const wchar_t *path, BOOL allow_address)
{
    int len = lstrlenW(path);
    if (len < 3 || len >= MAX_PATH)
        return FALSE;
    for (const wchar_t *p = path; *p; p++)
        if (*p < L' ')
            return FALSE;                         /* управляющие знаки в пути — что-то не то */
    /* Свой диск: «C:\…». Сетевое («\\сервер\…») не берём: Полка заглядывает в каждый
       путь при перечитывании, а такое обращение отдаёт чужому серверу имя пользователя. */
    if (((path[0] >= L'a' && path[0] <= L'z') || (path[0] >= L'A' && path[0] <= L'Z')) &&
        path[1] == L':' && path[2] == L'\\')
        return TRUE;
    if (!allow_address)
        return FALSE;
    /* Адрес игры: слово, «://» и дальше без пробелов и кавычек. */
    const wchar_t *sep = wcsstr(path, L"://");
    if (!sep || sep == path || !sep[3])
        return FALSE;
    for (const wchar_t *p = path; p < sep; p++)
        if (!scheme_char(*p))
            return FALSE;
    for (const wchar_t *p = sep + 3; *p; p++)
        if (*p == L' ' || *p == L'"' || *p == L'\\')
            return FALSE;
    return TRUE;
}

static void profile_dir(wchar_t *out, size_t cap)
{
    PWSTR dir = NULL;
    out[0] = 0;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Profile, 0, NULL, &dir)))
        StringCchCopyW(out, cap, dir);
    CoTaskMemFree(dir);
    PathRemoveBackslashW(out);
}

/* ---------- Сохранить ---------- */

typedef struct {
    wchar_t *text;
    size_t   len, cap;
    BOOL     failed;                  /* не хватило памяти — файл не пишем */
    wchar_t  profile[MAX_PATH];
} Out;

static void out_add(Out *o, const wchar_t *text)
{
    size_t len = (size_t)lstrlenW(text);
    if (o->len + len + 1 > o->cap) {
        size_t cap = (o->cap ? o->cap * 2 : 4096) + len;
        wchar_t *grown = realloc(o->text, cap * sizeof(wchar_t));
        if (!grown) {
            o->failed = TRUE;
            return;
        }
        o->text = grown;
        o->cap = cap;
    }
    CopyMemory(o->text + o->len, text, (len + 1) * sizeof(wchar_t));
    o->len += len;
}

static void out_line(Out *o, const wchar_t *format, ...)
{
    wchar_t line[MAX_PATH * 2];
    va_list args;
    va_start(args, format);
    if (SUCCEEDED(StringCchVPrintfW(line, ARRAYSIZE(line), format, args))) {
        out_add(o, line);
        out_add(o, L"\r\n");
    }
    va_end(args);
}

static void out_path(Out *o, const wchar_t *prefix, const wchar_t *path)
{
    wchar_t packed[MAX_PATH + 16];
    backup_pack_path(path, o->profile, packed, ARRAYSIZE(packed));
    out_line(o, L"%s%s", prefix, packed);
}

static void save_table_row(const wchar_t *path, DWORD value, void *ctx)
{
    wchar_t number[16];
    if (value == (DWORD)PIN_AUTO)
        StringCchCopyW(number, ARRAYSIZE(number), PIN_AUTO_TEXT L"\t");
    else
        StringCchPrintfW(number, ARRAYSIZE(number), L"%lu\t", value);
    out_path(ctx, number, path);
}

static void save_list(Out *o, const wchar_t *list)
{
    for (const wchar_t *p = list; p && *p; p += lstrlenW(p) + 1)
        out_path(o, L"", p);
}

static BOOL not_saved(Pref p)
{
    for (size_t i = 0; i < ARRAYSIZE(kNotSaved); i++)
        if (kNotSaved[i] == p)
            return TRUE;
    return FALSE;
}

BOOL backup_save(const wchar_t *file)
{
    static wchar_t recent[RECENT_MAX][MAX_PATH];
    Out o;
    wchar_t text[MAX_PATH];
    ZeroMemory(&o, sizeof o);
    profile_dir(o.profile, MAX_PATH);

    out_line(&o, TR(L"# Полка: сохранённая полка. Это обычный текст — можно открыть Блокнотом."));
    out_line(&o, TR(L"# Вернуть: Полка → Настройки (F9) → «Загрузить полку из файла…»"));
    out_line(&o, L"%s %d", MAGIC, VERSION);
    out_line(&o, L"");
    out_line(&o, L"[settings]");
    for (int p = 0; p < PREF_COUNT; p++)
        if (!not_saved((Pref)p))
            out_line(&o, L"%s=%lu", pref_name((Pref)p), pref_get((Pref)p));
    out_line(&o, L"%s=%d", AUTOSTART, settings_autostart_get() ? 1 : 0);
    out_line(&o, L"");
    out_line(&o, L"[texts]");
    for (size_t i = 0; i < ARRAYSIZE(kTexts); i++)
        if (pref_text(kTexts[i], text, MAX_PATH)) {
            wchar_t prefix[48];
            StringCchPrintfW(prefix, ARRAYSIZE(prefix), L"%s=", pref_text_name(kTexts[i]));
            out_path(&o, prefix, text);
        }
    for (size_t i = 0; i < ARRAYSIZE(kTables); i++) {
        out_line(&o, L"");
        out_line(&o, L"[%s]", kTables[i].name);
        settings_sub_enum(kTables[i].name, save_table_row, &o);
    }
    for (int g = 0; g < GROUP_COUNT; g++) {
        wchar_t name[8];
        StringCchPrintfW(name, ARRAYSIZE(name), L"%d", g);
        wchar_t *list = settings_sub_get_list(SUB_ORDER, name);
        out_line(&o, L"");
        out_line(&o, L"[%s %d]", SUB_ORDER, g);
        save_list(&o, list);
        free(list);
    }
    out_line(&o, L"");
    out_line(&o, L"[Recent]");
    int n = settings_recent_get(recent, RECENT_MAX);
    for (int i = 0; i < n; i++)
        out_path(&o, L"", recent[i]);

    /* В файл — UTF-8 с меткой в начале, чтобы Блокнот показал русские буквы. */
    BOOL saved = FALSE;
    int bytes = o.failed || !o.text ? 0 : WideCharToMultiByte(CP_UTF8, 0, o.text, (int)o.len, NULL, 0, NULL, NULL);
    char *utf8 = bytes > 0 ? malloc((size_t)bytes + 3) : NULL;
    if (utf8) {
        CopyMemory(utf8, "\xEF\xBB\xBF", 3);
        WideCharToMultiByte(CP_UTF8, 0, o.text, (int)o.len, utf8 + 3, bytes, NULL, NULL);
        saved = filetext_write(file, utf8, (DWORD)bytes + 3);
    }
    free(utf8);
    free(o.text);
    return saved;
}

/* ---------- Загрузить ---------- */

typedef struct {
    Section section;
    int     group;                    /* для SEC_ORDER */
    DWORD   number;
    wchar_t name[40];                 /* для [settings] и [texts] */
    wchar_t path[MAX_PATH];
} Entry;

typedef struct {
    Entry       *entries;
    int          count;
    BackupReport report;
    wchar_t      profile[MAX_PATH];
} In;

static Entry *in_push(In *in, Section section)
{
    if (in->count >= ENTRIES_MAX) {
        in->report.skipped++;
        return NULL;
    }
    Entry *e = &in->entries[in->count++];
    ZeroMemory(e, sizeof *e);
    e->section = section;
    return e;
}

/* «[Groups]», «[Order 2]» → какой это раздел. Незнакомые разделы пропускаются целиком:
   файл от более новой Полки с новым разделом всё равно загрузится. */
static Section section_of(const wchar_t *line, int *group)
{
    wchar_t name[32];
    const wchar_t *end = wcschr(line, L']');
    if (!end || end - line - 1 >= (ptrdiff_t)ARRAYSIZE(name))
        return SEC_NONE;
    StringCchCopyNW(name, ARRAYSIZE(name), line + 1, (size_t)(end - line - 1));
    if (!lstrcmpiW(name, L"settings")) return SEC_SETTINGS;
    if (!lstrcmpiW(name, L"texts"))    return SEC_TEXTS;
    if (!lstrcmpiW(name, L"Recent"))   return SEC_RECENT;
    for (size_t i = 0; i < ARRAYSIZE(kTables); i++)
        if (!lstrcmpiW(name, kTables[i].name))
            return kTables[i].section;
    int len = lstrlenW(SUB_ORDER);
    if (StrCmpNIW(name, SUB_ORDER, len) == 0 && name[len] == L' ' &&
        name[len + 1] >= L'0' && name[len + 1] < L'0' + GROUP_COUNT && !name[len + 2]) {
        *group = name[len + 1] - L'0';
        return SEC_ORDER;
    }
    return SEC_NONE;
}

/* Число в начале строки; *rest — что после него. FALSE — там не число. */
static BOOL leading_number(const wchar_t *text, DWORD *value, const wchar_t **rest)
{
    wchar_t *end = NULL;
    if (*text < L'0' || *text > L'9')
        return FALSE;
    unsigned long v = wcstoul(text, &end, 10);
    *value = (DWORD)v;
    *rest = end;
    return end != text && v <= 0xFFFFFFFFul;
}

/* Путь из файла: развернуть %USERPROFILE% и проверить. */
static BOOL take_path(In *in, const wchar_t *text, BOOL allow_address, wchar_t *out)
{
    backup_unpack_path(text, in->profile, out, MAX_PATH);
    return backup_path_ok(out, allow_address);
}

static void parse_setting(In *in, const wchar_t *line)
{
    const wchar_t *eq = wcschr(line, L'=');
    DWORD value;
    const wchar_t *rest;
    Entry *e;
    if (!eq || eq == line || eq - line >= 40 || !leading_number(eq + 1, &value, &rest) || *rest) {
        in->report.skipped++;
        return;
    }
    if (!(e = in_push(in, SEC_SETTINGS)))
        return;
    StringCchCopyNW(e->name, ARRAYSIZE(e->name), line, (size_t)(eq - line));
    e->number = value;
}

static void parse_text(In *in, const wchar_t *line)
{
    const wchar_t *eq = wcschr(line, L'=');
    wchar_t path[MAX_PATH];
    Entry *e;
    if (!eq || eq == line || eq - line >= 40 || !take_path(in, eq + 1, FALSE, path)) {
        in->report.skipped++;
        return;
    }
    if (!(e = in_push(in, SEC_TEXTS)))
        return;
    StringCchCopyNW(e->name, ARRAYSIZE(e->name), line, (size_t)(eq - line));
    StringCchCopyW(e->path, MAX_PATH, path);
}

/* «число <Tab> путь». У своих значков вместо числа бывает «auto». */
static void parse_table_row(In *in, Section section, const wchar_t *line)
{
    DWORD value = 0;
    const wchar_t *rest = line;
    wchar_t path[MAX_PATH];
    BOOL automatic = section == SEC_PINS && StrCmpNIW(line, PIN_AUTO_TEXT L"\t", lstrlenW(PIN_AUTO_TEXT) + 1) == 0;
    if (automatic) {
        value = (DWORD)PIN_AUTO;
        rest = line + lstrlenW(PIN_AUTO_TEXT);
    } else if (!leading_number(line, &value, &rest)) {
        in->report.skipped++;
        return;
    }
    /* Группа — одна из трёх; «убрано» и «искать тут» — просто отметка. */
    BOOL number_ok = section == SEC_GROUPS ? value < GROUP_COUNT
                   : section == SEC_PINS   ? automatic || value < GROUP_COUNT
                   : value == 1;
    /* Свои значки и папки для поиска — только файлы и папки на диске; в остальных
       разделах встречаются и адреса игр (steam://…). */
    BOOL address = section == SEC_GROUPS || section == SEC_HIDDEN;
    if (!number_ok || *rest != L'\t' || !take_path(in, rest + 1, address, path)) {
        in->report.skipped++;
        return;
    }
    Entry *e = in_push(in, section);
    if (!e)
        return;
    e->number = value;
    StringCchCopyW(e->path, MAX_PATH, path);
}

static void parse_list_row(In *in, Section section, int group, const wchar_t *line)
{
    wchar_t path[MAX_PATH];
    if (!take_path(in, line, TRUE, path)) {
        in->report.skipped++;
        return;
    }
    Entry *e = in_push(in, section);
    if (!e)
        return;
    e->group = group;
    StringCchCopyW(e->path, MAX_PATH, path);
}

/* Разобрать текст файла в список строк. Ничего не меняет. */
static BackupResult parse(In *in, wchar_t *text)
{
    Section section = SEC_NONE;
    int group = 0;
    BOOL header = FALSE;
    for (wchar_t *line = text; line && *line; ) {
        wchar_t *next = wcschr(line, L'\n');
        if (next)
            *next++ = 0;
        int len = lstrlenW(line);
        while (len > 0 && (line[len - 1] == L'\r' || line[len - 1] == L' '))
            line[--len] = 0;
        if (len == 0 || line[0] == L'#') {
            line = next;
            continue;
        }
        if (!header) {                            /* первая настоящая строка: «polka-backup 1» */
            int magic = lstrlenW(MAGIC);
            DWORD version;
            const wchar_t *rest;
            if (StrCmpNW(line, MAGIC, magic) != 0 || line[magic] != L' ' ||
                !leading_number(line + magic + 1, &version, &rest) || *rest || version < 1)
                return BACKUP_NOT_OURS;
            if (version > VERSION)
                return BACKUP_NEWER;
            header = TRUE;
        } else if (line[0] == L'[') {
            section = section_of(line, &group);
        } else if (section == SEC_SETTINGS) {
            parse_setting(in, line);
        } else if (section == SEC_TEXTS) {
            parse_text(in, line);
        } else if (section == SEC_RECENT || section == SEC_ORDER) {
            parse_list_row(in, section, group, line);
        } else if (section != SEC_NONE) {
            parse_table_row(in, section, line);
        }
        line = next;
    }
    return header ? BACKUP_OK : BACKUP_NOT_OURS;
}

static void apply_setting(In *in, const Entry *e)
{
    if (!lstrcmpiW(e->name, AUTOSTART) && e->number <= 1) {
        settings_autostart_set(e->number == 1);
        in->report.settings++;
        return;
    }
    for (int p = 0; p < PREF_COUNT; p++)
        if (!lstrcmpiW(e->name, pref_name((Pref)p)) && !not_saved((Pref)p) && e->number < pref_count((Pref)p)) {
            pref_set((Pref)p, e->number);
            in->report.settings++;
            return;
        }
    in->report.skipped++;                         /* незнакомая настройка или значение не из её вариантов */
}

static void apply_text(In *in, const Entry *e)
{
    for (size_t i = 0; i < ARRAYSIZE(kTexts); i++)
        if (!lstrcmpiW(e->name, pref_text_name(kTexts[i]))) {
            pref_set_text(kTexts[i], e->path);
            in->report.settings++;
            return;
        }
    for (size_t i = 0; i < ARRAYSIZE(kNeverLoaded); i++)
        if (!lstrcmpiW(e->name, pref_text_name(kNeverLoaded[i])))
            return;                               /* знакомое, но из файла не берётся */
    in->report.skipped++;
}

/* Свой порядок группы — одним списком, как он и хранится. */
static void apply_order(In *in, int group)
{
    const wchar_t **seq = calloc((size_t)in->count + 1, sizeof *seq);
    wchar_t name[8];
    int n = 0;
    if (!seq)
        return;
    for (int i = 0; i < in->count; i++)
        if (in->entries[i].section == SEC_ORDER && in->entries[i].group == group)
            seq[n++] = in->entries[i].path;
    StringCchPrintfW(name, ARRAYSIZE(name), L"%d", group);
    if (n > 0)
        settings_sub_set_list(SUB_ORDER, name, seq, n);
    in->report.ordered += n;
    free(seq);
}

/* Записать разобранное вместо нынешнего. */
static void apply(In *in)
{
    int folders = 0;
    for (size_t i = 0; i < ARRAYSIZE(kTables); i++)
        settings_sub_clear(kTables[i].name);
    settings_sub_clear(SUB_ORDER);
    settings_recent_clear();

    for (int i = 0; i < in->count; i++) {
        const Entry *e = &in->entries[i];
        switch (e->section) {
        case SEC_SETTINGS: apply_setting(in, e); break;
        case SEC_TEXTS:    apply_text(in, e); break;
        case SEC_GROUPS:   settings_sub_set(SUB_GROUPS, e->path, e->number); in->report.groups++; break;
        case SEC_PINS:     settings_sub_set(SUB_PINS, e->path, e->number); in->report.pins++; break;
        case SEC_HIDDEN:   settings_sub_set(SUB_HIDDEN, e->path, 1); in->report.hidden++; break;
        case SEC_FOLDERS:
            if (folders++ < FILESEARCH_DIRS_MAX) {
                search_dirs_add(e->path);
                in->report.folders++;
            } else {
                in->report.skipped++;
            }
            break;
        default: break;
        }
    }
    for (int g = 0; g < GROUP_COUNT; g++)
        apply_order(in, g);
    /* «Недавние» в файле — свежие первыми; добавляем с конца, чтобы так и осталось. */
    for (int i = in->count - 1; i >= 0; i--)
        if (in->entries[i].section == SEC_RECENT)
            settings_recent_push(in->entries[i].path);
}

BackupResult backup_load(const wchar_t *file, BackupReport *report)
{
    In in;
    DWORD size = 0;
    BackupResult result = BACKUP_CANT_READ;
    ZeroMemory(&in, sizeof in);
    ZeroMemory(report, sizeof *report);

    char *bytes = filetext_read(file, FILE_MAX, &size);
    if (!bytes)
        return BACKUP_CANT_READ;
    const char *start = size >= 3 && !memcmp(bytes, "\xEF\xBB\xBF", 3) ? bytes + 3 : bytes;
    int chars = MultiByteToWideChar(CP_UTF8, 0, start, -1, NULL, 0);
    wchar_t *text = chars > 0 ? malloc((size_t)chars * sizeof(wchar_t)) : NULL;
    in.entries = malloc(ENTRIES_MAX * sizeof(Entry));
    if (text && in.entries && MultiByteToWideChar(CP_UTF8, 0, start, -1, text, chars)) {
        profile_dir(in.profile, MAX_PATH);
        result = parse(&in, text);                /* сначала всё разобрать, и только потом менять */
        if (result == BACKUP_OK) {
            apply(&in);
            *report = in.report;
        }
    }
    free(in.entries);
    free(text);
    free(bytes);
    return result;
}
