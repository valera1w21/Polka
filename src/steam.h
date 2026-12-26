/* Игры из библиотеки Steam: читаем файлы самого Steam, ничего не меняя.
   Steam хранит список папок-библиотек в steamapps\libraryfolders.vdf,
   а про каждую установленную игру — файл appmanifest_<номер>.acf. */
#pragma once
#include "items.h"

/* Добавляет в список установленные игры. Возвращает, сколько добавлено. */
int steam_scan(ItemList *list);

/* Из текста .acf/.vdf достаёт значение ключа: "key"  "value".
   Чистая функция (для тестов). FALSE, если ключа нет. */
BOOL steam_vdf_value(const char *text, const char *key, char *out, size_t cap);

/* Похоже ли на служебную программу Steam, а не на игру (Proton, Redistributables...). */
BOOL steam_is_tool(const char *name, unsigned appid);

/* Название игры из записи Steam (UTF-8) → подпись значка. Слишком длинное
   обрезается, строка всегда с концом. Чистая функция (для тестов). */
void steam_game_name(const char *utf8, wchar_t *out, size_t cap);

/* Какие картинки игр брать: FALSE — самые чёткие (обложка вместо мелкого значка),
   TRUE — всегда значок Steam, даже маленький. Подействует при следующем
   перечитывании (items_scan). */
void steam_set_prefer_icon(BOOL prefer_icon);
