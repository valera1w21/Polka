#define COBJMACROS
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <knownfolders.h>
#include <strsafe.h>
#include <stdlib.h>
#include "filesearch.h"

#define SEARCH_TIME_LIMIT_MS 6000

typedef struct {
    HWND    hwnd;
    UINT    msg;
    LONG    generation;
    wchar_t query[64];
} Job;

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
            SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_NORMALDISPLAY, &name))) {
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
    CoUninitialize();
    if (!res || !PostMessageW(job->hwnd, job->msg, (WPARAM)job->generation, (LPARAM)res))
        free(res);
    free(job);
    InterlockedExchange(&g_running, 0);
    return 0;
}

BOOL filesearch_start(HWND hwnd, UINT msg, const wchar_t *query, LONG generation)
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
    HANDLE t = CreateThread(NULL, 0, worker, job, 0, NULL);
    if (!t) {
        free(job);
        InterlockedExchange(&g_running, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}
