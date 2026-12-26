#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include "fileicon.h"

int fileicon_by_type(const wchar_t *path, DWORD attrs)
{
    SHFILEINFOW info = { 0 };
    return SHGetFileInfoW(path, attrs, &info, sizeof info, SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX)
               ? info.iIcon : -1;
}

int fileicon_of(const wchar_t *path, BOOL folder)
{
    const wchar_t *dot = wcsrchr(path, L'.');
    if (folder || !dot || lstrcmpiW(dot, L".exe") != 0)
        return fileicon_by_type(path, folder ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL);
    SHFILEINFOW info = { 0 };
    return SHGetFileInfoW(path, 0, &info, sizeof info, SHGFI_SYSICONINDEX) ? info.iIcon : -1;
}

#define PRELOAD_MAX 16384               /* номера значков больше — редкость; их подтянет сама перерисовка */
static volatile LONG g_preloaded[PRELOAD_MAX / 32];   /* по биту на номер: уже подтягивали */

void fileicon_preload_big(int index)
{
    static const GUID kIidImageList =
        { 0x46EB5926, 0x582E, 0x4017, { 0x9F, 0xDF, 0xE8, 0x99, 0x8D, 0xAA, 0x09, 0x50 } };
    static HIMAGELIST jumbo;            /* системный список 256-точечных значков; один на всю программу */
    if (index < 0 || index >= PRELOAD_MAX || InterlockedBitTestAndSet(&g_preloaded[index / 32], index % 32))
        return;
    if (!jumbo) {
        void *list = NULL;
        if (FAILED(SHGetImageList(SHIL_JUMBO, &kIidImageList, &list)))
            return;
        jumbo = (HIMAGELIST)list;
    }
    HICON icon = ImageList_GetIcon(jumbo, index, ILD_TRANSPARENT);
    if (icon)
        DestroyIcon(icon);
}
