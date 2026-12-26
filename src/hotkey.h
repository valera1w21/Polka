/* Горячие клавиши на выбор. Alt+` — клавиша под Esc (там, где «ё»).
   Сочетание регистрируется обычным RegisterHotKey — без хуков клавиатуры,
   поэтому античитам и другим программам это не мешает. */
#pragma once
#include <windows.h>

const wchar_t *hotkey_label(DWORD index);   /* «Alt+`», …, «Без горячей клавиши» — на нынешнем языке */
BOOL hotkey_is_none(DWORD index);           /* «Без горячей клавиши» */

/* Снять старое сочетание окна и поставить новое (id — номер для WM_HOTKEY).
   FALSE — сочетание уже занято другой программой. */
BOOL hotkey_register(HWND hwnd, int id, DWORD index);
