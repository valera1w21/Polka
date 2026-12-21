"""Значки самой Полки: три варианта, каждый — SVG и готовый .ico со всеми размерами.

    python3 res/icons/make_app_icons.py      (нужны rsvg-convert и ImageMagick)

Большие размеры (48+) рисуются подробно, маленькие (16–32) — проще: на 16 точках
мелкие детали превращаются в кашу. Ретро-вариант нарисован по клеточкам
и увеличивается без сглаживания.
"""
import struct
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
SIZES = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]


def svg(body: str, defs: str = "", size: int = 256, crisp: bool = False) -> str:
    render = ' shape-rendering="crispEdges"' if crisp else ""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" '
            f'viewBox="0 0 {size} {size}"{render}><defs>{defs}</defs>{body}</svg>')


# ---------- A. «Полка» — тёмная плитка, три книги цветов групп ----------

A_DEFS = """
<linearGradient id="bg" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#2b2e38"/><stop offset="1" stop-color="#16171c"/></linearGradient>
<linearGradient id="plank" x1="0" y1="0" x2="0" y2="1">
  <stop offset="0" stop-color="#5a5f6e"/><stop offset="1" stop-color="#3a3e4a"/></linearGradient>
<linearGradient id="shine" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#fff" stop-opacity="0.22"/><stop offset="0.35" stop-color="#fff" stop-opacity="0"/></linearGradient>
<filter id="soft" x="-20%" y="-20%" width="140%" height="140%"><feGaussianBlur stdDeviation="4"/></filter>
"""


def a_big() -> str:
    book = lambda x, y, w, h, c: (
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="{c}"/>'
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="7" fill="url(#shine)"/>'
        f'<rect x="{x}" y="{y + 18}" width="{w}" height="7" fill="#000" opacity="0.18"/>'
        f'<rect x="{x}" y="{y + h - 26}" width="{w}" height="7" fill="#000" opacity="0.18"/>')
    return svg(f"""
<rect x="8" y="8" width="240" height="240" rx="56" fill="url(#bg)"/>
<rect x="9" y="9" width="238" height="238" rx="55" fill="none" stroke="#fff" stroke-opacity="0.07" stroke-width="2"/>
<ellipse cx="128" cy="186" rx="84" ry="10" fill="#000" opacity="0.45" filter="url(#soft)"/>
{book(58, 70, 40, 110, "#d08a45")}
{book(104, 92, 36, 88, "#46aa96")}
<g transform="rotate(-16 186 180)">{book(150, 104, 34, 76, "#9382c4")}</g>
<rect x="40" y="178" width="176" height="16" rx="6" fill="url(#plank)"/>
<rect x="40" y="178" width="176" height="4" rx="2" fill="#fff" opacity="0.18"/>
""", A_DEFS)


def a_small() -> str:
    return svg("""
<rect x="8" y="8" width="240" height="240" rx="52" fill="#20222a"/>
<rect x="52" y="64" width="44" height="124" rx="10" fill="#d08a45"/>
<rect x="106" y="94" width="42" height="94" rx="10" fill="#46aa96"/>
<rect x="158" y="114" width="42" height="74" rx="10" fill="#9382c4"/>
<rect x="36" y="192" width="184" height="22" rx="8" fill="#5a5f6e"/>
""")


# ---------- B. «Ночь» — готичная: тёмно-фиолетовая плитка, луна, книги ----------

B_DEFS = """
<radialGradient id="night" cx="0.65" cy="0.3" r="0.9">
  <stop offset="0" stop-color="#2a2140"/><stop offset="0.55" stop-color="#150f22"/><stop offset="1" stop-color="#09070e"/></radialGradient>
<radialGradient id="glow" cx="0.5" cy="0.5" r="0.5">
  <stop offset="0" stop-color="#e9e1ff" stop-opacity="0.35"/><stop offset="1" stop-color="#e9e1ff" stop-opacity="0"/></radialGradient>
<mask id="crescent"><rect width="256" height="256" fill="#fff"/><circle cx="196" cy="58" r="24" fill="#000"/></mask>
<linearGradient id="bshine" x1="0" y1="0" x2="1" y2="0">
  <stop offset="0" stop-color="#fff" stop-opacity="0.16"/><stop offset="0.4" stop-color="#fff" stop-opacity="0"/></linearGradient>
"""


