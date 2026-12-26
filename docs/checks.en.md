# What has been checked

[← Home](../README.en.md) &nbsp;·&nbsp; [Русский](checks.md) · **English**

There are two kinds of checks. **Automatic** ones GitHub runs by itself on every
change of the code — the “tests” badge on the main page shows whether they
passed. **A walk on the screen** is done by hand before a release: every key,
every menu, every row of the settings.

To be honest about the main limitation: both kinds run in Wine. That is a
program that imitates Windows on Linux — not real Windows. What cannot be
checked because of that is listed [at the end](#what-wine-cannot-check).

## Automatic checks — 326

To run them yourself: `bash tools/run_tests.sh` (on Windows — in Git Bash).

| Suite | How many | What it checks |
|---|---:|---|
| `test_search` | 46 | search: the calculator, the sections and their order, arrows and Tab, what is selected right away, nothing found is repeated, Windows’ own windows start by full path, the folder walk stays inside its memory |
| `test_backup` | 47 | the shelf to a file and back: saved — wiped — loaded — everything is back; paths carry over to another user name; from a foreign file no network paths, wrong numbers, unknown sections or a program for the “See all” button are taken |
| `test_games` | 44 | games from launchers: reading Epic’s records, “is it the same game”, a removed game does not come back from another source |
| `test_lang` | 42 | the language: a text finds its translation and stays Russian if it has no pair; the inserts are the same in both texts; Russian Windows — Russian, any other — English; a Windows setting is found by its name in either language; “what’s new” in two languages is split in half |
| `test_model` | 38 | what is shown on the shelf: search (in Russian too), arrows, Tab, scrolling; reading Steam’s files, very long game names |
| `test_logic` | 25 | guessing the group from the name, and the “hot corner” |
| `test_worker` | 23 | the background worker: the window does not wait, requests do not pile up, results arrive in order |
| `test_order` | 20 | your own icon order: move, remember, new things go to the end |
| `test_drop` | 14 | accepting files dragged with the mouse: the answer is only “link” or “copy”, never “move” |
| `test_update` | 11 | updates: versions are compared as numbers (1.10 is newer than 1.9), GitHub’s answer, the signature — the real file is accepted, one changed by a single bit is not |
| `test_vga` | 9 | the font of the DOS view: letters and Cyrillic are in place, the frames join up |
| `test_tray` | 7 | “do not disturb”: while a game is full screen, the hints wait |

The same 326 checks were run once more in a special build with “guards” that
stop the program on an out-of-bounds array access and on integer overflow. Not
a single guard went off.

**The translation check** (`tools/check_lang.py`) runs together with the
checks. It reads the code and the table of English texts and does not let
through: a Russian string without a mark; a text without an English pair, or a
pair that is no longer in the code; a translation whose inserts (a file name, a
number) are different or stand in a different order; a character that the font
of the DOS view lacks. There are 263 texts now, and each has a pair.

## Before 1.3.7: the English language

- A build with the extended set of compiler warnings — no remarks; cppcheck on
  the changed files — none either.
- **On the screen, in English**, in the build with “guards”, everything that
  has text was walked:
  - the shelf in the three views, the tabs, an empty “Recent”;
  - the search: every section, the calculator and its answer in the status line;
  - the menus of an icon, of an empty place, of a search row and of the icon by
    the clock (including the “update available” item);
  - the status line after moving an icon, after Del and during dragging;
  - the F1 help and a question with “Yes” and “No” buttons;
  - the “hotkey is taken” text in each of the three views and in the settings;
  - the settings window in the three views: every section, to the end of the
    list;
  - the shelf backup: save to a file and load back, with the question and the
    summary;
  - the update window in the three views: “update available” and “update
    failed”; “downloading” — in the main view.

  In the DOS view it was checked with clicks that the words of the top line
  (“View”, “Settings”) can be pressed in English too.
- **The language changes on the fly:** with the shelf and the settings open,
  everything is rewritten at once — and back to Russian too. Eleven switches
  in a row, in all three views and with the search open: the window never
  paused for longer than 50 ms.
- **First start.** Wine was started as a Russian, a Hebrew and an English
  Windows: in the first case Polka opened in Russian, in the other two — in
  English. A Polka with settings from an earlier version stayed Russian.
- **Russian was not harmed:** the shelf in the three views, the search and the
  settings were walked again in Russian. The pictures for the English page
  were taken on the same set of icons as the Russian ones.

## The full check before 1.3.5

### The code

- A build with the extended set of compiler warnings — without a single remark.
- Two code analyzers (cppcheck and clang-tidy) found no real errors.
- The code has no function that copies a string without knowing the size of
  the destination.
- The code was read by eye with the question “what if something foreign comes
  in”: files of Steam and the launchers, GitHub’s answer, a file with a shelf,
  the names of downloaded files, shortcuts. What turned up and was fixed is in
  the note [“What’s new”](../CHANGELOG.en.md), section 1.3.5.

### On the screen

In the build with “guards”. The main view was walked in full, “Classic” and
DOS — in what makes them different. Nothing crashed.

- **First start:** the greeting is shown once.
- **The shelf:** groups by click and by Tab; arrows, Home, End, PgUp, PgDn, the
  wheel; launching by Enter and by click; “Recent”; the menus of an icon and of
  an empty place; adding a file; Del with a confirmation; every key from F1 to
  F10; Ctrl+1/2/3; your own order with the mouse and with Ctrl+arrows; the
  “View” and “Settings” buttons; “See all”.
- **The search:** every section, Tab between them, Enter, the calculator (the
  answer lands in the clipboard), Esc, Backspace, F3.
- **The settings:** every row was pressed, with the mouse or from the keyboard.
  It was checked that a setting really changes something: it is written to the
  registry and visible on the shelf.
- **The shelf backup:** saved to a file → wiped everything → loaded →
  everything came back.
- **Dragging from another window:** the shelf slid out from the screen corner,
  the icon landed in the group, the file itself stayed where it was.
- **A full-screen window (like a game’s):** the screen corner switches off, the
  key works; when the window is closed, the corner works again.
- **The icon by the clock:** left and right click, every menu item. A second
  copy of Polka does not start but shows the first one. On exit the desktop
  icons come back.
- **Memory:** 24 rounds of “opened — searched — closed”. Memory grew once, at
  the very start, and then stayed where it was.

### An update — for real

A trial build numbered 1.3.3 went to the real GitHub, found 1.3.4 there,
downloaded it, checked the signature, replaced itself and restarted as 1.3.4.
The downloaded file matched the published one byte for byte. Asked “is there an
update”, version 1.3.4 answered: “You have the latest version”.

### Release 1.3.4

- Both signatures were checked by a separate program (openssl), without Polka.
  Put in another version number or change one bit of the file — and the
  signature does not match.
- Building from the sources gives the same file that is published, byte for
  byte. How to repeat it — in the note
  [“How the code works”](code.en.md#verify-a-release).

Releases 1.3.5, 1.3.6 and 1.3.7 were checked the same way: the signatures
match, and a build from the sources is the same as the published file, byte
for byte.

## What Wine cannot check

This can only be seen on real Windows:

- the real libraries of Steam, Epic, GOG, Ubisoft and Riot (checked on records
  made after their pattern);
- the “Programs” search section and Windows Search — Wine has neither a Start
  menu nor its search;
- dragging from the real File Explorer;
- the “Properties” window from an icon’s menu — in Wine it does not open at all;
- the graphics card load in the “Computer” panel;
- several monitors (Wine has one screen);
- which language Polka picks by itself on real Windows: in Wine it comes from
  the Linux settings, not from Windows’ “display language”;
- how the English texts look in the real Windows fonts (the fonts in Wine are
  different);
- how Windows greets a downloaded file (the SmartScreen window);
- games with an anti-cheat.

On real Windows Polka is checked by the author — on his own computer.
