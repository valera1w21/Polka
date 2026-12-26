#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <strsafe.h>
#include <stdlib.h>
#include <string.h>
#include "update.h"
#include "version.h"
#include "sysdll.h"
#include "lang.h"

#define MAX_EXE_BYTES  (32u * 1024 * 1024)   /* больше Полка весить не может */
#define MAX_JSON_BYTES (512u * 1024)


/* ---------- winhttp и bcrypt — только из System32 ----------
   Они не из «известных» DLL Windows, поэтому грузим их сами (sysdll.c), чтобы
   чужая winhttp.dll рядом с Polka.exe не подхватилась. Ниже имена функций
   подменены указателями: код вызывает WinHttpOpen(...) как обычно. */
static __typeof__(WinHttpCloseHandle) *p_WinHttpCloseHandle;
static __typeof__(WinHttpConnect) *p_WinHttpConnect;
static __typeof__(WinHttpCrackUrl) *p_WinHttpCrackUrl;
static __typeof__(WinHttpOpen) *p_WinHttpOpen;
static __typeof__(WinHttpOpenRequest) *p_WinHttpOpenRequest;
static __typeof__(WinHttpQueryDataAvailable) *p_WinHttpQueryDataAvailable;
static __typeof__(WinHttpQueryHeaders) *p_WinHttpQueryHeaders;
static __typeof__(WinHttpReadData) *p_WinHttpReadData;
static __typeof__(WinHttpReceiveResponse) *p_WinHttpReceiveResponse;
static __typeof__(WinHttpSendRequest) *p_WinHttpSendRequest;
static __typeof__(WinHttpSetTimeouts) *p_WinHttpSetTimeouts;
static __typeof__(BCryptCloseAlgorithmProvider) *p_BCryptCloseAlgorithmProvider;
static __typeof__(BCryptCreateHash) *p_BCryptCreateHash;
static __typeof__(BCryptDestroyHash) *p_BCryptDestroyHash;
static __typeof__(BCryptDestroyKey) *p_BCryptDestroyKey;
static __typeof__(BCryptFinishHash) *p_BCryptFinishHash;
static __typeof__(BCryptHashData) *p_BCryptHashData;
static __typeof__(BCryptImportKeyPair) *p_BCryptImportKeyPair;
static __typeof__(BCryptOpenAlgorithmProvider) *p_BCryptOpenAlgorithmProvider;
static __typeof__(BCryptVerifySignature) *p_BCryptVerifySignature;

