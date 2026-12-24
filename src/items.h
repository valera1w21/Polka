/* Значки полки. Откуда они берутся:
     — рабочий стол пользователя и общий рабочий стол (C:\Users\Public\Desktop);
     — свои файлы и папки, добавленные на полку (подраздел реестра Pins);
     — установленные игры из библиотеки Steam (steam.c);
     — свежее из Загрузок: что появилось там за последнюю неделю (вкладка «Новое»).
   Полка ничего не переносит и не удаляет — только показывает и запускает. */
#pragma once
#include <windows.h>

typedef enum { SRC_DESKTOP, SRC_PIN, SRC_STEAM, SRC_NEW } ItemSource;

/* Что это по сути — нужно виду «Классика», чтобы нарисовать значок в стиле 95. */
typedef enum { TYPE_PROGRAM, TYPE_DOCUMENT, TYPE_FOLDER, TYPE_LINK, TYPE_GAME } ItemType;

typedef struct {
    wchar_t    path[MAX_PATH]; /* что запускать: путь к файлу/папке или steam://rungameid/N */
    wchar_t    name[128];      /* подпись, как в Проводнике (без .lnk) */
    wchar_t    kind[8];        /* тип для вида DOS: EXE, LNK, URL, BAT, STEAM, <DIR> */
    int        icon;           /* номер в системном списке значков */
    HBITMAP    picture;        /* картинка игры из Steam или NULL (принадлежит steam.c) */
    int        group;          /* GROUP_GAMES / GROUP_CODE / GROUP_OTHER */
    ItemSource source;
    ItemType   type;
    BOOL       shortcut;       /* ярлык (.lnk/.url) — в Классике рисуется стрелка */
    BOOL       own_icon;       /* icon — настоящий значок именно этой вещи (программы, игры),
                                  а не общий; у игры из Steam без картинки — FALSE */
    unsigned   steam_id;       /* номер игры Steam (и у ярлыка .url на игру Steam), иначе 0 */
    ULONGLONG  time;           /* SRC_NEW: когда появился в Загрузках (FILETIME) — новые первыми */
} Item;

typedef struct {
    Item *items;               /* отсортированы: сначала по группе, потом по имени */
    int   count, cap;
} ItemList;

/* Перечитывает все источники в свой список. Читает диск (стол, библиотеки Steam,
   Загрузки) и может задуматься, если диск спит, — поэтому Полка зовёт это из
   фонового потока, а окну достаётся готовый список. Нужен CoInitialize в потоке. */
void  items_scan(ItemList *list);
void  items_free(ItemList *list);
BOOL  items_same(const ItemList *a, const ItemList *b);                 /* ничего не поменялось? */
const Item *items_find(const ItemList *list, const wchar_t *path);      /* значок с таким путём или NULL */
Item *items_push(ItemList *list);   /* новый пустой элемент в конце (для steam.c) */

/* Первый значок группы и сколько их (список отсортирован по группам). */
int   items_group_start(const ItemList *list, int group, int *count);

/* Запоминает, что пользователь перенёс значок в другую группу. */
void  items_set_group(const wchar_t *path, int group);

/* Свои файлы и папки на полке. */
void  items_pin(const wchar_t *path, int group);
/* Убрать значок с полки: свой — забыть, остальные — спрятать (файл не трогается). */
void  items_remove(const Item *item);
void  items_unhide_all(void);
int   items_hidden_count(void);              /* сколько значков убрано с полки (Del) */

