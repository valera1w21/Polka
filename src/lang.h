/* Язык надписей: русский или английский.

   В коде все надписи написаны по-русски. То, что видит человек, оборачивается
   в TR(): при русском языке надпись возвращается как есть, при английском —
   находится её перевод в таблице lang_en.h.

       TR(L"Настройки")       надпись «на месте»: перевести и показать
       TR_LATER(L"Основной")  надпись в таблице (static const …): здесь только
                              пометка, а переводит её TR(…) там, где её показывают
       NO_TR(L"удалить")      русское слово, которое переводить не нужно
                              (по нему ищут, а не показывают)

   tools/check_lang.py следит, чтобы у каждой помеченной надписи был перевод,
   вставки (%s, %d) в переводе шли в том же порядке, а русских строк без
   пометки в коде не было. Модуль о главном окне не знает. */
#pragma once
#include <windows.h>

typedef enum { LANG_RU, LANG_EN } Lang;   /* не LANG_RUSSIAN: это имя занято самой Windows */

/* Что выбрано в настройке «Язык» (PREF_LANGUAGE). */
enum { LANG_CHOICE_WINDOWS, LANG_CHOICE_RUSSIAN, LANG_CHOICE_ENGLISH, LANG_CHOICE_COUNT };

void lang_set(Lang lang);            /* можно звать в любой момент; фоновые потоки язык только читают */
Lang lang_get(void);
Lang lang_from_choice(DWORD choice); /* настройка → язык; «как в Windows» — по языку самой Windows */
Lang lang_of_windows_id(LANGID id);  /* русская Windows — русский, любая другая — английский */

/* Надпись на нынешнем языке. Перевода нет — вернётся она же (лучше по-русски, чем пусто).
   Указатель живёт всегда: это либо сама строка, либо строка из таблицы. */
const wchar_t *lang_text(const wchar_t *russian);

#define TR(text)       lang_text(text)
#define TR_LATER(text) text
#define NO_TR(text)    text

/* «Что нового» у выпуска может быть на двух языках: «русский текст || English text».
   Отдаёт часть для нынешнего языка; разделителя нет — весь текст как есть. */
void lang_notes(const wchar_t *notes, wchar_t *out, size_t cap);

/* Для проверок: вся таблица перевода. */
int lang_pair_count(void);
const wchar_t *lang_pair_russian(int index);
const wchar_t *lang_pair_english(int index);
