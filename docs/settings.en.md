# Settings and icons

[← Home](../README.en.md) &nbsp;·&nbsp; [Русский](settings.md) · **English**

The settings window opens with **F9**, with the “Settings” button on the shelf
or with “Settings…” in the menu of the icon by the clock. Inside it: arrows ↑↓
pick a row, ←→ change a value, Enter presses, Esc closes. The mouse works too.

## What the settings offer

| Section | What is in it |
|---|---|
| **Appearance** | the language (English or Russian), the shelf view (main, “Classic”, DOS), icon size, game pictures (sharp covers or Steam icons), games from Epic, GOG, Ubisoft and Riot, the icons of “Classic”, the “Computer” panel, what the “See all” button opens |
| **Opening the shelf** | the hotkey, the screen corner, how long to hold the mouse in the corner |
| **While gaming** | Polka stays quiet while a game is full screen; a button to Windows’ own “Do not disturb” setting |
| **Desktop** | whether to hide the desktop icons, bring back the icons removed from the shelf, open the Desktop folder |
| **Search** | the calculator, Windows settings in the search, your own search folders |
| **Updates** | whether to check automatically, “Check now” |
| **Shelf backup** | save the shelf to a file, load it from a file |
| **System** | whether to start with Windows, sort into groups again, sort alphabetically again, quit Polka |

The settings are kept in the registry, under `HKCU\Software\Polka`. Every user
of the computer has a section of their own there, so everyone has their own
shelf.

## Language

The first row of the settings is **“Язык · Language”**. It is labeled in both
languages at once, so that someone who does not understand the current
language can still find it.

| Value | What it means |
|---|---|
| **Same as Windows** | Russian Windows — Polka is in Russian, any other — in English |
| **Русский** | always in Russian |
| **English** | always in English |

The language changes at once, Polka does not need restarting. On the first
start it is “Same as Windows”. If you had Polka before it learned English, it
stays Russian until you choose something else yourself.

Everything of Polka’s own is written in Polka’s language. The windows of
Windows itself — “Open file”, the “Yes” and “No” buttons in questions — stay in
the language of Windows.

## The shelf backup

**“Save the shelf to a file…”** makes an ordinary text file, `*.polka` — it can
be opened in Notepad. It holds the same things Polka keeps in the registry: the
settings, who is in which group, your own order, your own files and folders,
the removed icons, your search folders and “Recent”. The programs and games
themselves are not in the file — only the paths to them.

Paths inside your user folder are written as `%USERPROFILE%\…`, so the file
fits even if your user name is different on the new Windows.

**“Load the shelf from a file…”** replaces the current groups, order and added
icons with the ones in the file. Polka first asks whether you really want to
replace them.

Keep the file somewhere that survives reinstalling Windows: another drive, a
USB stick or the cloud.

What is not taken from the file — see the note [“Security”](../SECURITY.en.md).

## Where the icons come from

1. **The desktop** — yours and the shared one (`C:\Users\Public\Desktop`).
2. **Your own files and folders** — what you dragged onto the shelf with the
   mouse, added with “Add a file…” or put there from the search
   (Ctrl+1 / 2 / 3).
3. **Steam games.** Polka finds Steam through the registry, reads the list of
   its libraries and the records about installed games. Game pictures are
   taken from Steam’s own folder. Service entries (Proton, Steamworks
   Redistributables, SteamVR) are not shown.
4. **Games from other launchers:**
   - **Epic Games** — from the launcher’s records about installed games.
     Add-ons, the Unreal engine and unfinished downloads are not shown;
   - **GOG** — from the registry (works both with GOG Galaxy and without it);
   - **Ubisoft Connect** — from the registry;
   - **Riot** (VALORANT, League of Legends) — from the shortcuts in the Start
     menu.
5. **“New”** — what appeared in Downloads during the last week.

Polka only reads other programs’ records and changes nothing in them. If a
game’s shortcut already lies on the desktop or on the shelf, a second icon does
not appear.

Games from launchers that are not on the list (EA, Battle.net, Xbox) are added
by hand: drag the shortcut onto the shelf, or find the game with the search and
press Ctrl+1.

**Groups.** At first Polka guesses the group itself: games go to “Games”; VS
Code, a terminal, Git, JetBrains, Ghidra go to “Code”; everything else goes to
“Other”. Guessed wrong — right-click the icon → “Move to “Code”” (or Ctrl+2),
and it will remember.

**Removing an icon.** Del removes the icon from the shelf, the file itself
stays where it is. To bring back everything removed: settings → “Bring back
removed icons”.

## Icons of “Classic” from your own file

In the “Classic” view folders, documents and shortcuts are drawn in the style
of Windows 95. These icons were made from scratch, which is why they can live
right in the project.

If you want the real ones — settings → “Classic view icons” and point to a
`shell32.dll` from Windows 95 or 98 (for example, from a virtual machine). The
file stays with you, it is not copied into the project. The `shell32.dll` of
Windows 10 and 11 has no such icons — Polka will say so.

## If something went wrong

**The desktop icons are gone, and so is the shelf.** Start `Polka.exe` and
choose “Quit Polka” in the menu of the icon by the clock. Or without Polka:
right-click the desktop → “View” → “Show desktop icons”.

**The hotkey does not work.** Most likely another program has already taken
that combination. Polka says so itself: a hint “The hotkey is taken” appears by
the clock, and on the shelf “taken” is written next to the name of the key.
Pick another combination in the settings.

**An icon ended up in the wrong group.** Right-click it → the right group. To
reset all the moves at once: settings → “Sort into groups again”.

**A game from a launcher did not appear.** Check that “Games from Epic, GOG,
Ubisoft and Riot” is switched on in the settings. If its shortcut was once
removed from the shelf with Del — press “Bring back removed icons”.

**Polka started speaking the wrong language.** Settings (F9) → the first row,
“Язык · Language”.

**Removing Polka completely.** “Quit Polka”, switch off starting with Windows
in the settings and delete the file `Polka.exe`. The settings stay in the
registry; to wipe them too — the command `reg delete HKCU\Software\Polka /f` in
the “Run” window (Win+R).
