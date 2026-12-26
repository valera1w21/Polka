#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <knownfolders.h>
#include <strsafe.h>
#include <stdlib.h>
#include "filesearch.h"
#include "fileicon.h"

#define SEARCH_TIME_LIMIT_MS 6000
#define WALK_TIME_LIMIT_MS   2500     /* свой обход папок — не дольше 2,5 секунды */
#define WALK_MAX_ENTRIES     200000   /* и не больше стольких имён */
#define WALK_MAX_FOUND       24       /* остальное место — индексу Windows */
#define WALK_HITS_MAX        (WALK_MAX_FOUND * 4)   /* находим с запасом, лучшее выберем сортировкой */

typedef struct {
    wchar_t path[MAX_PATH];
    int     depth;                    /* на сколько уровней вглубь смотреть */
} Place;

typedef struct {
    HWND    hwnd;
    UINT    msg;
    LONG    generation;
    wchar_t query[64];
    Place   places[FILESEARCH_DIRS_MAX + 3];
    int     place_count;
} Job;

/* Найденное своим обходом: потом сортируем — сначала имя начинается с запроса,
   потом более свежие файлы (только что скачанное — наверх). */
typedef struct {
    FoundFile file;
    int       score;
    ULONGLONG written;
} Hit;

typedef struct {
    const wchar_t *query;
    Hit           *hits;
    int            count;
    DWORD          started;
    DWORD          seen;
} Walk;

static volatile LONG g_running;

BOOL filesearch_running(void) { return g_running != 0; }

/* В адресе search-ms служебные знаки (& = % : \ и т.п.) пишутся как %XX. */
static void encode(const wchar_t *text, wchar_t *out, size_t cap)
{
    size_t n = 0;
    for (const wchar_t *c = text; *c && n + 4 < cap; c++) {
        BOOL plain = (*c >= L'0' && *c <= L'9') || (*c >= L'a' && *c <= L'z') ||
                     (*c >= L'A' && *c <= L'Z') || *c >= 0x80 || *c == L'-' || *c == L'_' || *c == L'.';
        if (plain) {
            out[n++] = *c;
        } else {
            StringCchPrintfW(out + n, cap - n, L"%%%02X", (unsigned)(*c & 0xFF));
            n += 3;
        }
    }
    out[n] = 0;
}

void filesearch_explorer_uri(const wchar_t *query, wchar_t *out, size_t cap)
{
    wchar_t q[200], where[MAX_PATH * 3];
    PWSTR profile = NULL;
    encode(query, q, ARRAYSIZE(q));
    where[0] = 0;
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_Profile, 0, NULL, &profile))) {
        encode(profile, where, ARRAYSIZE(where));
        CoTaskMemFree(profile);
    }
    StringCchPrintfW(out, cap, L"search-ms:displayname=%s&query=%s&crumb=location:%s", q, q, where);
}

static void lower(const wchar_t *in, wchar_t *out, int cap)
{
    StringCchCopyW(out, (size_t)cap, in);
    CharLowerBuffW(out, (DWORD)lstrlenW(out));
}

BOOL filesearch_name_matches(const wchar_t *name, const wchar_t *query)
{
    wchar_t n[MAX_PATH], q[64];
    lower(name, n, MAX_PATH);
    lower(query, q, 64);
    BOOL any = FALSE;
    for (wchar_t *ctx = NULL, *word = wcstok(q, L" ", &ctx); word; word = wcstok(NULL, L" ", &ctx)) {
        if (!wcsstr(n, word))
            return FALSE;
        any = TRUE;
    }
    return any;
}

static BOOL starts_with(const wchar_t *name, const wchar_t *query)
{
    wchar_t n[MAX_PATH], q[64];
    lower(name, n, MAX_PATH);
    lower(query, q, 64);
    return wcsncmp(n, q, wcslen(q)) == 0;
}

/* Куда не заходим: скрытые и системные папки, ссылки (чтобы не ходить по кругу),
   корзина, Windows, node_modules и .git — там тысячи файлов, которые не ищут. */
static BOOL skip_dir(const WIN32_FIND_DATAW *fd)
{
    static const wchar_t *const kSkip[] = {
        L"node_modules", L"$RECYCLE.BIN", L"System Volume Information", L"Windows",
        L"AppData", L"__pycache__", L"obj", L"steamapps",
    };
    if (fd->cFileName[0] == L'.' ||
        (fd->dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_REPARSE_POINT)))
        return TRUE;
    for (size_t i = 0; i < ARRAYSIZE(kSkip); i++)
        if (!lstrcmpiW(fd->cFileName, kSkip[i]))
            return TRUE;
    return FALSE;
}