def b_big() -> str:
    book = lambda x, y, w, h, c, band: (
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="{c}"/>'
        f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="url(#bshine)"/>'
        f'<rect x="{x}" y="{y + 16}" width="{w}" height="4" fill="{band}"/>'
        f'<rect x="{x}" y="{y + h - 20}" width="{w}" height="4" fill="{band}"/>')
    stars = "".join(f'<circle cx="{x}" cy="{y}" r="{r}" fill="#d9d2ee" opacity="{o}"/>'
                    for x, y, r, o in [(52, 50, 2.2, .8), (88, 36, 1.5, .6), (120, 62, 1.8, .7), (66, 92, 1.3, .5), (150, 30, 1.4, .5)])
    return svg(f"""
<rect x="8" y="8" width="240" height="240" rx="56" fill="url(#night)"/>
<rect x="9" y="9" width="238" height="238" rx="55" fill="none" stroke="#b8a6e6" stroke-opacity="0.18" stroke-width="2"/>
{stars}
<circle cx="182" cy="66" r="44" fill="url(#glow)"/>
<circle cx="182" cy="66" r="26" fill="#ece6d6" mask="url(#crescent)"/>
{book(60, 96, 34, 92, "#8e2b3a", "#c9a96e")}
{book(100, 112, 30, 76, "#4b3a7a", "#c9a96e")}
<g transform="rotate(-14 176 188)">{book(140, 120, 28, 68, "#cfc6b0", "#8e2b3a")}</g>
<rect x="42" y="186" width="172" height="12" rx="4" fill="#2e2740"/>
<rect x="42" y="186" width="172" height="3" rx="1.5" fill="#b8a6e6" opacity="0.35"/>
""", B_DEFS)


def b_small() -> str:
    return svg("""
<rect x="8" y="8" width="240" height="240" rx="52" fill="#150f22"/>
<circle cx="186" cy="70" r="34" fill="#ece6d6"/><circle cx="204" cy="56" r="30" fill="#150f22"/>
<rect x="52" y="92" width="44" height="100" rx="8" fill="#a33244"/>
<rect x="106" y="112" width="40" height="80" rx="8" fill="#6a52a8"/>
<rect x="156" y="128" width="40" height="64" rx="8" fill="#d8cfb8"/>
<rect x="36" y="194" width="184" height="20" rx="6" fill="#3a3150"/>
""")


# ---------- C. «Ретро» — пиксели и палитра Windows 95 ----------

def pixels(grid: list[str], palette: dict[str, str], cell: int) -> str:
    out = []
    for y, row in enumerate(grid):
        for x, ch in enumerate(row):
            if ch in palette:
                out.append(f'<rect x="{x * cell}" y="{y * cell}" width="{cell}" height="{cell}" fill="{palette[ch]}"/>')
    return "".join(out)


C_PALETTE = {"K": "#000000", "W": "#ffffff", "G": "#c0c0c0", "D": "#808080", "N": "#000080",
             "T": "#008080", "R": "#c00000", "Y": "#ffd000", "B": "#2050ff", "L": "#00a000", "M": "#800080"}

C_32 = [
    "................................",
    "..TTTTTTTTTTTTTTTTTTTTTTTTTTTT..",
    ".TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT.",
    ".TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT.",
    ".TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT.",
    ".TTTTTKKKKKTTTTTTTTTTTTTTTTTTTT.",
    ".TTTTKRRRRRKTTTTTTTTTTTTTTTTTTT.",
    ".TTTTKRWRRRKTKKKKKTTTTTTTTTTTTT.",
    ".TTTTKRWRRRKKBBBBBKTTTTTTTTTTTT.",
    ".TTTTKRRRRRKKBWBBBKTTTTTKKKTTTT.",
    ".TTTTKYYYYYKKBBBBBKTTTTKMMMKTTT.",
    ".TTTTKRRRRRKKYYYYYKTTTKMWMMKTTT.",
    ".TTTTKRRRRRKKBBBBBKTTKMMMMKTTTT.",
    ".TTTTKRRRRRKKBBBBBKTKMMMMKTTTTT.",
    ".TTTTKRRRRRKKBBBBBKKMYYMKTTTTTT.",
    ".TTTTKRRRRRKKBBBBBKKMMMKTTTTTTT.",
    ".TTTTKRRRRRKKBBBBBKKMMKTTTTTTTT.",
    ".TTTTKRRRRRKKBBBBBKKMKTTTTTTTTT.",
    ".TTTTKYYYYYKKYYYYYKKKTTTTTTTTTT.",
    ".TTTTKRRRRRKKBBBBBKKTTTTTTTTTTT.",
    ".TTTKKKKKKKKKKKKKKKKKKKKKKKKTTT.",
    ".TTTKWWWWWWWWWWWWWWWWWWWWWWDKTT.",
    ".TTTKWGGGGGGGGGGGGGGGGGGGGGDKTT.",
    ".TTTKDDDDDDDDDDDDDDDDDDDDDDDKTT.",
    ".TTTKKKKKKKKKKKKKKKKKKKKKKKKKTT.",
    ".TTTTKDKTTTTTTTTTTTTTTTTTKDKTTT.",
    ".TTTTKDKTTTTTTTTTTTTTTTTTKDKTTT.",
    ".TTTTKKKTTTTTTTTTTTTTTTTTKKKTTT.",
    ".TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT.",
    ".TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT.",
    "..TTTTTTTTTTTTTTTTTTTTTTTTTTTT..",
    "................................",
]

