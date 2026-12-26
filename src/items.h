/* Значки полки. Откуда они берутся:
     — рабочий стол пользователя и общий рабочий стол (C:\Users\Public\Desktop);
     — свои файлы и папки, добавленные на полку (подраздел реестра Pins);
     — установленные игры из библиотеки Steam (steam.c);
     — установленные игры из других лаунчеров: Epic, GOG, Ubisoft, Riot (games.c);
     — свежее из Загрузок: что появилось там за последнюю неделю (вкладка «Новое»).
   Полка ничего не переносит и не удаляет — только показывает и запускает. */
#pragma once
#include <windows.h>

typedef enum { SRC_DESKTOP, SRC_PIN, SRC_STEAM, SRC_NEW, SRC_GAME } ItemSource;

#define ORDER_NONE 0x7FFFFFFF   /* значок никто не расставлял: стоит по алфавиту после расставленных */
#define PIN_AUTO   (-1)         /* items_pin: группу подобрать самой (как у значков со стола) */

/* Что это по сути — нужно виду «Классика», чтобы нарисовать значок в стиле 95. */
typedef enum { TYPE_PROGRAM, TYPE_DOCUMENT, TYPE_FOLDER, TYPE_LINK, TYPE_GAME } ItemType;

typedef struct {
    wchar_t    path[MAX_PATH]; /* что запускать: путь к файлу/папке или адрес (steam://rungameid/N) */
    wchar_t    target[MAX_PATH]; /* ярлык (.lnk, .url): куда он ведёт — программа или адрес; иначе пусто */
    wchar_t    name[128];      /* подпись, как в Проводнике (без .lnk) */
    wchar_t    kind[8];        /* тип для вида DOS: EXE, LNK, URL, BAT, STEAM, <DIR> */
    int        icon;           /* номер в системном списке значков */
    HBITMAP    picture;        /* картинка игры из Steam или NULL (принадлежит steam.c) */
    int        group;          /* GROUP_GAMES / GROUP_CODE / GROUP_OTHER */
    int        order;          /* своё место в группе: 0, 1, 2… или ORDER_NONE (order.h) */
    ItemSource source;
    ItemType   type;
    BOOL       shortcut;       /* ярлык (.lnk/.url) — в Классике рисуется стрелка */
    BOOL       own_icon;       /* icon — настоящий значок именно этой вещи (программы, игры),
                                  а не общий; у игры из Steam без картинки — FALSE */
    unsigned   steam_id;       /* номер игры Steam (и у ярлыка .url на игру Steam), иначе 0 */
    ULONGLONG  time;           /* SRC_NEW: когда появился в Загрузках (FILETIME) — новые первыми */
    BOOL       removed;        /* убран с полки (Del). Бывает только пока идёт перечитывание:
                                  убранный значок стоит в списке, чтобы та же игра из другого
                                  источника не появилась вместо него; наружу такие не выходят */
} Item;

typedef struct {
    Item *items;               /* отсортированы: по группе, внутри — по своему порядку, потом по имени */
    int   count, cap;
} ItemList;

/* Перечитывает все источники в свой список. Читает диск (стол, библиотеки Steam,
   Загрузки) и может задуматься, если диск спит, — поэтому Полка зовёт это из
   фонового потока, а окну достаётся готовый список. Нужен CoInitialize в потоке. */
void  items_scan(ItemList *list);
void  items_free(ItemList *list);
void  items_sort(ItemList *list);   /* разложить по порядку заново (после order_place); только память */
BOOL  items_same(const ItemList *a, const ItemList *b);                 /* ничего не поменялось? */
const Item *items_find(const ItemList *list, const wchar_t *path);      /* значок с таким путём или NULL */
Item *items_push(ItemList *list);   /* новый пустой элемент в конце (для steam.c и games.c) */
BOOL  items_is_file(const Item *item);   /* путь — файл или папка на диске, а не адрес вроде steam://… */

/* Два шага перечитывания, отдельно — для проверок (только память).
   Одна игра Steam из двух источников (ярлык на столе и библиотека) — один значок,
   из библиотеки. Если хоть один из двух убран с полки — убрана вся игра: иначе на
   месте убранного значка тут же появлялся бы второй. */
void  items_merge_steam(ItemList *list);
void  items_drop_removed(ItemList *list);    /* выбросить убранные: дальше они не нужны */

/* Первый значок группы и сколько их (список отсортирован по группам). */
int   items_group_start(const ItemList *list, int group, int *count);

/* Запоминает, что пользователь перенёс значок в другую группу. */
void  items_set_group(const wchar_t *path, int group);

/* Свои файлы и папки на полке. group — куда положить, PIN_AUTO — подобрать самой. */
void  items_pin(const wchar_t *path, int group);
/* Убрать значок с полки: свой — забыть, остальные — спрятать (файл не трогается). */
void  items_remove(const Item *item);
void  items_unhide_all(void);
int   items_hidden_count(void);              /* сколько значков убрано с полки (Del) */

