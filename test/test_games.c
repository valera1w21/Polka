/* Проверки игр из других лаунчеров (games.c) и чтения JSON (json.c):
   разбор записи Epic и «та же ли это игра, что уже лежит на полке». */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "../src/groups.h"
#include "../src/items.h"
#include "../src/games.h"
#include "../src/json.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

/* Запись Epic об установленной игре — как она лежит в Manifests\*.item (сокращённо). */
static const char kFortnite[] =
    "{\n"
    "\t\"FormatVersion\": 0,\n"
    "\t\"bIsIncompleteInstall\": false,\n"
    "\t\"LaunchCommand\": \"\",\n"
    "\t\"LaunchExecutable\": \"FortniteGame/Binaries/Win64/FortniteLauncher.exe\",\n"
    "\t\"ManifestLocation\": \"C:\\\\Program Files\\\\Epic Games\\\\Fortnite/.egstore\",\n"
    "\t\"bIsApplication\": true,\n"
    "\t\"BaseURLs\": [\"http://example.invalid/\\\"AppName\\\": \\\"Trap\\\"\"],\n"
    "\t\"AppCategories\": [\"public\", \"games\", \"applications\"],\n"
    "\t\"ExpectingDLCInstalled\": {\"AppName\": \"NotThisOne\", \"DisplayName\": \"Nested\"},\n"
    "\t\"DisplayName\": \"Fortnite\",\n"
    "\t\"InstallLocation\": \"C:\\\\Program Files\\\\Epic Games\\\\Fortnite\",\n"
    "\t\"CatalogNamespace\": \"fn\",\n"
    "\t\"CatalogItemId\": \"4fe75bbc5a674f4f9b356b5c90567da5\",\n"
    "\t\"AppName\": \"Fortnite\",\n"
    "\t\"MainGameAppName\": \"Fortnite\"\n"
    "}\n";

/* То же с другими полями: text — чем заменить кусок from. */
static const char *changed(const char *from, const char *to)
{
    static char out[4096];
    const char *at = strstr(kFortnite, from);
    size_t head = (size_t)(at - kFortnite);
    memcpy(out, kFortnite, head);
    strcpy(out + head, to);
    strcat(out, at + strlen(from));
    return out;
}

static Item *add(ItemList *l, const wchar_t *name, ItemSource source, ItemType type, const wchar_t *target)
{
    Item *it = items_push(l);
    lstrcpyW(it->name, name);
    wsprintfW(it->path, L"C:\\Users\\v\\Desktop\\%s.lnk", name);
    lstrcpyW(it->target, target);
    it->source = source;
    it->type = type;
    return it;
}

static void test_json(void)
{
    wchar_t w[128];
    const char *j = "{ \"a\": \"x\\\\y\\\"z\", \"n\": 5, \"deep\": {\"a\": \"inner\", \"flag\": true}, "
                    "\"list\": [\"one\", [\"games\"], \"two\"], \"flag\": false, \"u\": \"\\u0416\\u00e9\", "
                    "\"utf\": \"Rainbow Six\xC2\xAE \xD0\x9F\xD0\xBE\xD0\xBB\xD0\xBA\xD0\xB0 \xF0\x9F\x8E\xAE\" }";
    CHECK(json_string(j, "a", w, 128) && !lstrcmpW(w, L"x\\y\"z"), "json: string with escapes");
    CHECK(!json_bool(j, "flag", TRUE), "json: top-level key wins over the nested one");
    CHECK(json_bool(j, "missing", TRUE) && !json_bool(j, "missing", FALSE), "json: missing bool gives the fallback");
    CHECK(json_array_has(j, "list", "two") && !json_array_has(j, "list", "games") && !json_array_has(j, "a", "x"),
          "json: array has only its own strings");
    CHECK(json_string(j, "u", w, 128) && !lstrcmpW(w, L"\x0416\x00e9"), "json: \\u escapes");
    CHECK(json_string(j, "utf", w, 128) && !lstrcmpW(w, L"Rainbow Six\x00AE \x041F\x043E\x043B\x043A\x0430 \xD83C\xDFAE"),
          "json: UTF-8, cyrillic and a character outside the basic plane");
    CHECK(!json_string(j, "n", w, 128) && !json_string(j, "nothing", w, 128) && !w[0], "json: not a string, no such key");
    CHECK(json_has(j, "deep") && !json_has(j, "inner"), "json: key exists or not");
    CHECK(!json_string("{ \"a\": \"never ends", "a", w, 128) && !json_has("", "a"), "json: broken text does not crash");
    wchar_t tiny[4];
    CHECK(json_string(j, "a", tiny, 4) && lstrlenW(tiny) == 3, "json: long value is cut to the buffer");
}

