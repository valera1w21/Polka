# Keys, mouse and search

[← Home](../README.en.md) &nbsp;·&nbsp; [Русский](keys.md) · **English**

## Opening and closing the shelf

| To do this | Do that |
|---|---|
| Open | **Alt+`** (the key under Esc) |
| Open with the mouse | hold the mouse in a screen corner (top left by default) |
| Open from the tray | click the Polka icon by the clock |
| Hide | Esc, F10, Alt+F4 or a click outside the shelf |

The key combination and the screen corner are changed in the settings (F9),
section “Opening the shelf”. If the combination is taken by another program,
Polka says so — pick another one. While a game is full screen, the screen
corner switches off by itself, and the key keeps working.

## Keys on the shelf

| Key | What it does |
|---|---|
| Arrows | pick an icon (in “Classic” and DOS — between the columns too) |
| Tab / Shift+Tab | next / previous group |
| Home / End | first / last icon |
| PgUp / PgDn | a page up / down |
| Enter | launch |
| typing letters | search; Backspace deletes a letter |
| Esc | clear the search, and if it is empty — hide the shelf |
| Del | remove the icon from the shelf (the file itself is not deleted) |
| Ctrl+1 / 2 / 3 | move the icon to “Games” / “Code” / “Other” |
| Ctrl+arrows | move the icon among its neighbors — your own order |

| Key | What it does | Key | What it does |
|---|---|---|---|
| F1 | help on the keys | F6 | show in folder |
| F2 | change the view | F7 | add a file to the group |
| F3 | clear the search | F8 | remove from the shelf |
| F4 | move to the next group | F9 | settings |
| F5 | launch | F10 | hide the shelf |

## Mouse

- **A click** launches. In the DOS view it is like Norton Commander: a click
  selects, a double click launches, and the bottom line with the numbers 1–10
  can be clicked.
- **Right-click an icon** — a menu: open, move to a group, show in folder,
  properties, remove from the shelf.
- **Right-click an empty place** — add a file or a folder to this group.
- **The wheel** scrolls the group.

### Dragging

- **An icon to another place** in its group — that is how your own order is
  set. While you drag, a bar (in DOS — an arrow ▶) shows where it will land,
  and the line at the bottom says what happens if you let go.
- **An icon onto another group**: in the main view — onto its name on the
  left, in “Classic” and DOS — into its column.
- **A file or a folder from File Explorer — onto the shelf.** It stays there as
  an icon, the file itself is not moved anywhere. Dropped on a group — it goes
  into that group; dropped past the groups — Polka picks the group itself. Is
  the shelf closed? Drag the file to the “hot” screen corner and the shelf
  slides out. Or press Alt+` without letting go of the mouse.
- **Esc** in the middle of dragging — cancel, nothing changes.

Anything new that appears on the shelf later goes to the end of its group.
Back to the alphabet: settings → “Sort alphabetically again”.

## Search

Start typing — the shelf turns into a list by sections:

| Section | What it searches |
|---|---|
| **Calculator** | `12*(3+4)`, `2^10`, `15%7` — Enter copies the answer |
| **On the shelf** | your icons and games |
| **Programs** | all programs, as in the Start menu, and apps from the Microsoft Store |
| **Files and folders** | Downloads, the desktop, Documents and the folders you added yourself; then — Windows Search. The last row is “Search … everywhere — in File Explorer” |
| **Windows settings** | sound, display, Bluetooth, Wi‑Fi, updates, services, Device Manager, Control Panel… |

The “Windows settings” section always looks different from the others: it
cannot be confused with your files and games. Settings are found by their name
in both languages: “sound” and “звук” find the same thing, whichever language
Polka is in.

| Key in the search | What it does |
|---|---|
| ↑ ↓ | pick a row |
| Enter | open |
| Tab / Shift+Tab | next / previous section |
| Ctrl+1 / 2 / 3 | put what was found on the shelf, into a group |
| F6 | show in folder |
| Esc | clear the search |

Right-click a row — the same in a menu.

The first real hit is selected right away, so usually it is enough to type a
couple of letters and press Enter. For example: “sou” → Enter — the sound
settings open.

**Your own search folders** (for example, drive D: or a folder with mods):
settings (F9) → “Search” → “Also search in…”. A folder can be removed there too.

What Polka skips while searching: hidden and system folders, `node_modules`,
`.git`, `AppData` and the Recycle Bin — thousands of files nobody looks for.

The file search runs in the background and does not slow the shelf down: your
own folders are scanned for no longer than 2.5 seconds. If Windows Search is
switched off, Downloads and your own folders are still searched, and the
section header says “no Windows index”.