static BOOL load_dlls(void)
{
    static int state;                   /* 0 — не пробовали, 1 — есть, -1 — нет */
    if (state)
        return state > 0;
    state = 1;
    if (!(p_WinHttpCloseHandle = (__typeof__(WinHttpCloseHandle) *)sysdll_proc(L"winhttp.dll", "WinHttpCloseHandle"))) state = -1;
    if (!(p_WinHttpConnect = (__typeof__(WinHttpConnect) *)sysdll_proc(L"winhttp.dll", "WinHttpConnect"))) state = -1;
    if (!(p_WinHttpCrackUrl = (__typeof__(WinHttpCrackUrl) *)sysdll_proc(L"winhttp.dll", "WinHttpCrackUrl"))) state = -1;
    if (!(p_WinHttpOpen = (__typeof__(WinHttpOpen) *)sysdll_proc(L"winhttp.dll", "WinHttpOpen"))) state = -1;
    if (!(p_WinHttpOpenRequest = (__typeof__(WinHttpOpenRequest) *)sysdll_proc(L"winhttp.dll", "WinHttpOpenRequest"))) state = -1;
    if (!(p_WinHttpQueryDataAvailable = (__typeof__(WinHttpQueryDataAvailable) *)sysdll_proc(L"winhttp.dll", "WinHttpQueryDataAvailable"))) state = -1;
    if (!(p_WinHttpQueryHeaders = (__typeof__(WinHttpQueryHeaders) *)sysdll_proc(L"winhttp.dll", "WinHttpQueryHeaders"))) state = -1;
    if (!(p_WinHttpReadData = (__typeof__(WinHttpReadData) *)sysdll_proc(L"winhttp.dll", "WinHttpReadData"))) state = -1;
    if (!(p_WinHttpReceiveResponse = (__typeof__(WinHttpReceiveResponse) *)sysdll_proc(L"winhttp.dll", "WinHttpReceiveResponse"))) state = -1;
    if (!(p_WinHttpSendRequest = (__typeof__(WinHttpSendRequest) *)sysdll_proc(L"winhttp.dll", "WinHttpSendRequest"))) state = -1;
    if (!(p_WinHttpSetTimeouts = (__typeof__(WinHttpSetTimeouts) *)sysdll_proc(L"winhttp.dll", "WinHttpSetTimeouts"))) state = -1;
    if (!(p_BCryptCloseAlgorithmProvider = (__typeof__(BCryptCloseAlgorithmProvider) *)sysdll_proc(L"bcrypt.dll", "BCryptCloseAlgorithmProvider"))) state = -1;
    if (!(p_BCryptCreateHash = (__typeof__(BCryptCreateHash) *)sysdll_proc(L"bcrypt.dll", "BCryptCreateHash"))) state = -1;
    if (!(p_BCryptDestroyHash = (__typeof__(BCryptDestroyHash) *)sysdll_proc(L"bcrypt.dll", "BCryptDestroyHash"))) state = -1;
    if (!(p_BCryptDestroyKey = (__typeof__(BCryptDestroyKey) *)sysdll_proc(L"bcrypt.dll", "BCryptDestroyKey"))) state = -1;
    if (!(p_BCryptFinishHash = (__typeof__(BCryptFinishHash) *)sysdll_proc(L"bcrypt.dll", "BCryptFinishHash"))) state = -1;
    if (!(p_BCryptHashData = (__typeof__(BCryptHashData) *)sysdll_proc(L"bcrypt.dll", "BCryptHashData"))) state = -1;
    if (!(p_BCryptImportKeyPair = (__typeof__(BCryptImportKeyPair) *)sysdll_proc(L"bcrypt.dll", "BCryptImportKeyPair"))) state = -1;
    if (!(p_BCryptOpenAlgorithmProvider = (__typeof__(BCryptOpenAlgorithmProvider) *)sysdll_proc(L"bcrypt.dll", "BCryptOpenAlgorithmProvider"))) state = -1;
    if (!(p_BCryptVerifySignature = (__typeof__(BCryptVerifySignature) *)sysdll_proc(L"bcrypt.dll", "BCryptVerifySignature"))) state = -1;
    return state > 0;
}

#define WinHttpCloseHandle p_WinHttpCloseHandle
#define WinHttpConnect p_WinHttpConnect
#define WinHttpCrackUrl p_WinHttpCrackUrl
#define WinHttpOpen p_WinHttpOpen
#define WinHttpOpenRequest p_WinHttpOpenRequest
#define WinHttpQueryDataAvailable p_WinHttpQueryDataAvailable
#define WinHttpQueryHeaders p_WinHttpQueryHeaders
#define WinHttpReadData p_WinHttpReadData
#define WinHttpReceiveResponse p_WinHttpReceiveResponse
#define WinHttpSendRequest p_WinHttpSendRequest
#define WinHttpSetTimeouts p_WinHttpSetTimeouts
#define BCryptCloseAlgorithmProvider p_BCryptCloseAlgorithmProvider
#define BCryptCreateHash p_BCryptCreateHash
#define BCryptDestroyHash p_BCryptDestroyHash
#define BCryptDestroyKey p_BCryptDestroyKey
#define BCryptFinishHash p_BCryptFinishHash
#define BCryptHashData p_BCryptHashData
#define BCryptImportKeyPair p_BCryptImportKeyPair
#define BCryptOpenAlgorithmProvider p_BCryptOpenAlgorithmProvider
#define BCryptVerifySignature p_BCryptVerifySignature

static volatile LONG g_busy;

BOOL update_busy(void) { return g_busy != 0; }

/* ---------- Версии ---------- */

