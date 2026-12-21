/* Поиск файлов и папок через индекс поиска Windows — тот же, что у Проводника
   (адрес вида search-ms:). Идёт в отдельном потоке, чтобы полка не подвисала;
   когда готово, окну приходит сообщение с результатами. */
#pragma once
#include <windows.h>

#define FILESEARCH_MAX 30

typedef struct {
    wchar_t path[MAX_PATH];
    wchar_t name[128];
    BOOL    folder;
    int     icon;           /* значок заполняет получатель (в потоке окна) */
} FoundFile;

typedef struct {
    LONG      generation;   /* к какому запросу относится (старые ответы выбрасываем) */
    BOOL      failed;       /* поиск Windows недоступен (например, служба выключена) */
    int       count;
    FoundFile files[FILESEARCH_MAX];
} FileResults;

/* Запустить поиск. Ответ: PostMessage(hwnd, msg, generation, (LPARAM)FileResults*),
   получатель освобождает его через free(). FALSE — поиск уже идёт, попробуй позже. */
BOOL filesearch_start(HWND hwnd, UINT msg, const wchar_t *query, LONG generation);
BOOL filesearch_running(void);

/* Адрес «искать это в Проводнике» по папке пользователя. */
void filesearch_explorer_uri(const wchar_t *query, wchar_t *out, size_t cap);