static void test_epic(void)
{
    GameFound g;
    CHECK(games_epic_parse(kFortnite, &g) && !lstrcmpW(g.name, L"Fortnite"), "epic: an installed game is read");
    CHECK(!lstrcmpW(g.launch, L"com.epicgames.launcher://apps/fn%3A4fe75bbc5a674f4f9b356b5c90567da5%3AFortnite?action=launch&silent=true"),
          "epic: launch address like in Epic's own desktop shortcut");
    CHECK(!lstrcmpW(g.exe, L"C:\\Program Files\\Epic Games\\Fortnite\\FortniteGame\\Binaries\\Win64\\FortniteLauncher.exe") &&
          !lstrcmpW(g.folder, L"C:\\Program Files\\Epic Games\\Fortnite"), "epic: program and folder");
    CHECK(!lstrcmpW(g.needle, L"Fortnite?") && !lstrcmpW(g.kind, L"EPIC"), "epic: how to recognise its shortcut");

    CHECK(!games_epic_parse(changed("\"bIsIncompleteInstall\": false", "\"bIsIncompleteInstall\": true"), &g),
          "epic: still downloading - skipped");
    CHECK(!games_epic_parse(changed("\"MainGameAppName\": \"Fortnite\"", "\"MainGameAppName\": \"BaseGame\""), &g),
          "epic: an add-on (DLC) - skipped");
    CHECK(!games_epic_parse(changed("\"games\", ", ""), &g), "epic: not a game (engine, tool) - skipped");
    CHECK(!games_epic_parse(changed("\"AppName\": \"Fortnite\",", "\"AppName\": \"For tnite&x=1\","), &g),
          "epic: strange id is not put into an address");
    CHECK(!games_epic_parse(changed("\"DisplayName\": \"Fortnite\",", ""), &g) && !games_epic_parse("", &g) &&
          !games_epic_parse("not json at all", &g), "epic: no name / empty / garbage - skipped");
    CHECK(games_epic_parse(changed("\t\"CatalogNamespace\": \"fn\",\n", ""), &g) &&
          !lstrcmpW(g.launch, L"com.epicgames.launcher://apps/Fortnite?action=launch&silent=true"),
          "epic: old records without a namespace get the short address");
    CHECK(games_epic_parse(changed("FortniteGame/Binaries/Win64/FortniteLauncher.exe", "../../Windows/evil.exe"), &g) && !g.exe[0],
          "epic: a program outside the game folder is ignored");
}

static void test_listed(void)
{
    ItemList l = {0};
    GameFound g;
    games_epic_parse(kFortnite, &g);
    CHECK(!games_listed(&l, &g), "listed: empty shelf - not listed");

    CHECK(games_same_name(L"The Witcher 3: Wild Hunt", L"the witcher 3 wild hunt") &&
          games_same_name(L"Rainbow Six\x00AE Siege", L"Rainbow Six Siege") &&
          !games_same_name(L"Portal", L"Portal 2") && !games_same_name(L"", L""), "same name ignores case and punctuation");

    add(&l, L"Paint", SRC_DESKTOP, TYPE_PROGRAM, L"C:\\Windows\\mspaint.exe");
    CHECK(!games_listed(&l, &g), "listed: unrelated shortcut does not count");

    Item *folder = add(&l, L"Fortnite", SRC_DESKTOP, TYPE_FOLDER, L"");
    CHECK(!games_listed(&l, &g), "listed: a folder with the same name is not the game");
    folder->type = TYPE_LINK;
    CHECK(games_listed(&l, &g), "listed: desktop shortcut with the same name");
    lstrcpyW(folder->name, L"Fortik");
    CHECK(!games_listed(&l, &g), "listed: renamed shortcut with no target - unknown");
    lstrcpyW(folder->target, L"com.epicgames.launcher://apps/Fortnite?action=launch&silent=true");
    CHECK(games_listed(&l, &g), "listed: renamed shortcut is known by its Epic address (old form)");
    lstrcpyW(folder->target, L"com.epicgames.launcher://apps/fn%3A4fe75bbc5a674f4f9b356b5c90567da5%3AFortnite?action=launch&silent=true");
    CHECK(games_listed(&l, &g), "listed: ...and by the new form");
    lstrcpyW(folder->target, L"com.epicgames.launcher://apps/FortniteTwo?action=launch&silent=true");
    CHECK(!games_listed(&l, &g), "listed: another game's address does not count");
    lstrcpyW(folder->target, L"com.epicgames.launcher://apps/SuperFortnite?action=launch&silent=true");
    CHECK(!games_listed(&l, &g), "listed: ...even if its id ends the same way");
    lstrcpyW(folder->target, L"https://example.invalid/Fortnite?x");
    CHECK(!games_listed(&l, &g), "listed: a web link that merely mentions the name does not count");
    lstrcpyW(folder->target, L"c:\\program files\\epic games\\fortnite\\FortniteGame\\Binaries\\Win64\\FortniteLauncher.exe");
    CHECK(games_listed(&l, &g), "listed: shortcut straight to the game's program");

    l.count = 0;
    add(&l, L"Fortnite", SRC_STEAM, TYPE_GAME, L"");
    CHECK(!games_listed(&l, &g), "listed: a Steam game with the same name is a different copy");
    add(&l, L"FORTNITE", SRC_GAME, TYPE_GAME, L"");
    CHECK(games_listed(&l, &g), "listed: already found at another launcher");
    l.count = 0;
    Item *same = add(&l, L"Whatever", SRC_GAME, TYPE_GAME, L"");
    lstrcpyW(same->path, g.launch);
    CHECK(games_listed(&l, &g), "listed: exactly this launch address is already there");

    Item it = {0};
    lstrcpyW(it.kind, L"GOG");
    CHECK(!lstrcmpW(games_launcher(&it), L"GOG"), "launcher name for the search list");
    lstrcpyW(it.path, L"steam://rungameid/620");
    CHECK(!items_is_file(&it), "an address is not a file");
    lstrcpyW(it.path, L"D:\\GOG Games\\Stardew Valley\\Launch Stardew Valley.lnk");
    CHECK(items_is_file(&it), "a shortcut is a file");
    items_free(&l);
}