int update_compare(const wchar_t *a, const wchar_t *b)
{
    while (*a || *b) {
        long x = wcstol(a, (wchar_t **)&a, 10), y = wcstol(b, (wchar_t **)&b, 10);
        if (x != y)
            return x < y ? -1 : 1;
        while (*a && (*a < L'0' || *a > L'9')) a++;
        while (*b && (*b < L'0' || *b > L'9')) b++;
    }
    return 0;
}

/* ---------- Разбор ответа GitHub ----------
   Полноценный разбор JSON тут не нужен: берём три вещи — tag_name, body
   и ссылки browser_download_url. Строки JSON бывают с \n, \" и \uXXXX. */

static void put_utf8(char **o, const char *end, unsigned cp)
{
    char buf[4];
    int n;
    if (cp < 0x80)        { buf[0] = (char)cp; n = 1; }
    else if (cp < 0x800)  { buf[0] = (char)(0xC0 | (cp >> 6)); buf[1] = (char)(0x80 | (cp & 0x3F)); n = 2; }
    else if (cp < 0x10000){ buf[0] = (char)(0xE0 | (cp >> 12)); buf[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
                            buf[2] = (char)(0x80 | (cp & 0x3F)); n = 3; }
    else                  { buf[0] = (char)(0xF0 | (cp >> 18)); buf[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
                            buf[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); buf[3] = (char)(0x80 | (cp & 0x3F)); n = 4; }
    if (*o + n < end) {
        memcpy(*o, buf, (size_t)n);
        *o += n;
    }
}

static unsigned hex4(const char *p)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
        else return 0xFFFFFFFFu;
    }
    return v;
}

/* p указывает на открывающую кавычку. Пишет строку в UTF-16. Возвращает конец строки. */
static const char *read_string(const char *p, wchar_t *out, int cap)
{
    char *buf = malloc(8192), *o = buf, *end = buf + 8191;
    out[0] = 0;
    if (!buf || *p != '"')
        return free(buf), p;
    for (p++; *p && *p != '"'; p++) {
        if (*p != '\\') {
            if (o < end) *o++ = *p;
            continue;
        }
        p++;
        switch (*p) {
        case 'n': if (o < end) *o++ = '\n'; break;
        case 'r': break;                                   /* \r\n → \n */
        case 't': if (o < end) *o++ = ' '; break;
        case 'u': {
            unsigned cp = hex4(p + 1);
            if (cp == 0xFFFFFFFFu) break;
            p += 4;
            if (cp >= 0xD800 && cp < 0xDC00 && p[1] == '\\' && p[2] == 'u') {   /* пара для эмодзи */
                unsigned lo = hex4(p + 3);
                if (lo >= 0xDC00 && lo < 0xE000) {
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                    p += 6;
                }
            }
            put_utf8(&o, end, cp);
            break;
        }
        case 0: p--; break;
        default: if (o < end) *o++ = *p; break;           /* \" \\ \/ */
        }
    }
    *o = 0;
    MultiByteToWideChar(CP_UTF8, 0, buf, -1, out, cap);
    out[cap - 1] = 0;
    free(buf);
    return p;
}

/* Найти "key": и встать на значение. */
static const char *find_value(const char *json, const char *key)
{
    char pattern[64];
    StringCchPrintfA(pattern, 64, "\"%s\"", key);
    const char *p = strstr(json, pattern);
    if (!p)
        return NULL;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':')
        return NULL;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

static BOOL ends_with(const wchar_t *s, const wchar_t *tail)
{
    size_t n = wcslen(s), m = wcslen(tail);
    return n >= m && lstrcmpiW(s + n - m, tail) == 0;
}

