/* Тестовый «Проводник»: окно, из которого мышью можно вытащить файл — настоящим
   перетаскиванием Windows (OLE DoDragDrop), как это делает Проводник.
       dragsrc.exe <путь к файлу или папке> [x y]
   Нажал в окне левую кнопку и потянул — тащится этот файл. Чем кончилось,
   пишется в dragsrc-log.txt рядом с программой. */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <stdio.h>

static wchar_t g_path[MAX_PATH];

static HRESULT STDMETHODCALLTYPE s_query(IDropSource *self, REFIID iid, void **out) { (void)iid; *out = self; return S_OK; }
static ULONG STDMETHODCALLTYPE s_ref(IDropSource *self) { (void)self; return 1; }
static HRESULT STDMETHODCALLTYPE s_continue(IDropSource *self, BOOL escape, DWORD keys)
{
    (void)self;
    return escape ? DRAGDROP_S_CANCEL : (keys & MK_LBUTTON) ? S_OK : DRAGDROP_S_DROP;
}
static HRESULT STDMETHODCALLTYPE s_feedback(IDropSource *self, DWORD effect) { (void)self; (void)effect; return DRAGDROP_S_USEDEFAULTCURSORS; }
static IDropSourceVtbl g_source_vtbl = { s_query, s_ref, s_ref, s_continue, s_feedback };
static IDropSource g_source = { &g_source_vtbl };

static void note(const char *what, DWORD effect, HRESULT hr)
{
    FILE *f = fopen("dragsrc-log.txt", "a");
    if (f) {
        fprintf(f, "%s effect=%lu hr=0x%08lX\n", what, effect, (unsigned long)hr);
        fclose(f);
    }
}

/* Тот же «перетаскиваемый объект», что даёт Проводник: его делает сама оболочка. */
static void drag_file(HWND hwnd)
{
    PIDLIST_ABSOLUTE pidl = NULL;
    IShellFolder *folder = NULL;
    PCUITEMID_CHILD child = NULL;
    IDataObject *data = NULL;
    DWORD effect = 0;
    HRESULT hr = SHParseDisplayName(g_path, NULL, &pidl, 0, NULL);
    if (SUCCEEDED(hr))
        hr = SHBindToParent(pidl, &IID_IShellFolder, (void **)&folder, &child);
    if (SUCCEEDED(hr))
        hr = IShellFolder_GetUIObjectOf(folder, hwnd, 1, &child, &IID_IDataObject, NULL, (void **)&data);
    if (SUCCEEDED(hr)) {
        hr = DoDragDrop(data, &g_source, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect);
        note(hr == DRAGDROP_S_DROP ? "dropped" : hr == DRAGDROP_S_CANCEL ? "cancelled" : "other", effect, hr);
        IDataObject_Release(data);
    } else {
        note("no data object", 0, hr);
    }
    if (folder)
        IShellFolder_Release(folder);
    CoTaskMemFree(pidl);
}

static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_LBUTTONDOWN) { drag_file(w); return 0; }
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(w, m, wp, lp);
}

int wmain(int argc, wchar_t **argv)
{
    WNDCLASSW wc = { 0 };
    MSG msg;
    if (argc < 2)
        return 1;
    lstrcpynW(g_path, argv[1], MAX_PATH);
    OleInitialize(NULL);
    wc.lpfnWndProc = proc;
    wc.lpszClassName = L"PolkaTestDragSource";
    wc.hbrBackground = (HBRUSH)(COLOR_HIGHLIGHT + 1);
    wc.hCursor = LoadCursorW(NULL, (LPCWSTR)IDC_ARROW);
    RegisterClassW(&wc);
    HWND w = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, L"drag source", WS_POPUP | WS_VISIBLE,
                             argc > 3 ? _wtoi(argv[2]) : 40, argc > 3 ? _wtoi(argv[3]) : 400, 160, 120, NULL, NULL, NULL, NULL);
    if (!w)
        return 1;
    while (GetMessageW(&msg, NULL, 0, 0) > 0)
        DispatchMessageW(&msg);
    OleUninitialize();
    return 0;
}
