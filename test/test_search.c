/* Проверки поиска: калькулятор, разделы и их порядок, стрелки, Tab. */
#include <windows.h>
#include <stdio.h>
#include <math.h>
#include "../src/groups.h"
#include "../src/filesearch.h"
#include "../src/calc.h"
#include "../src/search.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static double ev(const wchar_t *t, BOOL *ok) { double v = 0; *ok = calc_eval(t, &v); return v; }

int main(void)
{
    BOOL ok;
    CHECK(ev(L"2+2*3", &ok) == 8 && ok, "2+2*3 = 8");
    CHECK(ev(L"(2+2)*3", &ok) == 12 && ok, "brackets");
    CHECK(fabs(ev(L"10/4", &ok) - 2.5) < 1e-9 && ok, "10/4 = 2.5");
    CHECK(fabs(ev(L"1,5 * 2", &ok) - 3) < 1e-9 && ok, "comma decimal");
    CHECK(ev(L"2^10", &ok) == 1024 && ok, "power");
    CHECK(ev(L"-3+5", &ok) == 2 && ok, "unary minus");
    CHECK(ev(L"17 % 5", &ok) == 2 && ok, "modulo");
    ev(L"1/0", &ok);   CHECK(!ok, "division by zero -> no answer");
    ev(L"2024", &ok);  CHECK(!ok, "plain number is not a calculation");
    ev(L"cs2", &ok);   CHECK(!ok, "letters are not a calculation");
    ev(L"2+", &ok);    CHECK(!ok, "broken expression");
    ev(L"(2+3", &ok);  CHECK(!ok, "unclosed bracket");
    wchar_t buf[64];
    calc_format(1.0 / 3, buf, 64);  CHECK(!lstrcmpW(buf, L"0.333333333333"), "format 1/3");
    calc_format(8, buf, 64);        CHECK(!lstrcmpW(buf, L"8"), "format 8");

    ItemList items = {0};
    Item *it = items_push(&items); lstrcpyW(it->name, L"Deadlock"); lstrcpyW(it->path, L"steam://rungameid/1422450"); it->source = SRC_STEAM; it->group = GROUP_GAMES;
    it = items_push(&items); lstrcpyW(it->name, L"Discord"); lstrcpyW(it->path, L"C:\\x\\Discord.lnk"); it->group = GROUP_OTHER;
    AppList apps = {0};
    AppEntry a1 = { L"Discord", L"shell:AppsFolder\\discord", L"", 1 };
    AppEntry a2 = { L"DaVinci Resolve", L"shell:AppsFolder\\dv", L"", 2 };
    AppEntry a3 = { L"Блокнот", L"shell:AppsFolder\\notepad", L"", 3 };
    AppEntry arr[3] = { a1, a2, a3 }; apps.apps = arr; apps.count = 3;
    static FileResults files; files.count = 2;
    lstrcpyW(files.files[0].name, L"devlog.txt"); lstrcpyW(files.files[0].path, L"C:\\Users\\v\\Documents\\devlog.txt");
    lstrcpyW(files.files[1].name, L"deadlock-clips"); lstrcpyW(files.files[1].path, L"C:\\Users\\v\\Videos\\deadlock-clips"); files.files[1].folder = TRUE;

    Search s = {0};
    search_build(&s, L"d", &items, &apps, &files, FALSE);
    int order[8], n = 0;
    for (int i = 0; i < s.count; i++) if (s.rows[i].kind == ROW_HEADER && n < 8) order[n++] = s.rows[i].section;
    CHECK(n == 4 && order[0] == SEC_SHELF && order[1] == SEC_APPS && order[2] == SEC_FILES && order[3] == SEC_SETTINGS,
          "sections: shelf, programs, files, Windows settings last");
    CHECK(s.sel == 1 && s.rows[1].kind == ROW_SHELF && !lstrcmpW(s.rows[1].name, L"Deadlock"), "first selectable = Deadlock on shelf");
    int discord_apps = 0;
    for (int i = 0; i < s.count; i++) if (s.rows[i].kind == ROW_APP && !lstrcmpW(s.rows[i].name, L"Discord")) discord_apps++;
    CHECK(discord_apps == 0, "Discord is on the shelf, not repeated in programs");
    int folder_row = -1, more = -1;
    for (int i = 0; i < s.count; i++) { if (s.rows[i].kind == ROW_FILE && s.rows[i].folder) folder_row = i; if (s.rows[i].kind == ROW_MORE) more = i; }
    CHECK(folder_row > 0 && !lstrcmpW(s.rows[folder_row].detail, L"C:\\Users\\v\\Videos"), "file row shows its folder");
    CHECK(more > 0 && wcsstr(s.rows[more].target, L"search-ms:") == s.rows[more].target, "'search in Explorer' row");

    search_move(&s, 1); search_move(&s, 1);
    CHECK(s.rows[s.sel].kind != ROW_HEADER && s.rows[s.sel].section == SEC_APPS, "arrows skip the header into Programs");
    search_next_section(&s, 1);
    CHECK(s.rows[s.sel].section == SEC_FILES && s.rows[s.sel].kind == ROW_FILE, "Tab -> Files");
    search_next_section(&s, 1);
    CHECK(s.rows[s.sel].section == SEC_SETTINGS, "Tab -> Windows settings");
    search_move(&s, 100);
    CHECK(s.sel == s.count - 1, "down past the end stops on the last row");

    search_build(&s, L"громк", &items, &apps, NULL, TRUE);
    BOOL sound = FALSE;
    for (int i = 0; i < s.count; i++) if (s.rows[i].kind == ROW_SETTING && wcsstr(s.rows[i].target, L"ms-settings:sound")) sound = TRUE;
    CHECK(sound, "'громк' finds Sound settings by keywords");
    CHECK(s.rows[0].kind == ROW_HEADER && s.rows[0].section == SEC_FILES && !lstrcmpW(s.rows[0].detail, L"ищу…"), "files pending shows 'ищу…'");

    search_build(&s, L"2+2", &items, &apps, NULL, TRUE);
    CHECK(s.rows[0].section == SEC_CALC && s.rows[s.sel].kind == ROW_CALC && !lstrcmpW(s.rows[s.sel].target, L"4"), "calculator first and selected");

    static FileResults none; search_build(&s, L"zzzzqq", &items, &apps, &none, FALSE);
    CHECK(s.rows[s.sel].kind == ROW_MORE, "nothing found -> 'search in Explorer' is selected");

    s.sel = -1; search_build(&s, L"d", &items, &apps, &files, FALSE);
    search_move(&s, 3); const Row *keep = search_selected(&s); wchar_t kname[160]; lstrcpyW(kname, keep->name);
    search_build(&s, L"d", &items, &apps, &files, FALSE);
    CHECK(!lstrcmpW(search_selected(&s)->name, kname), "selection survives rebuild");

    CHECK(filesearch_name_matches(L"Create-Mod-1.21.jar", L"create"), "file name: case does not matter");
    CHECK(filesearch_name_matches(L"Мой Реферат.docx", L"реф"), "file name: Russian, case");
    CHECK(filesearch_name_matches(L"create-mod-1.21.jar", L"mod create"), "file name: words in any order");
    CHECK(!filesearch_name_matches(L"create.jar", L"mod create"), "file name: every word must be there");
    CHECK(!filesearch_name_matches(L"anything", L"   "), "file name: empty query finds nothing");

    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
