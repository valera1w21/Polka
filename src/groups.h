/* Группы полки. Номер группы хранится в реестре, поэтому порядок не менять. */
#pragma once

enum { GROUP_GAMES, GROUP_CODE, GROUP_OTHER, GROUP_COUNT };

/* Название группы для заголовков и меню: «Игры», «Код», «Остальное». */
const wchar_t *group_name(int group);
