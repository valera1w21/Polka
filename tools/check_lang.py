#!/usr/bin/env python3
"""Проверка перевода Полки на английский.

    python3 tools/check_lang.py

Надписи в коде написаны по-русски и помечены (см. src/lang.h):
    TR(L"…")        перевести и показать
    TR_LATER(L"…")  надпись в таблице; переводит её TR(…) там, где показывают
    NO_TR(L"…")     русское слово, которое не показывают (по нему ищут)
Английские надписи лежат парами в src/lang_en.h.

Что здесь проверяется:
  * в коде нет русских строк без пометки;
  * у каждой надписи есть перевод, и в таблице нет лишних и повторных пар;
  * вставки (%s, %d…) в переводе те же и в том же порядке — иначе программа
    подставит не то или упадёт;
  * табуляции (в меню за ними идёт клавиша), нулевые символы (в списках типов
    файлов) и пробелы по краям в переводе такие же;
  * все символы обеих надписей есть в шрифте вида DOS (иначе там будет «?»).

Запускается из tools/run_tests.sh, то есть и на GitHub при каждом изменении.
"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "src"
TABLE = SRC / "lang_en.h"
FONT = ROOT / "res" / "vga16.psf"

MARKS = ("TR", "TR_LATER", "NO_TR")
# У этих файлов перевод устроен по-своему, пометки им не нужны:
OWN_TRANSLATION = {
    "lang_en.h",        # сама таблица
    "winsettings.c",    # у каждой настройки Windows английское название — в соседнем столбце
}

CYRILLIC = re.compile(r"[А-Яа-яЁё]")
SPEC = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|I64)?[a-zA-Z]|%%")
TOKEN = re.compile(r"""
      (?P<space>\s+)
    | (?P<comment>/\*.*?\*/|//[^\n]*)
    | (?P<wide>L"(?:\\.|[^"\\\n])*")
    | (?P<narrow>"(?:\\.|[^"\\\n])*")
    | (?P<char>L?'(?:\\.|[^'\\\n])+')
    | (?P<word>[A-Za-z_][A-Za-z0-9_]*)
    | (?P<other>.)
