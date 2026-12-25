/* Проверки приёма файлов, которые тащат мышью (drop.c): зовём приёмник так,
   как это сделала бы Windows, и смотрим, что он отвечает и что отдаёт окну. */
#define COBJMACROS
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <stdio.h>
#include "../src/drop.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

/* ---------- То, что «тащат»: список файлов или просто текст ---------- */

static const wchar_t *const *g_files;   /* что лежит в «перетаскиваемом»; NULL — там не файлы */
static int g_file_count;

static HGLOBAL make_hdrop(void)
{
    size_t chars = 1;
    for (int i = 0; i < g_file_count; i++)
        chars += (size_t)lstrlenW(g_files[i]) + 1;
    HGLOBAL mem = GlobalAlloc(GHND, sizeof(DROPFILES) + chars * sizeof(wchar_t));
    DROPFILES *df = GlobalLock(mem);
    df->pFiles = sizeof(DROPFILES);
    df->fWide = TRUE;
    wchar_t *p = (wchar_t *)(df + 1);
    for (int i = 0; i < g_file_count; i++) {
        lstrcpyW(p, g_files[i]);
        p += lstrlenW(p) + 1;
    }
    GlobalUnlock(mem);
    return mem;
}

static HRESULT STDMETHODCALLTYPE d_query(IDataObject *self, REFIID iid, void **out) { (void)iid; *out = self; return S_OK; }
static ULONG STDMETHODCALLTYPE d_ref(IDataObject *self) { (void)self; return 1; }
static HRESULT STDMETHODCALLTYPE d_query_get(IDataObject *self, FORMATETC *f)
{
    (void)self;
    return g_files && f->cfFormat == CF_HDROP && (f->tymed & TYMED_HGLOBAL) ? S_OK : DV_E_FORMATETC;
}
static HRESULT STDMETHODCALLTYPE d_get(IDataObject *self, FORMATETC *f, STGMEDIUM *m)
{
    if (d_query_get(self, f) != S_OK)
        return DV_E_FORMATETC;
    m->tymed = TYMED_HGLOBAL;
    m->hGlobal = make_hdrop();
    m->pUnkForRelease = NULL;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE d_get_here(IDataObject *self, FORMATETC *f, STGMEDIUM *m) { (void)self; (void)f; (void)m; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_canon(IDataObject *self, FORMATETC *a, FORMATETC *b) { (void)self; (void)a; (void)b; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_set(IDataObject *self, FORMATETC *f, STGMEDIUM *m, BOOL r) { (void)self; (void)f; (void)m; (void)r; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_enum(IDataObject *self, DWORD d, IEnumFORMATETC **e) { (void)self; (void)d; (void)e; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_advise(IDataObject *self, FORMATETC *f, DWORD a, IAdviseSink *s, DWORD *c) { (void)self; (void)f; (void)a; (void)s; (void)c; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_unadvise(IDataObject *self, DWORD c) { (void)self; (void)c; return E_NOTIMPL; }
static HRESULT STDMETHODCALLTYPE d_enum_advise(IDataObject *self, IEnumSTATDATA **e) { (void)self; (void)e; return E_NOTIMPL; }

static IDataObjectVtbl g_data_vtbl = {
    d_query, d_ref, d_ref, d_get, d_get_here, d_query_get, d_canon, d_set, d_enum, d_advise, d_unadvise, d_enum_advise,
};
static IDataObject g_data = { &g_data_vtbl };

/* ---------- Что получило окно ---------- */

static int g_over, g_leave, g_got;
static POINT g_at;
static wchar_t g_first[MAX_PATH], g_last[MAX_PATH];
static BOOL g_allow = TRUE;

static BOOL on_over(POINT pt) { g_over++; g_at = pt; return g_allow; }
static void on_leave(void) { g_leave++; }
static void on_files(POINT pt, const wchar_t (*paths)[MAX_PATH], int count)
{
    g_at = pt;
    g_got = count;
    lstrcpyW(g_first, paths[0]);
    lstrcpyW(g_last, paths[count - 1]);
}

int main(void)
{
    static const DropHandlers handlers = { on_over, on_leave, on_files };
    static const wchar_t *const two[] = { L"C:\\Users\\v\\Downloads\\game.exe", L"D:\\Проекты\\Полка" };
    HWND hwnd = CreateWindowExW(0, L"STATIC", L"drop test", WS_POPUP, 300, 200, 400, 300, NULL, NULL, NULL, NULL);
    POINTL screen = { 350, 260 };                  /* в окне это (50, 60) */
    DWORD effect;

    CHECK(hwnd && drop_start(hwnd, &handlers), "the window starts accepting drops");
    IDropTarget *target = drop_target();

    /* Файлы из Проводника: он разрешает копию, перенос и ссылку. */
    g_files = two;
    g_file_count = 2;
    effect = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
    IDropTarget_DragEnter(target, &g_data, MK_LBUTTON, screen, &effect);
    CHECK(effect == DROPEFFECT_LINK && g_over == 1 && g_at.x == 50 && g_at.y == 60, "files over the window: 'link', the window is told where");
    effect = DROPEFFECT_COPY | DROPEFFECT_MOVE;
    IDropTarget_DragOver(target, MK_LBUTTON, screen, &effect);
    CHECK(effect == DROPEFFECT_COPY, "no 'link' on offer: 'copy' - still harmless for the file");
    effect = DROPEFFECT_MOVE;
    IDropTarget_DragOver(target, MK_LBUTTON, screen, &effect);
    CHECK(effect == DROPEFFECT_NONE, "only 'move' on offer: refused, the file would be deleted at the source");
    g_allow = FALSE;
    effect = DROPEFFECT_COPY | DROPEFFECT_LINK;
    IDropTarget_DragOver(target, MK_LBUTTON, screen, &effect);
    CHECK(effect == DROPEFFECT_NONE, "the window says 'not here': refused");
    g_allow = TRUE;

    effect = DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK;
    IDropTarget_Drop(target, &g_data, 0, screen, &effect);
    CHECK(effect == DROPEFFECT_LINK && g_got == 2 && !lstrcmpW(g_first, two[0]) && !lstrcmpW(g_last, two[1]) &&
          g_at.x == 50 && g_at.y == 60, "dropped: the window gets both paths, cyrillic too");
    CHECK(g_leave == 0, "a successful drop is not a 'leave'");

    /* Утащили прочь. */
    effect = DROPEFFECT_LINK;
    IDropTarget_DragEnter(target, &g_data, MK_LBUTTON, screen, &effect);
    IDropTarget_DragLeave(target);
    CHECK(g_leave == 1, "dragged away: the window is told");

    /* Тащат не файлы (например, выделенный текст). */
    int over_before = g_over;
    g_files = NULL;
    g_got = 0;
    effect = DROPEFFECT_COPY | DROPEFFECT_LINK;
    IDropTarget_DragEnter(target, &g_data, MK_LBUTTON, screen, &effect);
    CHECK(effect == DROPEFFECT_NONE && g_over == over_before, "not files: refused, the window is not bothered");
    effect = DROPEFFECT_COPY | DROPEFFECT_LINK;
    IDropTarget_Drop(target, &g_data, 0, screen, &effect);
    CHECK(effect == DROPEFFECT_NONE && g_got == 0 && g_leave == 1, "not files dropped: nothing happens");

    /* Отпустили там, где окно сказало «нельзя». */
    g_files = two;
    g_allow = FALSE;
    effect = DROPEFFECT_LINK;
    IDropTarget_DragEnter(target, &g_data, MK_LBUTTON, screen, &effect);
    effect = DROPEFFECT_LINK;
    IDropTarget_Drop(target, &g_data, 0, screen, &effect);
    CHECK(effect == DROPEFFECT_NONE && g_got == 0 && g_leave == 2, "dropped where it is not allowed: nothing is taken");
    g_allow = TRUE;

    /* Слишком много файлов и слишком длинный путь. */
    static wchar_t names[DROP_FILES_MAX + 10][32];
    static const wchar_t *many[DROP_FILES_MAX + 11];
    static wchar_t long_path[400];
    for (int i = 0; i < 399; i++)
        long_path[i] = i < 3 ? L"C:\\"[i] : L'a';
    many[0] = long_path;
    for (int i = 0; i < DROP_FILES_MAX + 10; i++) {
        wsprintfW(names[i], L"C:\\f\\%03d.txt", i);
        many[i + 1] = names[i];
    }
    g_files = many;
    g_file_count = DROP_FILES_MAX + 11;
    effect = DROPEFFECT_LINK;
    IDropTarget_DragEnter(target, &g_data, MK_LBUTTON, screen, &effect);
    effect = DROPEFFECT_LINK;
    IDropTarget_Drop(target, &g_data, 0, screen, &effect);
    CHECK(g_got == DROP_FILES_MAX && !lstrcmpW(g_first, L"C:\\f\\000.txt"), "too many files: the first 64; a path too long is skipped");

    HGLOBAL list = make_hdrop();
    static wchar_t out[4][MAX_PATH];
    CHECK(drop_paths((HDROP)list, out, 4) == 4 && !lstrcmpW(out[3], L"C:\\f\\003.txt"), "paths are read from a plain file list");
    GlobalFree(list);

    CHECK(!drop_foreign_drag(), "nobody is dragging anything right now");
    drop_stop(hwnd);
    DestroyWindow(hwnd);
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
