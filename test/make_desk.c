/* Готовит тестовый рабочий стол: ярлыки через items_add (заодно проверяем её). */
#include <windows.h>
#include <stdio.h>
#include "../src/groups.h"
#include "../src/items.h"
int main(void)
{
    CoInitialize(NULL);
    printf("notepad %d\n", items_add(L"C:\\windows\\notepad.exe", GROUP_OTHER));
    printf("notepad2 %d\n", items_add(L"C:\\windows\\notepad.exe", GROUP_OTHER));
    printf("cmd %d\n", items_add(L"C:\\windows\\system32\\cmd.exe", GROUP_CODE));
    printf("winecfg %d\n", items_add(L"C:\\windows\\system32\\winecfg.exe", GROUP_OTHER));
    ItemList l = {0};
    items_scan(&l);
    for (int i = 0; i < l.count; i++)
        wprintf(L"[%d] icon=%d %ls | %ls\n", l.items[i].group, l.items[i].icon, l.items[i].name, l.items[i].path);
    return 0;
}