""", re.S | re.X)
ESCAPES = {"n": "\n", "t": "\t", "0": "\0", "r": "\r", '"': '"', "'": "'", "\\": "\\"}


def unescape(literal, where):
    """L"…" → сам текст."""
    body, out, i = literal[2:-1], [], 0
    while i < len(body):
        if body[i] == "\\":
            i += 1
            if body[i] not in ESCAPES:
                raise SystemExit(f"{where}: непонятная запись \\{body[i]} в строке")
            out.append(ESCAPES[body[i]])
        else:
            out.append(body[i])
        i += 1
    return "".join(out)


def tokens(path):
    """Слова, знаки и строки файла (без пробелов и комментариев): (вид, текст, строка)."""
    text = path.read_text(encoding="utf-8")
    out, line = [], 1
    for m in TOKEN.finditer(text):
        if m.lastgroup not in ("space", "comment"):
            out.append((m.lastgroup, m.group(), line))
        line += m.group().count("\n")
    return out


def wide_strings(path):
    """Широкие строки файла. Соседние (L"а" L"б") склеены, как их склеит компилятор.
    Отдаёт (текст, пометка или None, строка)."""
    toks, out, i = tokens(path), [], 0
    while i < len(toks):
        if toks[i][0] != "wide":
            i += 1
            continue
        j = i
        while j + 1 < len(toks) and toks[j + 1][0] == "wide":
            j += 1
        where = f"{path.name}:{toks[i][2]}"
        text = "".join(unescape(t[1], where) for t in toks[i:j + 1])
        marked = (i >= 2 and toks[i - 1][1] == "(" and toks[i - 2][1] in MARKS
                  and j + 1 < len(toks) and toks[j + 1][1] == ")")
        out.append((text, toks[i - 2][1] if marked else None, toks[i][2]))
        i = j + 1
    return out


def read_table():
    """Пары из lang_en.h: [(русский, английский, строка)]."""
    strings = wide_strings(TABLE)
    if len(strings) % 2:
        raise SystemExit(f"{TABLE.name}: строк нечётное число — у какой-то надписи нет пары")
    return [(strings[i][0], strings[i + 1][0], strings[i][2]) for i in range(0, len(strings), 2)]


def font_chars():
    """Символы, которые есть в шрифте вида DOS (PSF1 с таблицей Юникода)."""
    data = FONT.read_bytes()
    if data[:2] != b"\x36\x04" or not data[2] & 2:
        raise SystemExit(f"{FONT.name}: это не шрифт PSF1 с таблицей символов")
    glyphs = 512 if data[2] & 1 else 256
    table = data[4 + glyphs * data[3]:]
    codes = struct.unpack(f"<{len(table) // 2}H", table[:len(table) // 2 * 2])
    return {chr(c) for c in codes if c < 0xFFFE}


def key(text):
    """По чему программа ищет перевод: текст до первого нулевого символа (так сравнивает wcscmp)."""
    return text.split("\0", 1)[0]


def shown(text):
    """Начало надписи для сообщения об ошибке — в одну строку."""
    return key(text)[:60].replace("\n", "\\n")


def edges(text):
    """Пробелы в начале и в конце."""
    return len(text) - len(text.lstrip(" ")), len(text) - len(text.rstrip(" "))


def pair_problems(russian, english, known_chars):
    """Чем перевод не сходится с русской надписью."""
    problems = []
    if not english:
        problems.append("перевод пустой")
    if CYRILLIC.search(english):
        problems.append("в переводе остались русские буквы")
    if SPEC.findall(russian) != SPEC.findall(english):
        problems.append(f"вставки разные: {SPEC.findall(russian)} и {SPEC.findall(english)}")
    for char, name in (("\t", "табуляций"), ("\0", "нулевых символов")):
        if russian.count(char) != english.count(char):
            problems.append(f"{name} разное число")
    if russian.endswith("\0") != english.endswith("\0"):
        problems.append("нулевой символ в конце должен быть в обеих")
    if edges(russian) != edges(english):
        problems.append("пробелы по краям разные")
    unknown = sorted(set(russian + english) - known_chars - set("\n\t\0"))
    if unknown:
        problems.append("нет в шрифте вида DOS: " + " ".join(f"{c} (U+{ord(c):04X})" for c in unknown))
    return problems


def main():
    errors = []
    used = {}                                   # ключ → (текст, «файл:строка»)
    for path in sorted(SRC.glob("*.[ch]")):
        if path.name in OWN_TRANSLATION:
            continue
        for text, mark, line in wide_strings(path):
            where = f"src/{path.name}:{line}"
            if mark is None and CYRILLIC.search(text):
                errors.append(f"{where}: русская строка без пометки TR / TR_LATER / NO_TR: «{shown(text)}»")
            if mark in ("TR", "TR_LATER"):
                first = used.setdefault(key(text), (text, where))
                if first[0] != text:
                    errors.append(f"{where}: начинается так же, как надпись в {first[1]}, а дальше другая — "
                                  f"перевод найдётся не тот: «{shown(text)}»")

    known_chars = font_chars()
    seen = {}
    for russian, english, line in read_table():
        where = f"src/{TABLE.name}:{line}"
        if key(russian) in seen:
            errors.append(f"{where}: эта надпись уже переведена в строке {seen[key(russian)]}: «{shown(russian)}»")
            continue
        seen[key(russian)] = line
        if key(russian) not in used:
            errors.append(f"{where}: такой надписи в коде больше нет (лишняя пара): «{shown(russian)}»")
        elif used[key(russian)][0] != russian:
            errors.append(f"{where}: надпись в коде ({used[key(russian)][1]}) отличается от записанной здесь")
        for problem in pair_problems(russian, english, known_chars):
            errors.append(f"{where}: {problem}: «{shown(russian)}»")

    for k, (_, where) in sorted(used.items(), key=lambda item: item[1][1]):
        if k not in seen:
            errors.append(f"{where}: нет перевода в src/{TABLE.name}: «{shown(k)}»")

    if errors:
        print("\n".join(errors))
        print(f"Перевод: ошибок — {len(errors)}", file=sys.stderr)
        return 1
    print(f"Перевод: надписей — {len(used)}, у каждой есть английская пара.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
