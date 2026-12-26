# How to release versions

[← Home](README.en.md) &nbsp;·&nbsp; [Русский](UPDATE.md) · **English**

This note is for the author. Someone who simply uses Polka does not need it:
Polka itself will say when a new version is out.

The workflows on GitHub have Russian names: **Выпуск** means “Release”,
**Проверки** means “Checks”, and the field **Что нового** means “What’s new”.

## Releasing a version

**With a button on GitHub** (from a computer or a phone):

1. Open the repository → **Actions** → **Выпуск** on the left → **Run workflow**.
2. Choose what kind of release it is:
   - `patch` — fixes and small things: 1.3.4 → 1.3.5;
   - `minor` — new features: 1.3.4 → 1.4.0;
   - `major` — big changes: 1.3.4 → 2.0.0.
3. In the “Что нового” field write **briefly**, in a few words: this line
   becomes the title of the release. First in Russian, then two bars `||` and
   the same in English. For example:
   `Исправления после проверки || Fixes after a full check`.
4. Press **Run workflow**. In a couple of minutes the release appears in
   **Releases**.

GitHub works out the version number itself. It also builds, signs and
publishes; the Polkas people have will see the update by themselves.

**From a terminal** (Git Bash, in the project folder) — the same in one command:

```
bash tools/release.sh patch "What's new"
bash tools/release.sh minor "What's new"
```

### Before a release

- **Look at the checks.** On every change GitHub builds Polka and runs all the
  checks by itself (Actions → **Проверки**). A green tick on the last commit —
  good to release. A red cross — something is broken, better postpone the
  release. The release itself does not wait for the checks: they are two
  separate things.
- **Add to [“What’s new”](CHANGELOG.en.md)** (and to the Russian
  [«Что нового»](CHANGELOG.md)): a new section at the top, with the number of
  the coming version.

### After a release — if you want more detail

The text of a release can be edited: **Releases** → the pencil next to the
release. Polka shows this same text in the “Update available” window, exactly
as it is, without any formatting. So write plain lines, without asterisks and
hashes, and no more than five short lines per language — more will not fit in
the window:

```
— Убрал игру — значит убрал
— Enter открывает найденную настройку
— Поиск ничего не показывает дважды
||
— A removed game stays removed
— Enter opens the setting that was found
— Search shows nothing twice
```

### “What’s new” in two languages

Everything before the two bars `||` Polka shows to those who have it in
Russian; everything after them — to those who have it in English. The bars can
stand inside one line (`Русский текст || English text`) or on a line of their
own between two lists.

Without the bars everybody sees the text as it is. If only one half is
written, everybody sees that half: someone else’s language is better than an
empty window. Polkas older than 1.4.0 know nothing about the bars and show both
halves one after the other.

## How Polka tells about an update

Once per version: the “what’s new” window appears on top of everything but
does not take the keyboard (you were typing — you keep typing). If a game is
full screen at that moment, the window shows up after the game. Closed it with
“Later” — it does not nag any more: you can update from the menu by the clock
or in the settings. “Skip” — this version is not shown anywhere again, until
the next one.

## The signing key

- **Secret:** the file `%USERPROFILE%\polka-update-key.pem` and the
  `POLKA_SIGN_KEY` secret on GitHub. Keep a copy on a USB stick. It must never
  get into the repository.
- **Public:** `res/update-key.txt`, built into Polka.
- **A new key:** `tools\make_update_key.bat`. After that, old Polkas will not
  accept the update — the new version will have to be downloaded by hand once.
