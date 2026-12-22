/* Проверка чистой логики: угадывание группы и «горячий угол». */
#include <windows.h>
#include <stdio.h>
#include "../src/groups.h"
#include "../src/classify.h"
#include "../src/trigger.h"
#include "../src/text.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

int main(void)
{
    CHECK(classify_guess(L"Deadlock", L"steam://rungameid/1422450") == GROUP_GAMES, "steam url -> games");
    CHECK(classify_guess(L"Valorant", L"C:\\Riot Games\\Riot Client\\RiotClientServices.exe") == GROUP_GAMES, "riot -> games");
    CHECK(classify_guess(L"Fortnite", L"com.epicgames.launcher://apps/x") == GROUP_GAMES, "epic -> games");
    CHECK(classify_guess(L"Visual Studio Code", L"C:\\Users\\v\\AppData\\Local\\Programs\\Microsoft VS Code\\Code.exe") == GROUP_CODE, "vscode -> code");
    CHECK(classify_guess(L"Ghidra", L"D:\\tools\\ghidra_11\\ghidraRun.bat") == GROUP_CODE, "ghidra -> code");
    CHECK(classify_guess(L"Terminal", L"") == GROUP_CODE, "terminal -> code");
    CHECK(classify_guess(L"Digital Photo", L"C:\\Photos\\digital.exe") == GROUP_OTHER, "digital is not git");
    CHECK(classify_guess(L"Spider Solitaire", L"") == GROUP_OTHER, "spider is not rider");
    CHECK(classify_guess(L"Firefox", L"C:\\Program Files\\Mozilla Firefox\\firefox.exe") == GROUP_OTHER, "firefox -> other");
    CHECK(classify_guess(L"", L"") == GROUP_OTHER, "empty -> other");
    CHECK(classify_guess(NULL, NULL) == GROUP_OTHER, "null -> other");

    RECT m = { 1920, 0, 3840, 1080 };
    POINT tl = { 1920, 0 }, tr = { 3839, 0 }, bl = { 1920, 1079 }, br = { 3839, 1079 }, mid = { 2500, 500 };
    CHECK(corner_hit(CORNER_TOP_LEFT, tl, &m) && !corner_hit(CORNER_TOP_LEFT, tr, &m), "top-left zone");
    CHECK(corner_hit(CORNER_TOP_RIGHT, tr, &m), "top-right zone");
    CHECK(corner_hit(CORNER_BOTTOM_LEFT, bl, &m), "bottom-left zone");
    CHECK(corner_hit(CORNER_BOTTOM_RIGHT, br, &m), "bottom-right zone");
    CHECK(!corner_hit(CORNER_TOP_LEFT, mid, &m) && !corner_hit(CORNER_OFF, tl, &m), "middle and off");

    CornerState s = { 0, FALSE };
    int fired = 0;
    for (int i = 0; i < 10; i++) fired += corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 0, "already in corner at start: no fire");
    corner_tick(&s, FALSE, FALSE);
    fired = 0;
    for (int i = 0; i < 2; i++) fired += corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 0, "200 ms is not enough");
    fired = corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 1, "300 ms fires");
    fired = 0;
    for (int i = 0; i < 20; i++) fired += corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 0, "fires once while staying");
    corner_tick(&s, FALSE, FALSE);
    fired = 0;
    for (int i = 0; i < 10; i++) fired += corner_tick(&s, TRUE, TRUE);
    CHECK(fired == 0, "blocked (fullscreen game) never fires");
    fired = 0;
    for (int i = 0; i < 3; i++) fired += corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 1, "fires after block ends");
    corner_tick(&s, FALSE, FALSE);
    corner_tick(&s, TRUE, FALSE); corner_tick(&s, TRUE, FALSE);
    corner_tick(&s, FALSE, FALSE);
    fired = corner_tick(&s, TRUE, FALSE);
    CHECK(fired == 0, "passing through the corner does not fire");

    /* Подписи: знаки направления письма (трюк с «перевёрнутым» расширением) убираются. */
    wchar_t trick[] = L"photo\x202Egpj.exe", clean[] = L"Отчёт за декабрь.pdf";
    text_strip_bidi(trick);
    CHECK(lstrcmpW(trick, L"photogpj.exe") == 0, "bidi override removed from a file name");
    text_strip_bidi(clean);
    CHECK(lstrcmpW(clean, L"Отчёт за декабрь.pdf") == 0, "ordinary names stay as they are");

    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
