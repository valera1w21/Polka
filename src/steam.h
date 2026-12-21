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

/* Какие картинки игр брать: FALSE — самые чёткие (обложка вместо мелкого значка),
   TRUE — всегда значок Steam, даже маленький. После смены — steam_forget_pictures()
   и заново items_scan(), чтобы картинки перечитались. */
void steam_set_prefer_icon(BOOL prefer_icon);
void steam_forget_pictures(void);
