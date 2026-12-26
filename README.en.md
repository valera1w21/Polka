<p align="center"><a href="README.md">Русский</a> &nbsp;·&nbsp; <b>English</b></p>

<p align="center">
  <img src="res/icons/polka-night-retro.svg" width="112" alt="Polka icon: a shelf of books under the moon">
</p>

<h1 align="center">Polka</h1>

<p align="center">A clean desktop, with your programs at hand.<br>
<sub>“Polka” (Полка) is Russian for “shelf”.</sub></p>

<p align="center">
  <a href="https://github.com/valera1w21/Polka/releases/latest"><img src="https://img.shields.io/github/v/release/valera1w21/Polka?label=version&color=2ea44f" alt="Latest version"></a>
  <a href="https://github.com/valera1w21/Polka/actions/workflows/tests.yml"><img src="https://img.shields.io/github/actions/workflow/status/valera1w21/Polka/tests.yml?branch=main&label=tests" alt="Tests"></a>
  <a href="SECURITY.en.md"><img src="https://img.shields.io/badge/updates-signed-2ea44f" alt="Updates are signed"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-97ca00" alt="License: MIT"></a>
  <img src="https://img.shields.io/badge/Windows-10_and_11-0078d6" alt="Windows 10 and 11">
  <img src="https://img.shields.io/badge/one_file-no_install-6f42c1" alt="One file, no install">
  <img src="https://img.shields.io/badge/language-C-555555" alt="Language: C">
</p>

<p align="center">
  <a href="https://github.com/valera1w21/Polka/releases/latest/download/Polka.exe"><img src="https://img.shields.io/badge/Download-Polka.exe-2ea44f?style=for-the-badge" alt="Download Polka.exe"></a>
</p>

<p align="center">
  <a href="CHANGELOG.en.md"><img src="https://img.shields.io/badge/What's_new-30363d?style=for-the-badge" alt="What's new"></a>
  <a href="docs/keys.en.md"><img src="https://img.shields.io/badge/Keys_and_search-30363d?style=for-the-badge" alt="Keys and search"></a>
  <a href="docs/settings.en.md"><img src="https://img.shields.io/badge/Settings-30363d?style=for-the-badge" alt="Settings"></a>
  <a href="SECURITY.en.md"><img src="https://img.shields.io/badge/Security-30363d?style=for-the-badge" alt="Security"></a>
  <a href="docs/code.en.md"><img src="https://img.shields.io/badge/How_the_code_works-30363d?style=for-the-badge" alt="How the code works"></a>
</p>

<p align="center">
  <img src="docs/img/en/main.png" width="760" alt="Polka: the “Games” group">
</p>

The desktop icons disappear — only the wallpaper is left. Press **Alt+`**
(the key under Esc) or hold the mouse in a **screen corner**, and the shelf
slides out with the groups **Games**, **Code** and **Other**. Start typing — that
is already the search. Press Esc — the shelf hides and the desktop is clean again.

## What it does

- **Collects everything itself.** Desktop shortcuts, games from Steam, Epic Games,
  GOG, Ubisoft Connect and Riot, new files from Downloads. Your own files and
  folders can be dragged onto the shelf with the mouse.
- **Searches like the Start menu.** Programs, files and folders, Windows settings
  (“sound”, “bluetooth”, “services”) and a calculator: type `12*(3+4)` and get 84.
- **Three views.** The dark main one, “Classic” in the spirit of Windows 98, and
  DOS in the spirit of Norton Commander. F2 switches between them.
- **Your own order.** Move icons with the mouse or with Ctrl+arrows, and they
  stay where you put them.
- **Stays out of the way of games.** While a game is full screen, the screen
  corner is switched off and Polka keeps quiet. It does not touch anti-cheats:
  it never reaches into other programs and does not watch the keyboard.
- **Tells you about updates itself.** Every 6 hours it asks GitHub and offers to
  update in one click. Every update is signed: Polka will not install someone
  else’s file.
- **Survives a Windows reinstall.** The whole shelf is saved to one text file
  and loaded back.
- **In English and in Russian.** The language is chosen in the settings and
  changes at once. On the first start Polka takes the language of Windows.

<table>
  <tr>
    <td align="center"><img src="docs/img/en/search.png" width="380" alt="Search by sections"><br>Search</td>
    <td align="center"><img src="docs/img/en/settings.png" width="270" alt="The settings window"><br>Settings</td>
  </tr>
  <tr>
    <td align="center"><img src="docs/img/en/classic.png" width="380" alt="The “Classic” view"><br>The “Classic” view</td>
    <td align="center"><img src="docs/img/en/dos.png" width="380" alt="The DOS view"><br>The DOS view</td>
  </tr>
</table>

<sub>The pictures were taken on a test set of icons: letters instead of game
covers. You will have real icons and covers.</sub>

## Getting started

1. Download **Polka.exe** with the button above and put it wherever you like,
   for example in Documents. Nothing to install, no administrator rights needed.
2. Run it. The Polka icon appears by the clock, and the desktop icons hide
   (the files themselves stay where they are).
3. Press **Alt+`** or hold the mouse in the top-left corner of the screen.

On the first start Windows may show a blue window, “Windows protected your PC”.
That happens with programs that have no paid publisher signature. To run it:
“More info” → “Run anyway”. If you would rather not take it on trust — the code
is open, and a release can be verified: building from these sources gives the
same file, byte for byte ([how to verify](docs/code.en.md#verify-a-release)).

**To put everything back:** right-click the icon by the clock → “Quit Polka” —
the icons return to the desktop.

## The essentials

| To do this | Do that |
|---|---|
| Open the shelf | Alt+` or the mouse in a screen corner |
| Find anything | just type |
| Launch | Enter or a click |
| Go to another group | Tab |
| Change the view | F2 |
| Settings | F9 |
| Hide the shelf | Esc |

All the keys and mouse tricks are in the note
[“Keys, mouse and search”](docs/keys.en.md).

## Notes

| Note | What it is about |
|---|---|
| [What’s new](CHANGELOG.en.md) | every version and what changed in it |
| [Keys, mouse and search](docs/keys.en.md) | all the keys, dragging, the search sections |
| [Settings and icons](docs/settings.en.md) | what the settings offer, the shelf backup, where icons come from, what to do if something goes wrong |
| [Security](SECURITY.en.md) | what is protected and how, how to report a hole |
| [How the code works](docs/code.en.md) | how to build it yourself, how the code is laid out, how to verify a release |
| [What has been checked](docs/checks.en.md) | which checks exist and what has only been checked in Wine |
| [How to release versions](UPDATE.en.md) | for the author: a release in one button, the signing key |

## What Polka does to your computer

**It does:**

- hide the desktop icons with the same command Windows itself uses (right-click
  the desktop → View → Show desktop icons);
- keep its settings in the registry, under `HKCU\Software\Polka`;
- read (only read) the records Steam, Epic, GOG, Ubisoft and Riot keep about
  installed games;
- ask GitHub every 6 hours whether a new version is out. It goes nowhere else
  on the internet and sends nothing about you.

**It does not:**

- inject itself into other programs or install keyboard and mouse hooks;
- open other processes or ask for administrator rights;
- change or delete your files: an icon removed from the shelf is only an icon,
  the file stays where it was.

## License

Polka’s code is under the [MIT](LICENSE) license: take it, change it, share it —
just keep the line with the author’s name and the license text.

The font of the DOS view is FullCyrSlav-VGA16 by Dmitry Bolkhovityanov; it has
its own license, in [res/LICENSE-u_vga16.txt](res/LICENSE-u_vga16.txt).
