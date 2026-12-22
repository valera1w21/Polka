/* «Глазок» — свой диспетчер задач. Кнопка «Посмотреть всё» на плашке
   «Компьютер» открывает его, а если его нет — обычный Диспетчер задач. */
#pragma once
#include <windows.h>
#include "items.h"

/* Где «Глазок»: что выбрали в настройках, иначе значок на полке с таким
   именем. Не нашли — пустая строка. */
void glazok_find(const ItemList *shelf, wchar_t *out, size_t cap);
void glazok_open(const ItemList *shelf);   /* «Глазок» или Диспетчер задач */
BOOL glazok_choose(HWND owner);            /* спросить, где он лежит; TRUE — выбрали */