static BOOL walk_over(const Walk *w)
{
    return w->count >= WALK_HITS_MAX || w->seen >= WALK_MAX_ENTRIES ||
           GetTickCount() - w->started >= WALK_TIME_LIMIT_MS;
}

static BOOL known(const Walk *w, const wchar_t *path)
{
    for (int i = 0; i < w->count; i++)
        if (!lstrcmpiW(w->hits[i].file.path, path))
            return TRUE;
    return FALSE;
}

static void walk(Walk *w, const wchar_t *dir, int depth)
{
    wchar_t mask[MAX_PATH], full[MAX_PATH];
    WIN32_FIND_DATAW fd;
    if (FAILED(StringCchPrintfW(mask, MAX_PATH, L"%s\\*", dir)))
        return;
    HANDLE h = FindFirstFileExW(mask, FindExInfoBasic, &fd, FindExSearchNameMatch, NULL, FIND_FIRST_EX_LARGE_FETCH);
    if (h == INVALID_HANDLE_VALUE)
        return;
    do {
        if (!lstrcmpW(fd.cFileName, L".") || !lstrcmpW(fd.cFileName, L".."))
            continue;
        w->seen++;
        BOOL is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (FAILED(StringCchPrintfW(full, MAX_PATH, L"%s\\%s", dir, fd.cFileName)))
            continue;
        /* Место проверяем здесь же, а не только в условии цикла: во вложенную папку
           заходим, не дожидаясь его, а первой в ней может оказаться не «.», а сразу
           подходящее имя (так бывает на сетевых и «облачных» дисках). */
        if (w->count < WALK_HITS_MAX && !(fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) &&
            filesearch_name_matches(fd.cFileName, w->query) && !known(w, full)) {
            Hit *hit = &w->hits[w->count++];
            StringCchCopyW(hit->file.path, MAX_PATH, full);
            StringCchCopyW(hit->file.name, 128, fd.cFileName);
            hit->file.folder = is_dir;
            hit->file.own_place = TRUE;
            hit->score = starts_with(fd.cFileName, w->query) ? 1 : 0;
            hit->written = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
        }
        if (is_dir && depth > 1 && !skip_dir(&fd))
            walk(w, full, depth - 1);
    } while (!walk_over(w) && FindNextFileW(h, &fd));
    FindClose(h);
}

static int compare_hits(const void *a, const void *b)
{
    const Hit *x = a, *y = b;
    if (x->score != y->score)
        return y->score - x->score;
    return y->written > x->written ? 1 : y->written < x->written ? -1 : 0;
}

/* Лучшее из найденного — в out, не больше cap штук. */
static int best_hits(Walk *w, FoundFile *out, int cap)
{
    int n = 0;
    qsort(w->hits, (size_t)w->count, sizeof(Hit), compare_hits);
    for (int i = 0; i < w->count && n < cap; i++)
        out[n++] = w->hits[i].file;
    return n;
}

int filesearch_walk_dir(const wchar_t *dir, int depth, const wchar_t *query, FoundFile *out, int cap)
{
    Walk w = { query, calloc(WALK_HITS_MAX, sizeof(Hit)), 0, GetTickCount(), 0 };
    int n = 0;
    if (w.hits) {
        walk(&w, dir, depth);
        n = best_hits(&w, out, cap);
        free(w.hits);
    }
    return n;
}

/* Обход своих мест: сначала Загрузки, потом Рабочий стол, Документы, твои папки.
   Порядок мест важен — если время кончится, самое нужное уже просмотрено. */
static void walk_places(const Job *job, FileResults *res)
{
    Walk w = { job->query, calloc(WALK_HITS_MAX, sizeof(Hit)), 0, GetTickCount(), 0 };
    if (!w.hits)
        return;
    for (int i = 0; i < job->place_count && !walk_over(&w); i++)
        walk(&w, job->places[i].path, job->places[i].depth);
    res->count = best_hits(&w, res->files, WALK_MAX_FOUND);
    free(w.hits);
}

