#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include "drop.h"

typedef struct {
    IDropTarget         iface;        /* первым: указатель на приёмник — он же указатель на Target */
    HWND                hwnd;
    const DropHandlers *handlers;
    BOOL                files;        /* то, что сейчас тащат над окном, — файлы */
} Target;

static Target g_target;               /* один на программу; живёт всегда, поэтому счётчик ссылок не нужен */
static BOOL   g_started;

static HRESULT STDMETHODCALLTYPE query_interface(IDropTarget *self, REFIID iid, void **out)
{
    if (IsEqualIID(iid, &IID_IUnknown) || IsEqualIID(iid, &IID_IDropTarget)) {
        *out = self;
        return S_OK;
    }
    *out = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE add_ref(IDropTarget *self) { (void)self; return 2; }
static ULONG STDMETHODCALLTYPE release(IDropTarget *self) { (void)self; return 1; }

/* Что ответить источнику. Никогда не «переместить»: после такого ответа
   Проводник стёр бы файл там, где он лежал. */
static DWORD harmless(DWORD allowed)
{
    return (allowed & DROPEFFECT_LINK) ? DROPEFFECT_LINK : (allowed & DROPEFFECT_COPY) ? DROPEFFECT_COPY : DROPEFFECT_NONE;
}

static POINT to_client(const Target *t, POINTL screen)
{
    POINT pt = { screen.x, screen.y };
    ScreenToClient(t->hwnd, &pt);
    return pt;
}

/* Общее для «внесли» и «двигают»: можно ли сюда и каким будет курсор. */
static HRESULT hover(Target *t, POINTL screen, DWORD *effect)
{
    DWORD answer = t->files ? harmless(*effect) : DROPEFFECT_NONE;
    if (answer != DROPEFFECT_NONE && !t->handlers->over(to_client(t, screen)))
        answer = DROPEFFECT_NONE;
    *effect = answer;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE drag_enter(IDropTarget *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    Target *t = (Target *)self;
    FORMATETC want = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    (void)keys;
    t->files = data && IDataObject_QueryGetData(data, &want) == S_OK;
    return hover(t, pt, effect);
}

static HRESULT STDMETHODCALLTYPE drag_over(IDropTarget *self, DWORD keys, POINTL pt, DWORD *effect)
{
    (void)keys;
    return hover((Target *)self, pt, effect);
}

static HRESULT STDMETHODCALLTYPE drag_leave(IDropTarget *self)
{
    Target *t = (Target *)self;
    if (t->files)
        t->handlers->leave();
    t->files = FALSE;
    return S_OK;
}

int drop_paths(HDROP list, wchar_t (*out)[MAX_PATH], int cap)
{
    UINT total = DragQueryFileW(list, 0xFFFFFFFF, NULL, 0);
    int n = 0;
    for (UINT i = 0; i < total && n < cap; i++) {
        UINT len = DragQueryFileW(list, i, NULL, 0);
        if (len > 0 && len < MAX_PATH && DragQueryFileW(list, i, out[n], MAX_PATH))
            n++;
    }
    return n;
}

static HRESULT STDMETHODCALLTYPE drop(IDropTarget *self, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    static wchar_t paths[DROP_FILES_MAX][MAX_PATH];   /* 33 КБ — не на стеке; приёмник зовут из одного потока */
    Target *t = (Target *)self;
    FORMATETC want = { CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    STGMEDIUM medium;
    int count = 0;
    (void)keys;

    hover(t, pt, effect);
    if (*effect != DROPEFFECT_NONE && data && SUCCEEDED(IDataObject_GetData(data, &want, &medium))) {
        count = drop_paths((HDROP)medium.hGlobal, paths, DROP_FILES_MAX);
        ReleaseStgMedium(&medium);
    }
    if (count > 0) {
        t->handlers->files(to_client(t, pt), (const wchar_t (*)[MAX_PATH])paths, count);
    } else {
        if (t->files)
            t->handlers->leave();
        *effect = DROPEFFECT_NONE;
    }
    t->files = FALSE;
    return S_OK;
}

struct IDropTarget *drop_target(void) { return &g_target.iface; }

BOOL drop_start(HWND hwnd, const DropHandlers *handlers)
{
    static IDropTargetVtbl vtbl = {
        query_interface, add_ref, release, drag_enter, drag_over, drag_leave, drop,
    };
    if (g_started)
        return TRUE;
    g_target.iface.lpVtbl = &vtbl;
    g_target.hwnd = hwnd;
    g_target.handlers = handlers;
    g_target.files = FALSE;
    /* Перетаскиванию нужен OLE, а не только COM. Если COM в этом потоке уже
       запущен — OleInitialize просто добавит своё. */
    if (FAILED(OleInitialize(NULL)))
        return FALSE;
    if (FAILED(RegisterDragDrop(hwnd, &g_target.iface))) {
        OleUninitialize();
        return FALSE;
    }
    g_started = TRUE;
    return TRUE;
}

void drop_stop(HWND hwnd)
{
    if (!g_started)
        return;
    RevokeDragDrop(hwnd);
    OleUninitialize();
    g_started = FALSE;
}

/* Как называется служебное окно, которое держит мышь, пока идёт перетаскивание. */
static BOOL drag_window_class(const wchar_t *cls)
{
#ifdef POLKA_TEST
    if (lstrcmpW(cls, L"WineDragDropTracker32") == 0)   /* проверки идут в Wine — там оно зовётся так */
        return TRUE;
#endif
    return lstrcmpW(cls, L"CLIPBRDWNDCLASS") == 0;
}

BOOL drop_foreign_drag(void)
{
    GUITHREADINFO info = { .cbSize = sizeof info };
    wchar_t cls[32];
    /* Поток окна, с которым сейчас работают: кто у него держит мышь. */
    return GetGUIThreadInfo(0, &info) && info.hwndCapture &&
           GetWindowThreadProcessId(info.hwndCapture, NULL) != GetCurrentThreadId() &&
           GetClassNameW(info.hwndCapture, cls, ARRAYSIZE(cls)) && drag_window_class(cls);
}