C_16 = [
    "................",
    ".TTTTTTTTTTTTTT.",
    ".TTKKKTTTTTTTTT.",
    ".TKRRRKKKKTTTTT.",
    ".TKRWRKBBBKTKKT.",
    ".TKRRRKBWBKKMMK.",
    ".TKYYYKBBBKKMMK.",
    ".TKRRRKYYYKMMKT.",
    ".TKRRRKBBBKMKTT.",
    ".TKRRRKBBBKKTTT.",
    ".TKKKKKKKKKKKKT.",
    ".TKWWWWWWWWWWDK.",
    ".TKDDDDDDDDDDDK.",
    ".TTKDKTTTTTKDKT.",
    ".TTTTTTTTTTTTTT.",
    "................",
]


def c_big() -> str:
    return svg(pixels(C_32, C_PALETTE, 8), crisp=True)


def c_small() -> str:
    return svg(pixels(C_16, C_PALETTE, 16), crisp=True)


# ---------- D. «Ночь-ретро» — «Ночь», нарисованная по клеточкам ----------

D_PALETTE = {"N": "#1a1230", "E": "#2a1f45", "S": "#d9d2ee", "M": "#ece6d6", "K": "#07050c",
             "C": "#a33244", "c": "#6e1f2c", "V": "#6a52a8", "v": "#43317a", "B": "#d8cfb8",
             "b": "#9c927a", "G": "#c9a96e", "P": "#4a3f66", "p": "#8a78b8", "n": "#0d0817"}


def stamp(grid: list[list[str]], sprite: str, x0: int, y0: int) -> None:
    """Наложить картинку из строк (точка — прозрачно) с левого верхнего угла (x0, y0)."""
    for dy, row in enumerate(sprite.strip("\n").split("\n")):
        for dx, ch in enumerate(row):
            if ch != ".":
                grid[y0 + dy][x0 + dx] = ch


MOON_32 = """
..MMM...
.MMM....
MMM.....
MMM.....
MMM.....
MMM.....
.MMM....
..MMM...
"""
RED_BOOK_32 = """
KKKKKK
KCCCcK
KGGGGK
KCCCcK
KCCCcK
KCCCcK
KCCCcK
KCCCcK
KGGGGK
KCCCcK
KCCCcK
"""
VIOLET_BOOK_32 = """
KKKKK
KVVvK
KGGGK
KVVvK
KVVvK
KVVvK
KGGGK
KVVvK
"""
# Белая книга с двумя красными полосками (белый-красный-белый-красный-белый)
# прислонилась к фиолетовой, как в «Ночи». Ступеньки наклона — посреди белой
# части, не на полосках: так книга выглядит целой, а не стопкой кубиков.
LEANING_BOOK_32 = """
KKKKKK..
KBBBbK..
KCCCCK..
KBBBbK..
.KBBBbK.
.KBBBbK.
.KBBBbK.
..KBBBbK
..KCCCCK
..KBBBbK
..KKKKKK
"""

