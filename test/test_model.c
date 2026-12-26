/* Проверки модели: поиск, колонки, клавиатура, Steam-файлы. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/groups.h"
#include "../src/items.h"
#include "../src/model.h"
#include "../src/steam.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static void add(ItemList *l, const wchar_t *name, int group)
{
    Item *it = items_push(l);
    lstrcpyW(it->name, name);
    wsprintfW(it->path, L"C:\\x\\%s", name);
    it->group = group;
}

int main(void)
{
    ItemList l = {0};
    /* как после items_scan: отсортировано по группам */
    add(&l, L"Counter-Strike 2", 0); add(&l, L"Deadlock", 0); add(&l, L"Half-Life 2", 0); add(&l, L"Portal 2", 0);
    add(&l, L"Team Fortress 2", 0); add(&l, L"Terraria", 0); add(&l, L"Valorant", 0);
    add(&l, L"Ghidra", 1); add(&l, L"VS Code", 1); add(&l, L"Терминал", 1);
    add(&l, L"Discord", 2); add(&l, L"Firefox", 2); add(&l, L"Документы", 2);
    wchar_t recent[2][MAX_PATH] = { L"C:\\x\\VS Code", L"C:\\x\\Deadlock" };

    Model m; model_init(&m);
    model_build(&m, &l, recent, 2);
    CHECK(m.count[TAB_GAMES] == 7 && m.count[TAB_CODE] == 3 && m.count[TAB_OTHER] == 3 && m.count[TAB_ALL] == 13, "tabs counts");
    CHECK(m.count[TAB_RECENT] == 2 && model_item(&m, TAB_RECENT, 0) == 8, "recent order: newest first");
    CHECK(m.pane == TAB_GAMES && model_selected(&m) == 0, "starts on Games, first item");

    model_move(&m, 1, 0, 6); CHECK(model_selected(&m) == 1, "right");
    model_move(&m, 0, 1, 6); CHECK(model_selected(&m) == 6, "down: last row clamps to last item");
    model_move(&m, 0, 1, 6); CHECK(model_selected(&m) == 6, "down on last row stays");
    model_move(&m, 0, -1, 6); CHECK(model_selected(&m) == 0, "up");
    model_home_end(&m, TRUE); CHECK(model_selected(&m) == 6, "End");
    model_next_pane(&m, 1); CHECK(m.pane == TAB_CODE && model_selected(&m) == 9, "Tab -> Code, pos clamped");
    model_next_pane(&m, -1); model_next_pane(&m, -1); CHECK(m.pane == TAB_RECENT, "Shift+Tab twice -> Recent");

    /* поиск */
    model_type(&m, L'd'); model_build(&m, &l, recent, 2);
    CHECK(m.pane == TAB_ALL, "typing jumps to Found");
    CHECK(m.count[TAB_ALL] == 4 && model_item(&m, TAB_ALL, 1) == 10, "'d': Deadlock, Discord (word start), then Ghidra, VS Code");
    CHECK(model_selected(&m) == 1, "word-start match first (Deadlock)");
    model_type(&m, L'e'); model_build(&m, &l, recent, 2);
    CHECK(m.count[TAB_ALL] == 2 && model_item(&m, TAB_ALL, 0) == 1 && model_item(&m, TAB_ALL, 1) == 8, "'de' -> Deadlock first, then VS Code");
    model_backspace(&m); model_backspace(&m); model_build(&m, &l, recent, 2);
    CHECK(m.count[TAB_ALL] == 13 && m.query[0] == 0, "backspace clears");
    model_type(&m, L'т'); model_build(&m, &l, recent, 2);
    CHECK(model_selected(&m) == 9, "cyrillic search: Терминал first");
    CHECK(!model_type(&m, 1) , "control chars ignored");
    model_clear_query(&m);
    CHECK(!model_type(&m, L' ') || m.query[0] != L' ', "leading space ignored");
    CHECK(model_match(L"Counter-Strike 2", L"str") == 2 && model_match(L"Deadlock", L"loc") == 1 && model_match(L"Zig", L"q") == 0, "match scores");

    /* колонки (Классика / DOS) */
    model_set_mode(&m, PANES_GROUPS); model_build(&m, &l, recent, 2);
    CHECK(m.pane_count == 3 && m.count[0] == 7 && m.count[1] == 3, "group columns");
    model_move(&m, 0, 2, 1); CHECK(model_selected(&m) == 2, "DOS: down 2");
    model_move(&m, 1, 0, 1); CHECK(m.pane == 1 && model_selected(&m) == 9, "DOS: right -> next panel same row (clamped)");
    model_move(&m, -1, 0, 1); CHECK(m.pane == 0 && model_selected(&m) == 2, "DOS: left -> back");
    model_select(&m, 0, 0); model_move(&m, -1, 0, 3); CHECK(m.pane == 2, "Classic: left at edge wraps to last column");
    model_select(&m, 0, 1); model_move(&m, 1, 0, 3); CHECK(m.pane == 0 && model_selected(&m) == 2, "Classic: right inside row");

    /* прокрутка */
    model_set_mode(&m, PANES_GROUPS); model_build(&m, &l, recent, 2);
    model_home_end(&m, TRUE); model_ensure_visible(&m, 1, 4);
    CHECK(m.scroll[0] == 3, "ensure visible scrolls to last");
    model_home_end(&m, FALSE); model_ensure_visible(&m, 1, 4);
    CHECK(m.scroll[0] == 0, "and back to top");
    CHECK(model_scroll(&m, 0, 10, 1, 4) && m.scroll[0] == 3, "wheel clamps");

    /* выбор сохраняется после пересборки */
    model_select(&m, 1, 1); model_build(&m, &l, recent, 2);
    CHECK(model_selected(&m) == 8, "selection kept after rebuild");

    /* Steam vdf */
    const char *acf = "\"AppState\"\n{\n\t\"appid\"\t\t\"1422450\"\n\t\"name\"\t\t\"Deadlock\"\n\t\"StateFlags\"\t\t\"4\"\n\t\"installdir\"\t\t\"Citadel\"\n}\n";
    char v[64];
    CHECK(steam_vdf_value(acf, "appid", v, 64) && !strcmp(v, "1422450"), "vdf appid");
    CHECK(steam_vdf_value(acf, "name", v, 64) && !strcmp(v, "Deadlock"), "vdf name");
    CHECK(!steam_vdf_value(acf, "missing", v, 64), "vdf missing key");
    const char *lib = "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"D:\\\\Games\\\\Steam\"\n\t}\n}\n";
    CHECK(steam_vdf_value(lib, "path", v, 64) && !strcmp(v, "D:\\Games\\Steam"), "vdf path unescaped");
    const char *trick = "\"x\"\t\"name\"\n\t\"name\"\t\t\"Real\"\n";
    CHECK(steam_vdf_value(trick, "name", v, 64) && !strcmp(v, "Real"), "vdf: value that looks like key is skipped");
    CHECK(steam_is_tool("Proton 9.0", 2805730) && steam_is_tool("Steamworks Common Redistributables", 228980) && !steam_is_tool("Deadlock", 1422450), "steam tools filtered");

    /* название игры: обычное, русское и длиннее подписи (раньше такое оставалось без конца строки) */
    struct { wchar_t name[128]; wchar_t next[8]; } label;
    char long_name[256];
    memset(long_name, 'A', 200);
    long_name[200] = 0;
    memset(&label, 0, sizeof label);
    lstrcpyW(label.next, L"STEAM");
    steam_game_name("Deadlock", label.name, 128);
    CHECK(!lstrcmpW(label.name, L"Deadlock"), "game name: plain");
    steam_game_name("\xD0\x92\xD0\xB5\xD0\xB4\xD1\x8C\xD0\xBC\xD0\xB0\xD0\xBA 3", label.name, 128);
    CHECK(!lstrcmpW(label.name, L"Ведьмак 3"), "game name: Russian");
    steam_game_name(long_name, label.name, 128);
    CHECK(lstrlenW(label.name) == 127 && !lstrcmpW(label.next, L"STEAM"), "game name: too long is cut and still ends");

    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
