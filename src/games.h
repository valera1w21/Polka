/* Игры из других лаунчеров — как из Steam, только читаем чужие записи, ничего
   не меняя и ничего не запуская:
     Epic Games      — файлы *.item в ProgramData\Epic\EpicGamesLauncher\Data\Manifests;
     GOG             — реестр HKLM\SOFTWARE\GOG.com\Games (и с GOG Galaxy, и без него);
     Ubisoft Connect — реестр HKLM\SOFTWARE\Ubisoft\Launcher\Installs;
     Riot            — ярлыки в «Пуске», папка Riot Games (VALORANT, League of Legends).
   Игра добавляется, только если её на полке ещё нет: ярлык той же игры на
   рабочем столе остаётся как был, второго значка рядом не появится. */
#pragma once
#include <windows.h>
#include "items.h"

/* Добавляет в список установленные игры. Возвращает, сколько добавлено.
   Читает диск и реестр — зовётся при перечитывании значков, из фонового потока. */
int games_scan(ItemList *list);

/* Показывать ли такие игры вообще (настройка). Подействует при следующем перечитывании. */
void games_set_enabled(BOOL on);

/* Как называется лаунчер игры из такого списка: «Epic Games», «GOG»… */
const wchar_t *games_launcher(const Item *item);

/* ---- Чистые функции (для проверок) ---- */

/* Что нашли про игру у лаунчера. */
typedef struct {
    wchar_t        name[128];
    wchar_t        launch[MAX_PATH];  /* что запускать: адрес лаунчера, ярлык или сама программа */
    wchar_t        exe[MAX_PATH];     /* программа игры — значок и примета ярлыка на столе; бывает пусто */
    wchar_t        folder[MAX_PATH];  /* куда игра установлена; бывает пусто */
    const wchar_t *scheme;            /* начало адреса у ярлыков этого лаунчера, NULL — нет */
    wchar_t        needle[80];        /* и кусок адреса именно этой игры («Fortnite?») */
    const wchar_t *kind;              /* подпись для вида DOS: EPIC, GOG, UBI, RIOT */
} GameFound;

/* Разобрать файл Epic (*.item). FALSE — это не установленная игра (дополнение,
   движок, недокачано) или запись странная. Диск не трогает. */
BOOL games_epic_parse(const char *manifest, GameFound *out);

/* Одно ли это название, если не смотреть на регистр, пробелы и знаки:
   «The Witcher 3: Wild Hunt» и «the witcher 3 wild hunt». */
BOOL games_same_name(const wchar_t *a, const wchar_t *b);

/* Есть ли эта игра уже в списке (ярлык на столе, свой значок или уже найденная). */
BOOL games_listed(const ItemList *list, const GameFound *game);