NIGHT_16 = """
................
..EEEEEEEEEEEE..
.EEESEEEEEMMEEE.
.EEEEEESEMMEEEE.
.ESEEEEEEMMEEEE.
.EEEEEEEEEMMEEE.
.NNKKKNNNNNNNNN.
.NNCCcNNBBbNNNN.
.NNGGGKKCCCNNNN.
.NNCCcVVvBBbNNN.
.NNCCcGGGCCCNNN.
.NNCCcVVvBBbNNN.
.NppppppppppppN.
.NPPPPPPPPPPPPN.
.NNnnnnnnnnnnNN.
................
"""


def night_grid(n: int) -> list[str]:
    """Сетка n x n (32 или 16): ночь, звёзды, луна, три книги на полке."""
    if n == 16:
        rows = NIGHT_16.strip("\n").split("\n")
        assert all(len(r) == 16 for r in rows) and len(rows) == 16
        return rows
    g = [["." for _ in range(32)] for _ in range(32)]
    for y in range(1, 31):                        # плитка: небо сверху светлее, углы срезаны
        for x in range(1, 31):
            g[y][x] = "E" if y <= 11 else "N"
    for x, y in [(1, 1), (30, 1), (1, 30), (30, 30)]:
        g[y][x] = "."
    for x, y in [(5, 4), (10, 3), (14, 7), (8, 9), (17, 5)]:
        g[y][x] = "S"
    stamp(g, MOON_32, 21, 3)
    dy = 2                                         # книги и полка чуть ниже — по центру плитки
    stamp(g, RED_BOOK_32, 5, 11 + dy)
    stamp(g, VIOLET_BOOK_32, 11, 14 + dy)
    stamp(g, LEANING_BOOK_32, 15, 11 + dy)
    for x in range(4, 28):                         # полка висит на стене: без ножек, с тенью
        g[22 + dy][x] = "p"
        g[23 + dy][x] = "P"
        g[24 + dy][x] = "K"
    for x in range(5, 27):
        g[25 + dy][x] = "n"
    return ["".join(row) for row in g]


def d_big() -> str:
    return svg(pixels(night_grid(32), D_PALETTE, 8), crisp=True)


def d_small() -> str:
    return svg(pixels(night_grid(16), D_PALETTE, 16), crisp=True)


# ---------- Сборка ----------

def render(svg_text: str, size: int, out: Path, crisp: bool) -> None:
    src = out.with_suffix(".svg.tmp")
    src.write_text(svg_text)
    subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-o", str(out), str(src)], check=True)
    src.unlink()
    if crisp:   # пиксели: рисуем крупно и уменьшаем «по точкам», без мыла
        pass


def build(name: str, big, small, crisp: bool = False) -> None:
    pngs = []
    (HERE / f"{name}.svg").write_text(big())
    for size in SIZES:
        png = HERE / f"_{name}_{size}.png"
        if crisp:
            source = small() if size <= 24 else big()
            base = 16 if size <= 24 else 32
            tmp = HERE / f"_{name}_base.png"
            render(source, base, tmp, crisp)
            subprocess.run(["convert", str(tmp), "-filter", "point", "-resize", f"{size}x{size}", str(png)], check=True)
            tmp.unlink()
        else:
            render(small() if size <= 32 else big(), size, png, crisp)
        pngs.append(png)
    write_ico(pngs, HERE / f"{name}.ico")
    for png in pngs:
        png.unlink()


def write_ico(pngs: list[Path], out: Path) -> None:
    """Собрать .ico из готовых PNG (каждый размер — сжатым PNG, Windows Vista+
    это понимает): файл получается в разы меньше, чем с BMP внутри."""
    blobs = [p.read_bytes() for p in pngs]
    sizes = [struct.unpack(">II", b[16:24]) for b in blobs]       # ширина и высота из заголовка PNG
    header = struct.pack("<HHH", 0, 1, len(blobs))
    offset = 6 + 16 * len(blobs)
    entries = b""
    for blob, (w, h) in zip(blobs, sizes):
        entries += struct.pack("<BBBBHHII", w % 256, h % 256, 0, 0, 1, 32, len(blob), offset)
        offset += len(blob)
    out.write_bytes(header + entries + b"".join(blobs))


if __name__ == "__main__":
    build("polka-shelf", a_big, a_small)
    build("polka-night", b_big, b_small)
    build("polka-retro", c_big, c_small, crisp=True)
    build("polka-night-retro", d_big, d_small, crisp=True)
    print("готово:", ", ".join(p.name for p in sorted(HERE.glob("*.ico"))))