BOOL update_parse_release(const char *json, UpdateInfo *out)
{
    ZeroMemory(out, sizeof *out);
    const char *p = find_value(json, "tag_name");
    if (!p || *p != '"')
        return FALSE;
    wchar_t tag[64];
    read_string(p, tag, 64);
    StringCchCopyW(out->version, ARRAYSIZE(out->version), (tag[0] == L'v' || tag[0] == L'V') ? tag + 1 : tag);

    p = find_value(json, "body");
    if (p && *p == '"')
        read_string(p, out->notes, ARRAYSIZE(out->notes));

    /* Все ссылки на файлы выпуска — ищем Polka.exe и Polka.exe.sig. */
    for (const char *q = json; (q = strstr(q, "\"browser_download_url\"")) != NULL; q++) {
        const char *v = find_value(q, "browser_download_url");
        wchar_t url[512];
        if (!v || *v != '"')
            continue;
        read_string(v, url, 512);
        if (ends_with(url, L"/Polka.exe.sig2"))
            StringCchCopyW(out->sig_url, 512, url);
        else if (ends_with(url, L"/Polka.exe"))
            StringCchCopyW(out->exe_url, 512, url);
    }
    return out->version[0] && out->exe_url[0] && out->sig_url[0];
}

/* ---------- Подпись ---------- */

BOOL update_public_key(BYTE pub[64])
{
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(3), (LPCWSTR)RT_RCDATA);
    HGLOBAL mem = res ? LoadResource(NULL, res) : NULL;
    const char *text = mem ? LockResource(mem) : NULL;
    DWORD size = res ? SizeofResource(NULL, res) : 0;
    int got = 0, half = -1;
    for (DWORD i = 0; text && i < size && got < 64; i++) {
        char c = text[i];
        int v = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10
              : (c >= 'A' && c <= 'F') ? c - 'A' + 10 : -1;
        if (v < 0)
            continue;
        if (half < 0) {
            half = v;
        } else {
            pub[got++] = (BYTE)(half << 4 | v);
            half = -1;
        }
    }
    return got == 64;
}

#define VERSION_SUFFIX "\nPOLKA-VERSION:"    /* то же, что в tools/sign.py */

/* Подпись над сообщением из двух кусков: data и (необязательно) tail. */
static BOOL verify_parts(const BYTE *data, DWORD size, const BYTE *tail, DWORD tail_size,
                         const BYTE sig[64], const BYTE pub[64])
{
    BCRYPT_ALG_HANDLE sha = NULL, ecdsa = NULL;
    BCRYPT_HASH_HANDLE hash_handle = NULL;
    BCRYPT_KEY_HANDLE key = NULL;
    BYTE hash[32];
    BYTE blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64];
    BOOL ok = FALSE;

    if (!load_dlls())
        return FALSE;
    if (BCryptOpenAlgorithmProvider(&sha, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0 ||
        BCryptCreateHash(sha, &hash_handle, NULL, 0, NULL, 0, 0) != 0 ||
        BCryptHashData(hash_handle, (PUCHAR)data, size, 0) != 0 ||
        (tail_size && BCryptHashData(hash_handle, (PUCHAR)tail, tail_size, 0) != 0) ||
        BCryptFinishHash(hash_handle, hash, sizeof hash, 0) != 0)
        goto done;

    BCRYPT_ECCKEY_BLOB *head = (BCRYPT_ECCKEY_BLOB *)blob;
    head->dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
    head->cbKey = 32;
    memcpy(blob + sizeof *head, pub, 64);
    if (BCryptOpenAlgorithmProvider(&ecdsa, BCRYPT_ECDSA_P256_ALGORITHM, NULL, 0) != 0 ||
        BCryptImportKeyPair(ecdsa, NULL, BCRYPT_ECCPUBLIC_BLOB, &key, blob, sizeof blob, 0) != 0)
        goto done;
    ok = BCryptVerifySignature(key, NULL, hash, sizeof hash, (PUCHAR)sig, 64, 0) == 0;

done:
    if (key) BCryptDestroyKey(key);
    if (ecdsa) BCryptCloseAlgorithmProvider(ecdsa, 0);
    if (hash_handle) BCryptDestroyHash(hash_handle);
    if (sha) BCryptCloseAlgorithmProvider(sha, 0);
    return ok;
}

BOOL update_verify(const BYTE *data, DWORD size, const BYTE sig[64], const BYTE pub[64])
{
    return verify_parts(data, size, NULL, 0, sig, pub);
}

