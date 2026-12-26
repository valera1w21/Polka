#define COBJMACROS
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#include <strsafe.h>
#include "pick.h"
#include "lang.h"

BOOL pick_file(HWND owner, const wchar_t *title, const wchar_t *filter, BOOL keep_shortcut, wchar_t *out)
{
    OPENFILENAMEW ofn = { .lStructSize = sizeof ofn };
    out[0] = 0;
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter ? filter : TR(L"Все файлы\0*.*\0");
    ofn.lpstrFile = out;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    /* NOCHANGEDIR: окно не меняет текущую папку программы. */
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (keep_shortcut)
        ofn.Flags |= OFN_NODEREFERENCELINKS;
    return GetOpenFileNameW(&ofn);
}

BOOL pick_save_file(HWND owner, const wchar_t *title, const wchar_t *filter, const wchar_t *suggested,
                    const wchar_t *ext, wchar_t *out)
{
    OPENFILENAMEW ofn = { .lStructSize = sizeof ofn };
    StringCchCopyW(out, MAX_PATH, suggested ? suggested : L"");
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = filter ? filter : TR(L"Все файлы\0*.*\0");
    ofn.lpstrFile = out;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title;
    ofn.lpstrDefExt = ext;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    return GetSaveFileNameW(&ofn);
}

BOOL pick_folder(HWND owner, const wchar_t *title, wchar_t *out)
{
    IFileOpenDialog *dlg = NULL;
    IShellItem *result = NULL;
    PWSTR path = NULL;
    BOOL ok = FALSE;
    DWORD opts = 0;

    out[0] = 0;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER,
                                &IID_IFileOpenDialog, (void **)&dlg)))
        return FALSE;
    IFileOpenDialog_GetOptions(dlg, &opts);
    IFileOpenDialog_SetOptions(dlg, opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    IFileOpenDialog_SetTitle(dlg, title);
    if (SUCCEEDED(IFileOpenDialog_Show(dlg, owner)) &&
        SUCCEEDED(IFileOpenDialog_GetResult(dlg, &result)) &&
        SUCCEEDED(IShellItem_GetDisplayName(result, SIGDN_FILESYSPATH, &path))) {
        ok = SUCCEEDED(StringCchCopyW(out, MAX_PATH, path));
        CoTaskMemFree(path);
    }
    if (result)
        IShellItem_Release(result);
    IFileOpenDialog_Release(dlg);
    return ok;
}
