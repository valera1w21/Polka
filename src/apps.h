/* Все установленные программы — как в меню «Пуск».
   Берутся из системной папки «Приложения» (shell:AppsFolder): там и обычные
   программы, и приложения из Магазина. Если её нет (старые Windows, Wine) —
   из папок меню «Пуск» (ярлыки .lnk). */
#pragma once
#include <windows.h>

typedef struct {
    wchar_t name[128];
    wchar_t launch[MAX_PATH + 32];  /* что передать ShellExecute */
    wchar_t path[MAX_PATH];         /* файл на диске, если он есть (для «Показать в папке»), иначе «» */
    int     icon;                   /* номер в системном списке значков */
} AppEntry;

typedef struct {
    AppEntry *apps;
    int       count, cap;
} AppList;

/* Перечитать список. На настоящей Windows это сотни программ и значок для каждой —
   может занять секунду и больше, поэтому Полка зовёт это из фонового потока,
   а не из потока окна. Нужен CoInitialize в этом потоке. */
void apps_load(AppList *list);
void apps_free(AppList *list);
BOOL apps_same(const AppList *a, const AppList *b);   /* ничего не поменялось? */