static BOOL already_found(const FileResults *res, const wchar_t *path)
{
    for (int i = 0; i < res->count; i++)
        if (!lstrcmpiW(res->files[i].path, path))
            return TRUE;
    return FALSE;
}

static DWORD WINAPI worker(void *param)
{
    Job *job = param;
    FileResults *res = calloc(1, sizeof *res);
    IShellItem *folder = NULL;
    IEnumShellItems *items = NULL;
    IShellItem *item = NULL;
    wchar_t uri[MAX_PATH * 4];
    DWORD started = GetTickCount();

    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (!res)
        goto done;
    res->generation = job->generation;
    walk_places(job, res);
    filesearch_explorer_uri(job->query, uri, ARRAYSIZE(uri));

    /* Папка «результаты поиска» — та же, что открывает Проводник; её содержимое
       Windows берёт из индекса. */
    if (FAILED(SHCreateItemFromParsingName(uri, NULL, &IID_IShellItem, (void **)&folder)) ||
        FAILED(IShellItem_BindToHandler(folder, NULL, &BHID_EnumItems, &IID_IEnumShellItems, (void **)&items))) {
        res->failed = TRUE;
        goto done;
    }
    while (res->count < FILESEARCH_MAX && GetTickCount() - started < SEARCH_TIME_LIMIT_MS &&
           IEnumShellItems_Next(items, 1, &item, NULL) == S_OK) {
        PWSTR path = NULL, name = NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &path)) &&
            SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name)) &&
            !already_found(res, path)) {
            FoundFile *f = &res->files[res->count++];
            StringCchCopyW(f->path, MAX_PATH, path);
            StringCchCopyW(f->name, 128, name);
            DWORD attrs = GetFileAttributesW(path);
            f->folder = attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
        }
        CoTaskMemFree(path);
        CoTaskMemFree(name);
        IShellItem_Release(item);
    }

done:
    if (items) IEnumShellItems_Release(items);
    if (folder) IShellItem_Release(folder);
    /* Значки — тоже здесь, в фоне: за значком Windows лезет в сам файл,
       а сорок файлов подряд в потоке окна — это заметная заминка. */
    for (int i = 0; res && i < res->count; i++)
        res->files[i].icon = fileicon_of(res->files[i].path, res->files[i].folder);
    CoUninitialize();
    if (!res || !PostMessageW(job->hwnd, job->msg, (WPARAM)job->generation, (LPARAM)res))
        free(res);
    free(job);
    InterlockedExchange(&g_running, 0);
    return 0;
}

static void add_place(Job *job, const wchar_t *path, int depth)
{
    if (!path[0] || job->place_count >= (int)ARRAYSIZE(job->places))
        return;
    for (int i = 0; i < job->place_count; i++)      /* одна и та же папка — один раз */
        if (!lstrcmpiW(job->places[i].path, path))
            return;
    Place *p = &job->places[job->place_count++];
    StringCchCopyW(p->path, MAX_PATH, path);
    size_t len = wcslen(p->path);
    if (len > 0 && p->path[len - 1] == L'\\')       /* «D:\» → «D:» — слэш добавим сами */
        p->path[len - 1] = 0;
    p->depth = depth;
}

static void add_known(Job *job, REFKNOWNFOLDERID id, int depth)
{
    PWSTR path = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(id, 0, NULL, &path)))
        add_place(job, path, depth);
    CoTaskMemFree(path);
}

BOOL filesearch_start(HWND hwnd, UINT msg, const wchar_t *query, LONG generation,
                      const wchar_t (*dirs)[MAX_PATH], int dir_count)
{
    if (InterlockedCompareExchange(&g_running, 1, 0) != 0)
        return FALSE;
    Job *job = calloc(1, sizeof *job);
    if (!job) {
        InterlockedExchange(&g_running, 0);
        return FALSE;
    }
    job->hwnd = hwnd;
    job->msg = msg;
    job->generation = generation;
    StringCchCopyW(job->query, ARRAYSIZE(job->query), query);
    add_known(job, &FOLDERID_Downloads, 3);
    add_known(job, &FOLDERID_Desktop, 3);
    add_known(job, &FOLDERID_Documents, 4);
    for (int i = 0; i < dir_count && i < FILESEARCH_DIRS_MAX; i++)
        add_place(job, dirs[i], 6);
    HANDLE t = CreateThread(NULL, 0, worker, job, 0, NULL);
    if (!t) {
        free(job);
        InterlockedExchange(&g_running, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}