/* Убрал игру с полки (Del) — она не должна тут же появиться снова из другого
   источника: у игры их бывает два (ярлык на столе и библиотека лаунчера). */
static void test_removed(void)
{
    ItemList l = {0};
    GameFound g;
    games_epic_parse(kFortnite, &g);

    /* Steam: ярлык на столе и игра из библиотеки — один значок, из библиотеки. */
    Item *link = add(&l, L"Deadlock", SRC_DESKTOP, TYPE_GAME, L"steam://rungameid/1422450");
    link->steam_id = 1422450;
    Item *game = add(&l, L"Deadlock", SRC_STEAM, TYPE_GAME, L"");
    lstrcpyW(game->path, L"steam://rungameid/1422450");
    game->steam_id = 1422450;
    items_merge_steam(&l);
    items_drop_removed(&l);
    CHECK(l.count == 1 && l.items[0].source == SRC_STEAM, "steam: shortcut and library game make one icon");

    /* Убрали игру из библиотеки: ярлык со стола её место не занимает. */
    l.count = 0;
    link = add(&l, L"Deadlock", SRC_DESKTOP, TYPE_GAME, L"steam://rungameid/1422450");
    link->steam_id = 1422450;
    game = add(&l, L"Deadlock", SRC_STEAM, TYPE_GAME, L"");
    game->steam_id = 1422450;
    game->removed = TRUE;
    items_merge_steam(&l);
    items_drop_removed(&l);
    CHECK(l.count == 0, "steam: the library game is removed - its desktop shortcut does not come back instead");

    /* Убрали ярлык: игра из библиотеки на его месте не появляется. */
    l.count = 0;
    link = add(&l, L"Deadlock", SRC_DESKTOP, TYPE_GAME, L"steam://rungameid/1422450");
    link->steam_id = 1422450;
    link->removed = TRUE;
    game = add(&l, L"Deadlock", SRC_STEAM, TYPE_GAME, L"");
    game->steam_id = 1422450;
    add(&l, L"Portal 2", SRC_STEAM, TYPE_GAME, L"")->steam_id = 620;
    items_merge_steam(&l);
    items_drop_removed(&l);
    CHECK(l.count == 1 && l.items[0].steam_id == 620, "steam: the shortcut is removed - the game is removed, other games stay");

    /* Другие лаунчеры: убранный ярлык всё ещё «занимает место» своей игры. */
    l.count = 0;
    link = add(&l, L"Fortnite", SRC_DESKTOP, TYPE_LINK, L"com.epicgames.launcher://apps/Fortnite?action=launch&silent=true");
    link->removed = TRUE;
    CHECK(games_listed(&l, &g), "epic: a removed shortcut still stands for its game - the game is not added instead");
    items_drop_removed(&l);
    CHECK(l.count == 0, "and the removed shortcut itself never reaches the shelf");
    items_free(&l);
}

int main(void)
{
    test_json();
    test_epic();
    test_listed();
    test_removed();
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
