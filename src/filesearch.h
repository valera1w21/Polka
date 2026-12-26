/* Поиск файлов и папок. Два способа, по очереди:
   1) сами смотрим имена в Загрузках, на Рабочем столе, в Документах и в папках,
      которые ты добавил в меню («Где искать файлы») — это работает всегда,
      даже на дисках и в папках, которых нет в индексе Windows;
   2) индекс поиска Windows — тот же, что у Проводника (адрес вида search-ms:).
   Всё идёт в отдельном потоке, чтобы полка не подвисала; когда готово, окну
   приходит сообщение с результатами. */
#pragma once
#include <windows.h>

#define FILESEARCH_MAX     40
#define FILESEARCH_DIRS_MAX 12   /* сколько своих папок можно добавить */

typedef struct {
    wchar_t path[MAX_PATH];
    wchar_t name[128];
    BOOL    folder;
    BOOL    own_place;      /* найден в Загрузках/своих папках, а не индексом */
    int     icon;           /* значок файла (fileicon.h) или -1 */
} FoundFile;

typedef struct {
    LONG      generation;   /* к какому запросу относится (старые ответы выбрасываем) */
    BOOL      failed;       /* поиск Windows недоступен (например, служба выключена) */
    int       count;
    FoundFile files[FILESEARCH_MAX];
} FileResults;

/* Запустить поиск. Ответ: PostMessage(hwnd, msg, generation, (LPARAM)FileResults*),
   получатель освобождает его через free(). FALSE — поиск уже идёт, попробуй позже. */
BOOL filesearch_start(HWND hwnd, UINT msg, const wchar_t *query, LONG generation,
                      const wchar_t (*dirs)[MAX_PATH], int dir_count);

/* Подходит ли имя файла к запросу: каждое слово запроса есть в имени (без учёта
   регистра). Отдельно — для проверок. */
BOOL filesearch_name_matches(const wchar_t *name, const wchar_t *query);
BOOL filesearch_running(void);

/* Свой обход одной папки (без индекса Windows и без потока): подходящие имена
   в dir и на depth уровней вглубь — в out, лучшие первыми, не больше cap.
   Возвращает, сколько положил. Отдельно — для проверок. */
int filesearch_walk_dir(const wchar_t *dir, int depth, const wchar_t *query, FoundFile *out, int cap);

/* Адрес «искать это в Проводнике» по папке пользователя. */
void filesearch_explorer_uri(const wchar_t *query, wchar_t *out, size_t cap);