BOOL update_verify_version(const BYTE *exe, DWORD size, const wchar_t *version, const BYTE sig[64], const BYTE pub[64])
{
    char tail[64];
    int n = 0;
    /* Версия — только цифры и точки (как её пропускает сборка). */
    for (const wchar_t *c = version; *c; c++)
        if (!((*c >= L'0' && *c <= L'9') || *c == L'.'))
            return FALSE;
    if (FAILED(StringCchPrintfA(tail, sizeof tail, "%s%ls", VERSION_SUFFIX, version)))
        return FALSE;
    n = lstrlenA(tail);
    return verify_parts(exe, size, (const BYTE *)tail, (DWORD)n, sig, pub);
}

/* ---------- Скачивание ---------- */

typedef struct {
    HWND  hwnd;
    UINT  msg;          /* проценты */
    int   from, to;     /* какую часть полоски занимает этот файл */
} Progress;

/* Скачать адрес целиком в память. GitHub отдаёт файлы выпуска через
   перенаправление на свой склад — WinHTTP идёт по нему сам. */
static BYTE *http_get(const wchar_t *url, DWORD limit, DWORD *size, BOOL json, const Progress *pr,
                      const wchar_t **error)
{
    URL_COMPONENTSW uc = { .dwStructSize = sizeof uc };
    wchar_t host[256], path[2048];
    uc.lpszHostName = host;  uc.dwHostNameLength = ARRAYSIZE(host);
    uc.lpszUrlPath = path;   uc.dwUrlPathLength = ARRAYSIZE(path);
    HINTERNET session = NULL, conn = NULL, req = NULL;
    BYTE *buf = NULL;
    DWORD got = 0, total = 0, status = 0, len = sizeof status;
    *size = 0;
    *error = TR(L"Нет связи с GitHub. Проверь интернет.");
    if (!load_dlls()) {
        *error = TR(L"В Windows не нашлась winhttp.dll — обновляться нечем.");
        return NULL;
    }

    if (!WinHttpCrackUrl(url, 0, 0, &uc) || uc.nScheme != INTERNET_SCHEME_HTTPS) {
        *error = TR(L"Странный адрес обновления — не https.");
        return NULL;
    }
#ifdef POLKA_TEST
    /* Проверки в облаке видят интернет только через посредника; его адрес — в
       POLKA_TEST_PROXY. Так обновление проверяется на настоящем GitHub. */
    wchar_t test_proxy[128];
    if (GetEnvironmentVariableW(L"POLKA_TEST_PROXY", test_proxy, ARRAYSIZE(test_proxy)))
        session = WinHttpOpen(L"Polka-updater/" POLKA_VERSION, WINHTTP_ACCESS_TYPE_NAMED_PROXY,
                              test_proxy, WINHTTP_NO_PROXY_BYPASS, 0);
    else
#endif
    session = WinHttpOpen(L"Polka-updater/" POLKA_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)   /* Windows 7/8: нет «автоматического» прокси — берём настройки по умолчанию */
        session = WinHttpOpen(L"Polka-updater/" POLKA_VERSION, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                              WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session)
        goto fail;
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 30000);
    conn = WinHttpConnect(session, host, uc.nPort, 0);
    req = conn ? WinHttpOpenRequest(conn, L"GET", path, NULL, WINHTTP_NO_REFERER,
                                    WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    if (!req)
        goto fail;
    const wchar_t *headers = json ? L"Accept: application/vnd.github+json\r\n"
                                  : L"Accept: application/octet-stream\r\n";
    if (!WinHttpSendRequest(req, headers, (DWORD)-1, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, NULL))
        goto fail;
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
    if (status == 404) {
        *error = TR(L"На GitHub ещё нет ни одного выпуска (или репозиторий закрыт).");
        goto fail;
    }
    if (status == 403 || status == 429) {
        *error = TR(L"GitHub просит подождать (слишком много запросов). Попробую позже.");
        goto fail;
    }
    if (status != 200) {
        *error = TR(L"GitHub ответил ошибкой.");
        goto fail;
    }
    len = sizeof total;
    WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &total, &len, WINHTTP_NO_HEADER_INDEX);
    if (total > limit) {
        *error = TR(L"Файл обновления подозрительно большой — не качаю.");
        goto fail;
    }
    buf = malloc(limit + 1);
    if (!buf)
        goto fail;
    for (;;) {
        DWORD avail = 0, read = 0;
        if (!WinHttpQueryDataAvailable(req, &avail))
            goto fail;
        if (!avail)
            break;
        if (avail > limit - got) {          /* так, а не got + avail: сумма могла бы переполниться */
            *error = TR(L"Файл обновления подозрительно большой — не качаю.");
            goto fail;
        }
        if (!WinHttpReadData(req, buf + got, avail, &read))
            goto fail;
        got += read;
        if (pr && total)
            PostMessageW(pr->hwnd, pr->msg, (WPARAM)(pr->from + (int)((ULONGLONG)(pr->to - pr->from) * got / total)), 0);
    }
    buf[got] = 0;
    *size = got;
    *error = NULL;
    WinHttpCloseHandle(req);
    WinHttpCloseHandle(conn);
    WinHttpCloseHandle(session);
    return buf;

