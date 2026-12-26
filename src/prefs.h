/* Все настройки Полки — в одном месте: имя в реестре (HKCU\Software\Polka),
   значение по умолчанию и сколько у неё вариантов.

   Читать и менять их — только через pref_*. Тогда умолчание не разъедется
   по разным файлам, а странное число в реестре (поправили руками, осталось
   от старой версии) не уронит программу: вернётся умолчание. */
#pragma once
#include <windows.h>

typedef enum {
    PREF_THEME,           /* вид: 0 основной, 1 Классика, 2 DOS */
    PREF_ICON_SIZE,       /* основной вид: 0 маленькие, 1 обычные, 2 крупные */
    PREF_GAME_PICTURES,   /* 0 — чёткие обложки, 1 — значки Steam */
    PREF_HOTKEY,          /* номер сочетания (hotkey.c) */
    PREF_CORNER,          /* угол экрана, Corner из trigger.h (0 — выключен) */
    PREF_CORNER_DELAY,    /* сколько держать мышь в углу: 0 быстро, 1 обычно, 2 медленно */
    PREF_HIDE_ICONS,      /* прятать значки на столе */
    PREF_SHOW_STATS,      /* плашка «Компьютер»: ЦП, память, видео */
    PREF_QUIET_GAMES,     /* молчать, пока игра на весь экран */
    PREF_SEARCH_CALC,     /* калькулятор в поиске */
    PREF_SEARCH_WINSET,   /* раздел «Настройки Windows» в поиске */
    PREF_UPDATE_AUTO,     /* проверять обновления самой */
    PREF_WELCOMED,        /* приветствие у часов уже показали */
    PREF_OTHER_GAMES,     /* показывать игры из Epic, GOG, Ubisoft и Riot (games.h) */
    PREF_LANGUAGE,        /* язык надписей: 0 как в Windows, 1 русский, 2 английский (lang.h) */
    PREF_COUNT
} Pref;

/* Сколько вариантов у выборов, сами варианты описаны в своих файлах
   (там же стоит проверка, что их столько и есть). */
enum { THEME_COUNT = 3, ICON_SIZE_COUNT = 3, HOTKEY_COUNT = 4, CORNER_COUNT = 5, CORNER_DELAY_COUNT = 3, LANGUAGE_COUNT = 3 };

DWORD pref_get(Pref p);              /* всегда от 0 до «вариантов − 1» */
BOOL  pref_on(Pref p);               /* для настроек «да/нет» */
void  pref_set(Pref p, DWORD value);
void  pref_toggle(Pref p);
DWORD pref_step(Pref p, int step);   /* следующий (+1) или прошлый (−1) вариант по кругу; вернёт новый */
BOOL  pref_is_set(Pref p);           /* FALSE — в реестре её ещё нет, pref_get отдаёт умолчание */
const wchar_t *pref_name(Pref p);    /* имя в реестре; оно же — в файле сохранённой полки (backup.h) */
DWORD pref_count(Pref p);            /* сколько у настройки вариантов */

/* Настройки-строки. Пусто — не задано. */
typedef enum {
    TEXT_CLASSIC_ICONS,   /* файл со значками для «Классики» (например, shell32.dll от Windows 98) */
    TEXT_UPDATE_SKIP,     /* версия, которую попросили пропустить */
    TEXT_UPDATE_SEEN,     /* про какую версию уже сказали (окно показывается один раз) */
    TEXT_GLAZOK,          /* где лежит «Глазок», если выбрали руками */
    TEXT_PREF_COUNT
} TextPref;

BOOL pref_text(TextPref p, wchar_t *out, DWORD cap);   /* FALSE — не задано */
void pref_set_text(TextPref p, const wchar_t *text);  /* NULL или «» — забыть */
const wchar_t *pref_text_name(TextPref p);
