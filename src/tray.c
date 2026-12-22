#include <windows.h>
#include <shellapi.h>
#include <strsafe.h>
#include "tray.h"
#include "after_game.h"

#define TRAY_ID 1

static struct {
    HWND     hwnd;
    UINT     msg;
    HICON    icon;
    BOOL     quiet;            /* «не беспокоить» во время игры включено */
    wchar_t  last[64];         /* заголовок последней показанной подсказки */
    BOOL     waiting;          /* есть подсказка, отложенная до конца игры */
    wchar_t  waiting_title[64], waiting_text[256];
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

static void show_now(const wchar_t *title, const wchar_t *text)
{
    NOTIFYICONDATAW nid;
    fill(&nid);
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO;
    StringCchCopyW(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), title);
    StringCchCopyW(nid.szInfo, ARRAYSIZE(nid.szInfo), text);
    Shell_NotifyIconW(NIM_MODIFY, &nid);
    StringCchCopyW(t.last, ARRAYSIZE(t.last), title);
}

static void show_waiting(void)
{
    if (!t.waiting)
        return;
    t.waiting = FALSE;
    show_now(t.waiting_title, t.waiting_text);
}

void tray_note(const wchar_t *title, const wchar_t *text)
{
    if (!t.quiet) {
        show_now(title, text);
        return;
    }
    StringCchCopyW(t.waiting_title, ARRAYSIZE(t.waiting_title), title);   /* ждёт одна — самая свежая */
    StringCchCopyW(t.waiting_text, ARRAYSIZE(t.waiting_text), text);
    t.waiting = TRUE;
    after_game(show_waiting);                   /* игры нет — покажется сразу */
}

void tray_set_quiet(BOOL quiet_in_games)
{
    t.quiet = quiet_in_games;
    if (!quiet_in_games)
        show_waiting();                         /* выключили тишину — отложенное показать сейчас */
}

const wchar_t *tray_last_shown(void) { return t.last; }
