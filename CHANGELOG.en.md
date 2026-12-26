# What’s new

[← Home](README.en.md) &nbsp;·&nbsp; [Русский](CHANGELOG.md) · **English**

Every version of Polka, newest first. If Polka is already installed there is
nothing to download: it will offer the update itself. To start from scratch —
[download Polka.exe](https://github.com/valera1w21/Polka/releases/latest/download/Polka.exe).

Polka spoke only Russian before 1.3.7. Buttons and menu items of older versions
are called here the way they are called in English now.

## 1.3.7 — Polka in English

*December 26, 2026*

- **English language.** Everything Polka says now exists in English too: the
  shelf in all three views, the search, the menus, the settings, the update
  window, the hints by the clock. The language is the first row of the
  settings, “Язык · Language”: “Same as Windows”, “Русский” or “English”. It
  changes at once, nothing needs restarting.
- **If Polka is already installed, the language will not change by itself** — it
  stays Russian. A new Polka takes the language of Windows on its first start:
  Russian Windows — Russian, any other — English.
- **Windows settings in the search are found in both languages.** “Sound” and
  “звук” find the same thing, whichever language Polka itself is in.
- **“What’s new” in your own language.** A release description can be written
  in two languages, and the update window shows the right half. How to write
  it — in the note [“How to release versions”](UPDATE.en.md).
- **The GitHub page in English:** the main page and all the notes. The language
  switch is at the very top of every page.
- In the settings, a long note to the right of a button is no longer cut off
  when the button label itself is short. In the DOS view the note next to
  “Also search in…” now fits completely.

There are now 326 checks (there were 284), plus a translation check: every text
has an English pair, inserts such as a file name stand in their places in it,
and every letter and sign exists in the font of the DOS view. Details — in the
note [“What has been checked”](docs/checks.en.md).

## 1.3.6 — the same 1.3.5

*December 26, 2026*

The program is the same as in 1.3.5, only the version number changed: the
release was made again to fix its description.

## 1.3.5 — fixes after a full check

*December 26, 2026*

No new buttons. The whole program was walked from start to finish: every key,
every menu item and every row of the settings. What turned up has been fixed.

**More convenient**

- **A removed game stays removed.** If a game had both a shortcut on the desktop
  and a record in the library of Steam or another launcher, then after Del a
  second icon appeared at once in place of the removed one. Now the game is
  removed as a whole. To bring it back: settings → “Bring back removed icons”.
- **Enter opens what was found.** Type “sound” or “services”, press Enter — the
  Windows setting that was found opens. Before, a File Explorer search opened
  in that case.
- **Nothing is repeated in the search.** An icon from the shelf is no longer
  shown a second time in the “Files and folders” section.
- **A program found by the search starts “in its own folder”** — the same as by
  a double click in File Explorer. Before, a game started this way could fail
  to find its files.
- After picking a file or a folder from the settings window, the keyboard comes
  back to that window instead of getting lost.
- In the settings of the DOS view the note “Task Manager” is no longer cut off.

**More reliable**

- **Windows’ own windows** (services, Device Manager, Control Panel, Registry
  Editor, Task Manager) are started by their full path in the Windows folder.
  Before, Windows looked them up by a short name and could open someone else’s
  file with the same name if it happened to lie, say, in Downloads.
- **A file with a saved shelf** can no longer replace the program that the
  “See all” button opens.
- **File search:** a write past the end of its memory has been fixed. It could
  happen on network and “cloud” drives when a great many files were found.
- **A very long Steam game name** no longer breaks the label of the icon.
- **Icons in the search:** only programs show an icon of their own. Everything
  else gets the common icon of its file type: the “own” icon of a shortcut or
  a folder may be fetched from another computer on the network, and Polka has
  no business going there.
- **Shortcuts that lead to the network:** Polka no longer checks by itself what
  is at the other end — a folder or a file.
- A stack check is built into the program: if a bug in the code damages the
  memory next to the stack, Polka closes at once instead of carrying on as if
  nothing had happened.

There are now 284 checks (there were 258). Details — in the note
[“What has been checked”](docs/checks.en.md).

## 1.3.4 — drag onto the shelf, your own order, a shelf backup

*December 26, 2026*

- **Drag onto the shelf with the mouse.** A file or a folder from File Explorer
  can be dropped straight onto the shelf — it stays there as an icon, the file
  itself is not moved anywhere. Is the shelf closed? Drag the file to the “hot”
  screen corner — the shelf slides out.
- **Your own icon order.** Drag an icon to another place in its group, and the
  order is remembered. From the keyboard — Ctrl+arrows. Back to the alphabet:
  settings → “Sort alphabetically again”.
- **The shelf to a file and back.** Settings → “Shelf backup”: the groups, the
  order, the icons you added and the settings are saved to one text file. After
  reinstalling Windows — “Load the shelf from a file…”, and everything is as it
  was.
- **Games from more than Steam.** Polka finds installed games from Epic Games,
  GOG, Ubisoft Connect and Riot by itself. This can be switched off in the
  settings.
- **The shelf does not freeze.** Everything that reads the disk or waits for the
  system is done in the background. Before, the window could freeze for a
  second on the first letter typed.
- **Nothing starts by accident.** A click made while the picture on the screen
  was still the old one does not count.
- A program started from the shelf starts “in its own folder”.
- An icon from “New” now really moves to a group on Ctrl+1 / 2 / 3.
- On every change of the code GitHub builds Polka and runs all the checks by
  itself.

## 1.3.3 — “Computer”, “New”, “Do not disturb”

*December 22, 2026*

- **“New”** — what appeared in Downloads during the last week, at once, without
  searching.
- **“Computer”** — the load of the processor, the memory and the graphics card.
  “See all” opens “Glazok” or Task Manager.
- **“Do not disturb” while gaming** — while a game is full screen, Polka shows
  no hints by the clock.
- **Settings by sections** — every section has a card of its own.
- **An update is announced once.** The “what’s new” window appears by itself,
  but once per version, does not take the keyboard away and does not show up
  during a game.
- **Downloads are handled with care:** real names with the extension, common
  icons by file type.
- A new version is released with one button on GitHub, from a phone too.

## 1.3.2 — a new icon

*December 22, 2026*

- A new program icon — “Night Retro”: a shelf of books under the moon.
- “Bring back removed icons” shows how many are removed and how many came back.
- The screen corner delay is named clearly: how many seconds to hold the mouse.

## 1.3.1 — the settings window and sharp pictures

*December 22, 2026*

- **The settings window** in the same view as the shelf (main, “Classic”, DOS).
- **Sharp game pictures** and icons on screens with a large scale.
- A short flash on a click and on Enter — you can see the press was taken.
- Smooth edges of circles and rounded corners.
- **Update protection strengthened:** the signature covers the version number
  too — an old file cannot be passed off as a new one. System libraries are
  taken only from the Windows folder.

## 1.3.0 — the update window in the style of the shelf

*December 22, 2026*

- The “Update available” window looks like the shelf itself and changes
  together with its view.
- A “Settings” button on the shelf itself.

## 1.2.1 — updates from GitHub

*December 22, 2026*

- Every 6 hours Polka checks whether a new version is out and installs it in
  one click. Every release is signed.

## 1.2 — search like in the Start menu

*December 21, 2026*

- **Search by sections:** “On the shelf”, “Programs”, “Files and folders”,
  “Windows settings” and a calculator.
- The file search looks in Downloads, on the desktop, in Documents and in the
  folders you added yourself. It works even if Windows Search is switched off.

## 1.1 — three views and Steam games

- **Three views:** main, “Classic” and DOS.
- **Games from the Steam library** appear by themselves, without shortcuts on
  the desktop.
- **Your own files and folders** in any group.
- Full keyboard control, “Recent”, a choice of hotkey.
- Own icons in the style of Windows 95 for the “Classic” view.
