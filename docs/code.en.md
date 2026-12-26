# How the code works

[← Home](../README.en.md) &nbsp;·&nbsp; [Русский](code.md) · **English**

Polka is written in C for Windows (Win32), with no third-party libraries: only
what Windows itself has. The whole program is one file, `Polka.exe`.

Comments in the code and commit messages are in Russian. The names of files,
functions and variables are in English, and so is this note.

## Building it yourself

1. Install Zig (it is the compiler; Visual Studio is not needed). In a
   terminal: `winget install -e --id zig.zig`. Or download the archive from
   [ziglang.org/download](https://ziglang.org/download/) and unpack it next to
   `build.bat`.
2. Double-click `build.bat`.
3. The finished program: `build\Polka.exe`.

If Polka is running — close it first (the icon by the clock → “Quit Polka”),
otherwise Windows will not let the file be replaced.

Your own build checks for updates too: when a newer version comes out on
GitHub, it will offer to replace itself with the ready-made one.

## Checks

```
bash tools/run_tests.sh
```

On Windows — in Git Bash, on Linux — through Wine. There are 326 checks now,
and a translation check (`tools/check_lang.py`) runs together with them. GitHub
runs all of this by itself on every change; the “tests” badge on the main page
shows whether they passed. What exactly is checked — in the note
[“What has been checked”](checks.en.md).

## The rules everything rests on

1. **The window thread does not read the disk and does not wait for the
   system.** All of that is done by background threads (`src/worker.c`), which
   send the window a finished result (`src/shelf_data.c`). A sleeping disk or
   slow Windows counters do not slow the shelf down. In the test build any
   message that takes longer than 50 ms to handle goes into a log — that is how
   freezes get caught by themselves.
2. **Every file does one thing.** The main window is split into parts with a
   shared state (`src/app.h` — the list of the parts is there too). Everything
   else is separate modules that know nothing about the main window. This is
   checked automatically: the checks are built with all the modules except the
   parts of the main window, and if a module reaches into the main window, the
   build of the checks breaks.
3. **Nothing foreign is trusted.** Files of Steam and other launchers, GitHub’s
   answer, a file with a saved shelf, the names of downloaded files — all of it
   is parsed with length checks, and only what is understood is taken. Strings
   are copied only by functions that are told the size of the destination.
4. **System things — by full path only.** Windows libraries are loaded from
   System32 (`src/sysdll.c`), Windows’ own windows are started from the Windows
   folder (`winsettings_launch`). A file with the same name lying nearby will
   not be picked up.
5. **Hands off other programs.** No injection, no keyboard or mouse hooks, no
   foreign processes, no administrator rights. That is why Polka does not get
   in the way of anti-cheats.
6. **Texts are in Russian in the code and in English in one table.** How that
   works — [below](#the-language-of-the-texts).

## The language of the texts

All the texts in the code are written in Russian and marked (`src/lang.h`):

```c
shelf_status(TR(L"Поиск: просто начни печатать…"));   /* translate and show */

static const wchar_t *const kSizeNames[] = {           /* a text in a table: only a mark here, */
    TR_LATER(L"Маленькие"), TR_LATER(L"Обычные"),      /* TR(kSizeNames[i]) translates it      */
};                                                     /* where it is shown                    */

StrStrIW(name, NO_TR(L"Глазок"));                      /* a Russian word that is never shown */
```

The English texts lie in pairs in `src/lang_en.h`: on the left the Russian text
exactly as it is in the code, on the right its translation. With Russian
selected, `TR` returns the text itself; with English, it finds its pair.

To add a text: write it in Russian inside `TR(…)`, add a pair to
`src/lang_en.h` and run the checks. `tools/check_lang.py` will not let through:

- a Russian string without a mark;
- a text without an English pair, or a pair that is no longer in the code;
- a translation whose inserts (`%s`, `%d`) are different or in a different
  order — with that the program would substitute the wrong thing or crash;
- a character that the font of the DOS view lacks (a “?” would be drawn there).

Whether a translation fits into its place the script cannot know — that is
looked at on the screen. The DOS view is the tightest: everything there stands
in character cells.

The names of Windows settings are translated differently: in
`src/winsettings.c` each one has two names side by side, Russian and English,
and it is searched by both at once.

## The code map

```
The main window (shared state — src/app.h):
src/main.c            start, the window, dispatching messages and timers, the screen corner, desktop icons
src/shelf.c           the shelf on the screen: show, hide, the view, columns and search rows
src/shelf_data.c      where the shelf gets what it shows: everything is read in the background
src/actions.c         what to do with an icon: open, show in folder, move, reorder, remove, add
src/menus.c           the menu by the clock and the right-click menus
src/input.c           keyboard, mouse, the flash after a click
src/drag.c            dragging: an icon to its place with the mouse, files from File Explorer onto the shelf
src/settings_page.c   the settings window: which rows to show and what each one does
src/app_update.c      when to check for updates and what to say

Separate modules:
src/lang.c            the language of the texts: Russian or English; TR() finds the translation
src/lang_en.h         all the English texts, in “Russian — English” pairs
src/prefs.c           all the settings in one place: registry name, default, options
src/settings.c        reading and writing the registry, “Recent”, autostart
src/worker.c          the background worker: the window asks — it does — the window gets the result
src/tray.c            the icon by the clock and the hints
src/after_game.c      “after the game”: while a game is full screen, hints and windows wait
src/hotkey.c          the hotkeys to choose from
src/glazok.c          find and open “Glazok” (the “See all” button)
src/search_dirs.c     your own folders for the file search
src/pick.c            the “pick a file”, “pick a folder” and “save as” windows
src/drop.c            accepting files dragged from File Explorer; a file is never “moved”
src/backup.c          the shelf to a file and back: what to save, how to check what is being loaded
src/filetext.c        a small file as a whole: read and write
src/model.c           what is shown: columns, selection, search, navigation (no drawing)
src/view.h            common to the views: what a view can do and where the mouse landed
src/theme_main.c      the main view
src/theme_classic.c   the “Classic” view
src/theme_dos.c       the DOS view: an 80x25 screen of character cells
src/vga_font.c        the VGA 8x16 bitmap font: characters are drawn dot by dot
src/draw.c            drawing helpers for the shelf
src/smooth.c          anti-aliased shapes (circles, rounded corners, check marks)
src/ui.c              common to the update and settings windows in the three views
src/settings_window.c the settings window (only draws the rows and says what was pressed)
src/update_window.c   the “Update available” window
src/items.c           icons: the desktop, your own files and folders, new files from Downloads, removed ones
src/order.c           your own order of icons in a group: remember, apply, forget
src/steam.c           the Steam library
src/games.c           games from other launchers: Epic Games, GOG, Ubisoft Connect, Riot
src/json.c            the simplest JSON reading (for Epic’s records)
src/picture.c         jpg/png pictures through Windows’ built-in decoder (WIC)
src/classify.c        guessing the group from the name and the path
src/trigger.c         the “hot corner” and checking whether a game is full screen
src/desktop.c         hide and show the desktop icons
src/search.c          search results: sections, order, selection (no drawing)
src/calc.c            the calculator
src/apps.c            all programs, as in the Start menu
src/filesearch.c      file search: its own folder walk and Windows Search, in a separate thread
src/winsettings.c     the table of Windows settings: names in two languages and the full path to each
src/sysstat.c         the load of the processor, memory and graphics card (for “Computer”)
src/fswatch.c         watches the desktop and Downloads: new things appear on an open shelf at once
src/text.c            small things for labels (removing “direction-flipping” characters from names)
src/fileicon.c        the icon of a file: the common one by type, its own — only for programs
src/sysdll.c          system libraries — from System32 only
src/update.c          updates: ask GitHub, download, check the signature, replace the file
src/version.h         the version number and the address of the repository

The rest:
build.bat             build Polka on Windows
tools/run_tests.sh    build and run the checks
tools/check_lang.py   the translation check: every text has an English pair
tools/build_release.sh  the release build (GitHub runs it)
tools/sign.py         signing a release (GitHub runs it)
tools/release.sh, tools/next_version.sh  a release from a computer and working out the version number
tools/make_update_key.bat  create the signing key
.github/workflows/    “Проверки” (the checks, on every change) and “Выпуск” (a release, by button or tag)
res/c95_*.ico         own icons in the style of Windows 95 (drawn by res/make_icons.py)
res/icons/            icons of Polka itself (drawn by make_app_icons.py); the program now uses “Night Retro”
res/vga16.psf         the VGA 8x16 font with Cyrillic, built into the program
res/update-key.txt    the public key for checking updates, built into the program
test/                 the checks (test_*.c) and helpers for checking on the screen
docs/                 the notes and pictures for the main page; the English ones are *.en.md and img/en/
```

## Verify a release

Polka is built and signed by GitHub — following the steps in
[`.github/workflows/release.yml`](../.github/workflows/release.yml). The build
is reproducible: the same code always gives the same file, byte for byte. So
there is no need to take it on trust that the `Polka.exe` in a release was
built from exactly this code — you can check it yourself.

On Linux (on Windows — in WSL):

```
git clone https://github.com/valera1w21/Polka
cd Polka
git checkout v1.3.6

python3 -m venv ~/polka-venv
. ~/polka-venv/bin/activate
pip install --require-hashes -r tools/requirements-build.txt

bash tools/build_release.sh 1.3.6
sha256sum build/Polka.exe
```

The version number in two places (`v1.3.6` and `1.3.6`) is the release you are
checking. Then download `Polka.exe` from the
[releases](https://github.com/valera1w21/Polka/releases) page and compute the
same thing:

```
sha256sum Polka.exe                      # Linux
certutil -hashfile Polka.exe SHA256      # Windows
```

The two long strings must match. For version 1.3.6 it is
`04c826100d1ece08d0f0083dbd9b566e75d2e51f6cc89d290fface739cca076e` — that was
checked on Linux; with a Windows build made by `build.bat` the string will not
match, because that build does not put the version number into the file.

The files `Polka.exe.sig` and `Polka.exe.sig2` next to the program in a release
are the author’s signature. Polka checks it itself before every update; how
exactly — in the note [“Security”](../SECURITY.en.md).
