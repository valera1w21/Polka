/* Занимает Alt+` до закрытия — проверить, что Полка скажет «занято». */
#include <windows.h>
int main(void)
{
    if (!RegisterHotKey(NULL, 1, MOD_ALT, VK_OEM_3)) return 1;
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {}
    return 0;
}
