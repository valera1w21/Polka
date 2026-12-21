#include "sysdll.h"

FARPROC sysdll_proc(const wchar_t *dll, const char *name)
{
    /* LOAD_LIBRARY_SEARCH_SYSTEM32 — искать только в System32, папку программы не смотреть. */
    HMODULE lib = LoadLibraryExW(dll, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return lib ? GetProcAddress(lib, name) : NULL;
}

typedef BOOL (WINAPI *AlphaBlendFn)(HDC, int, int, int, int, HDC, int, int, int, int, BLENDFUNCTION);
typedef HRESULT (WINAPI *DwmSetAttributeFn)(HWND, DWORD, LPCVOID, DWORD);

BOOL sys_alpha_blend(HDC dst, int x, int y, int w, int h, HDC src, int sx, int sy, int sw, int sh, BLENDFUNCTION blend)
{
    static AlphaBlendFn fn;
    static BOOL tried;
    if (!tried) {
        fn = (AlphaBlendFn)sysdll_proc(L"msimg32.dll", "AlphaBlend");
        tried = TRUE;
    }
    if (fn)
        return fn(dst, x, y, w, h, src, sx, sy, sw, sh, blend);
    return StretchBlt(dst, x, y, w, h, src, sx, sy, sw, sh, SRCCOPY);   /* без прозрачности, но хоть что-то */
}

HRESULT sys_dwm_set_attribute(HWND hwnd, DWORD attribute, const void *value, DWORD size)
{
    static DwmSetAttributeFn fn;
    static BOOL tried;
    if (!tried) {
        fn = (DwmSetAttributeFn)sysdll_proc(L"dwmapi.dll", "DwmSetWindowAttribute");
        tried = TRUE;
    }
    return fn ? fn(hwnd, attribute, value, size) : E_NOTIMPL;
}
