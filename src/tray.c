#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "tray.h"
#include "trigger.h"

#define TRAY_ID        1
#define QUIET_CHECK_MS 2000    /* игра ещё идёт? — проверяем раз в 2 секунды */

static struct {
    HWND     hwnd;
    UINT     msg;
    HICON    icon;
    BOOL     quiet;            /* «не беспокоить» во время игры включено */
    NoteKind last;             /* последняя показанная подсказка */
    BOOL     waiting;          /* есть отложенная подсказка */
    NoteKind waiting_kind;
    wchar_t  waiting_title[64], waiting_text[256];
    DWORD    checked_at;       /* когда последний раз смотрели, идёт ли игра */
} t;

static void fill(NOTIFYICONDATAW *nid)
{
    ZeroMemory(nid, sizeof *nid);
    nid->cbSize = sizeof *nid;
    nid->hWnd = t.hwnd;
    nid->uID = TRAY_ID;
}

void tray_init(HWND hwnd, UINT callback_msg, HICON icon)
{
    t.hwnd = hwnd;
    t.msg = callback_msg;
    t.icon = icon;
}

static void set_icon(DWORD action, const wchar_t *tip)
{
    NOTIFYICONDATAW nid;
    fill(&nid);
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = t.msg;
    nid.hIcon = t.icon;
    StringCchCopyW(nid.szTip, ARRAYSIZE(nid.szTip), tip);
    Shell_NotifyIconW(action, &nid);
}

void tray_add(const wchar_t *tip)     { set_icon(NIM_ADD, tip); }
void tray_set_tip(const wchar_t *tip) { set_icon(NIM_MODIFY, tip); }

void tray_remove(void)
{
    NOTIFYICONDATAW nid;
    fill(&nid);
    Shell_NotifyIconW(NIM_DELETE, &nid);
}

static void show_now(const wchar_t *title, const wchar_t *text, NoteKind kind)
{
    NOTIFYICONDATAW nid;
    fill(&nid);
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    StringCchCopyW(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), title);
    StringCchCopyW(nid.szInfo, ARRAYSIZE(nid.szInfo), text);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
    t.last = kind;
}

void tray_note(const wchar_t *title, const wchar_t *text, NoteKind kind)
{
    if (!t.quiet || !fullscreen_app_in_front()) {
        show_now(title, text, kind);
        return;
    }
    /* Ждёт одна подсказка — самая свежая. Но «есть обновление» простой
       подсказкой не затираем: про обновление важнее. */
    if (t.waiting && t.waiting_kind == NOTE_UPDATE && kind != NOTE_UPDATE)
        return;
    StringCchCopyW(t.waiting_title, ARRAYSIZE(t.waiting_title), title);
    StringCchCopyW(t.waiting_text, ARRAYSIZE(t.waiting_text), text);
    t.waiting_kind = kind;
    t.waiting = TRUE;
    t.checked_at = GetTickCount();
}

void tray_set_quiet(BOOL quiet_in_games)
{
    t.quiet = quiet_in_games;
    t.checked_at = 0;          /* выключили — отложенная покажется на ближайшем тике */
}

void tray_tick(void)
{
    if (!t.waiting || GetTickCount() - t.checked_at < QUIET_CHECK_MS)
        return;
    t.checked_at = GetTickCount();
    if (t.quiet && fullscreen_app_in_front())
        return;
    t.waiting = FALSE;
    show_now(t.waiting_title, t.waiting_text, t.waiting_kind);
}

NoteKind tray_last_note(void) { return t.last; }