fail:
    free(buf);
    if (req) WinHttpCloseHandle(req);
    if (conn) WinHttpCloseHandle(conn);
    if (session) WinHttpCloseHandle(session);
    return NULL;
}

/* ---------- Проверка ---------- */

typedef struct {
    HWND       hwnd;
    UINT       msg, done_msg;
    UpdateInfo info;
} Job;

static DWORD WINAPI check_worker(void *param)
{
    Job *job = param;
    DWORD size;
    const wchar_t *error;
    BYTE *json = http_get(L"https://api.github.com/repos/" POLKA_GITHUB_OWNER L"/" POLKA_GITHUB_REPO L"/releases/latest",
                          MAX_JSON_BYTES, &size, TRUE, NULL, &error);
    UpdateInfo *info = calloc(1, sizeof *info);
    WPARAM result = UPDATE_ERROR;
    LPARAM lp = (LPARAM)error;

    if (json && info) {
        if (!update_parse_release((const char *)json, info)) {
            lp = (LPARAM)TR(L"В последнем выпуске на GitHub нет Polka.exe с подписью (Polka.exe.sig2).");
        } else if (update_compare(info->version, POLKA_VERSION) > 0) {
            result = UPDATE_AVAILABLE;
            lp = (LPARAM)info;
            info = NULL;
        } else {
            result = UPDATE_NONE;
            lp = 0;
        }
    }
    free(info);
    free(json);
    if (!PostMessageW(job->hwnd, job->msg, result, lp) && result == UPDATE_AVAILABLE)
        free((void *)lp);
    free(job);
    InterlockedExchange(&g_busy, 0);
    return 0;
}

/* ---------- Установка ---------- */

/* Путь рядом с нашим exe: Polka.exe → Polka<tail>. */
static void sibling(wchar_t out[MAX_PATH], const wchar_t *tail)
{
    GetModuleFileNameW(NULL, out, MAX_PATH);
    /* Расширение ищем в имени файла, а не во всём пути: точка бывает и в имени папки. */
    wchar_t *slash = wcsrchr(out, L'\\');
    wchar_t *dot = wcsrchr(slash ? slash : out, L'.');
    if (dot)
        *dot = 0;
    StringCchCatW(out, MAX_PATH, tail);
}

