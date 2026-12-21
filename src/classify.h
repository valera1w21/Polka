/* Угадывает группу для значка, которого пользователь ещё никуда не переносил.
   Чистая функция: только строки, без обращений к системе (поэтому её легко
   проверять тестами). */
#pragma once
#include <wchar.h>

/* name   — как значок подписан («Deadlock», «Visual Studio Code»);
   target — куда он ведёт: путь программы или адрес из .url (может быть "").
   Возвращает GROUP_GAMES, GROUP_CODE или GROUP_OTHER. */
int classify_guess(const wchar_t *name, const wchar_t *target);
