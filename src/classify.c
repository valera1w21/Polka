#include <windows.h>
#include <wchar.h>
#include "classify.h"
#include "groups.h"
#include "lang.h"

const wchar_t *group_name(int group)
{
    switch (group) {
    case GROUP_GAMES: return TR(L"Игры");
    case GROUP_CODE:  return TR(L"Код");
    default:          return TR(L"Остальное");
    }
}

/* Слова ищутся в строке «подпись|цель» в нижнем регистре.
   Слишком короткие слова («git», «node») опасны: «git» сидит внутри «digital»,
   поэтому они записаны с соседними символами. */
static const wchar_t *const kGameWords[] = {
    L"steam://", L"steamapps", L"\\steam\\", L"steam.exe", L"com.epicgames",
    L"epic games", L"riot", L"valorant", L"minecraft", L"prismlauncher",
    L"curseforge", L"modrinth", L"gog galaxy", L"battle.net", L"ubisoft",
    L"ea app", L"xbox", L"\\games\\", L"deadlock", L"heroic", L"lutris",
};

static const wchar_t *const kCodeWords[] = {
    L"visual studio", L"vs code", L"vscode", L"\\code.exe", L"ghidra",
    L"\\git\\", L"git bash", L"github", L"gitkraken", L"terminal", L"wt.exe",
    L"powershell", L"cmd.exe", L"\\zig", L"jetbrains", L"intellij", L"pycharm",
    L"clion", L"webstorm", L"godot", L"android studio", L"docker", L"wsl",
    L"notepad++", L"sublime", L"cursor", L"lm studio", L"postman",
    L"\\nodejs\\", L"python", L"putty", L"winscp", L"filezilla", L"x64dbg",
};

static int has_any(const wchar_t *text, const wchar_t *const *words, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (wcsstr(text, words[i]))
            return 1;
    return 0;
}

int classify_guess(const wchar_t *name, const wchar_t *target)
{
    wchar_t text[1200];
    size_t n = 0;

    for (const wchar_t *p = name; p && *p && n < 500; p++)
        text[n++] = *p;
    text[n++] = L'|';
    for (const wchar_t *p = target; p && *p && n < 1190; p++)
        text[n++] = *p;
    text[n] = 0;
    CharLowerBuffW(text, (DWORD)n);

    /* Сначала «Код»: у программ разработчика не бывает игровых слов,
       а вот «terminal» в названии игры встретить можно реже, чем наоборот. */
    if (has_any(text, kCodeWords, sizeof kCodeWords / sizeof kCodeWords[0]))
        return GROUP_CODE;
    if (has_any(text, kGameWords, sizeof kGameWords / sizeof kGameWords[0]))
        return GROUP_GAMES;
    return GROUP_OTHER;
}