/* Проверить подпись и поставить новый exe на место нашего. */
const wchar_t *update_apply(BYTE *exe, DWORD exe_size, const wchar_t *version, const BYTE *sig, DWORD sig_size)
{
    wchar_t self[MAX_PATH], fresh[MAX_PATH], old[MAX_PATH];
    BYTE pub[64];

    if (!update_public_key(pub))
        return TR(L"В этой Полке нет ключа подписи — обновлять вслепую не буду.");
    /* Главное место: файл должен быть подписан твоим ключом. Иначе — мимо. */
    if (sig_size != 64 || !update_verify_version(exe, exe_size, version, sig, pub))
        return TR(L"Подпись не сошлась! Файл с GitHub не твой или испорчен — ничего не менял.");

    /* Работающий exe Windows удалить не даёт, а переименовать — даёт.
       Polka.exe → Polka.old.exe, новый → Polka.exe. Старый уберём при следующем запуске. */
    GetModuleFileNameW(NULL, self, MAX_PATH);
    sibling(fresh, L".new.exe");
    sibling(old, L".old.exe");

    HANDLE f = CreateFileW(fresh, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    BOOL saved = f != INVALID_HANDLE_VALUE && WriteFile(f, exe, exe_size, &written, NULL) && written == exe_size;
    if (f != INVALID_HANDLE_VALUE)
        CloseHandle(f);
    if (!saved) {
        DeleteFileW(fresh);
        return TR(L"Не могу записать файл рядом с Polka.exe. Может, она лежит в Program Files? Перенеси папку, например, в Документы.");
    }
    DeleteFileW(old);
    if (!MoveFileExW(self, old, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(fresh);
        return TR(L"Не получилось отодвинуть старую Полку. Ничего не поменял.");
    }
    if (!MoveFileExW(fresh, self, MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(old, self, MOVEFILE_REPLACE_EXISTING);     /* вернуть как было */
        DeleteFileW(fresh);
        return TR(L"Не получилось поставить новую Полку. Вернул старую.");
    }
    return NULL;
}

static const wchar_t *install(Job *job)
{
    DWORD exe_size = 0, sig_size = 0;
    const wchar_t *error = NULL;
    BYTE *exe, *sig;
    Progress pr = { job->hwnd, job->msg, 0, 95 };

    exe = http_get(job->info.exe_url, MAX_EXE_BYTES, &exe_size, FALSE, &pr, &error);
    if (!exe)
        return error;
    sig = http_get(job->info.sig_url, 256, &sig_size, FALSE, NULL, &error);
    if (!sig) {
        free(exe);
        return error;
    }
    PostMessageW(job->hwnd, job->msg, 97, 0);
    error = update_apply(exe, exe_size, job->info.version, sig, sig_size);
    free(exe);
    free(sig);
    if (!error)
        PostMessageW(job->hwnd, job->msg, 100, 0);
    return error;
}

static DWORD WINAPI install_worker(void *param)
{
    Job *job = param;
    const wchar_t *error = install(job);
    PostMessageW(job->hwnd, job->done_msg, error == NULL, (LPARAM)error);
    free(job);
    InterlockedExchange(&g_busy, 0);
    return 0;
}

static BOOL start(Job *job, LPTHREAD_START_ROUTINE fn)
{
    if (!job)
        return FALSE;
    if (InterlockedCompareExchange(&g_busy, 1, 0) != 0) {
        free(job);
        return FALSE;
    }
    HANDLE t = CreateThread(NULL, 0, fn, job, 0, NULL);
    if (!t) {
        free(job);
        InterlockedExchange(&g_busy, 0);
        return FALSE;
    }
    CloseHandle(t);
    return TRUE;
}

BOOL update_check_start(HWND hwnd, UINT msg)
{
    Job *job = calloc(1, sizeof *job);
    if (job) {
        job->hwnd = hwnd;
        job->msg = msg;
    }
    return start(job, check_worker);
}

BOOL update_install_start(HWND hwnd, UINT progress_msg, UINT done_msg, const UpdateInfo *info)
{
    Job *job = calloc(1, sizeof *job);
    if (job) {
        job->hwnd = hwnd;
        job->msg = progress_msg;
        job->done_msg = done_msg;
        job->info = *info;
    }
    return start(job, install_worker);
}

void update_cleanup_old(void)
{
    wchar_t old[MAX_PATH];
    sibling(old, L".old.exe");
    /* Старая Полка могла ещё не успеть закрыться — пробуем несколько раз. */
    for (int i = 0; i < 20 && GetFileAttributesW(old) != INVALID_FILE_ATTRIBUTES && !DeleteFileW(old); i++)
        Sleep(250);
}
