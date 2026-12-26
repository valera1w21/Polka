# Security

[← Home](README.en.md) &nbsp;·&nbsp; [Русский](SECURITY.md) · **English**

The code is open — on purpose. Polka’s security does not rest on the code being
hidden; it rests on the fact that nothing can be forged without the secret key.

## What is protected

### Updates

- **Signature.** Every release is signed with a key (ECDSA P-256). Polka holds
  only the public key: it can check a signature but cannot make one. The
  signature covers both the file and the version number, so an old signed file
  cannot be passed off as a new version. Polka does not install a file that is
  unsigned, someone else’s or damaged.
- **Download** — over https only, the size is limited, GitHub’s answer is parsed
  with length checks.
- **The build on GitHub.** One machine builds, another one signs, and only the
  second has the key. Third-party actions are pinned to an exact commit,
  packages to a hash, the version number is validated.
- **The checks on GitHub** run without secrets and without the right to change
  anything in the repository: the signing key is not visible to them.
- **A release can be re-checked.** Building from the sources gives the same
  file that is published, byte for byte. How to repeat it —
  [in the note about the code](docs/code.en.md#verify-a-release).

### What is started, and from where

- **Windows libraries** (winhttp, bcrypt, dwmapi, msimg32, pdh) are loaded only
  from System32. A foreign DLL put next to `Polka.exe` will not be picked up.
- **Windows’ own windows** from the search (services, Device Manager, Control
  Panel, Registry Editor, Task Manager) are started by their full path in the
  Windows folder. A file with the same name lying somewhere else will not start
  instead of them.
- **The “See all” button.** Which program it opens is chosen only in the
  settings on this computer. That choice is not taken from a file with a saved
  shelf.
- **Other launchers.** The records of Epic, GOG, Ubisoft and Riot are only read.
  A game’s number is put into the launch address only if it consists of letters
  and digits.

### Other people’s files

- **Downloads (“New”).** Polka neither opens nor reads a file from the internet
  until you start it yourself. Under the icon is the real name with the
  extension (File Explorer hides the “.exe” in “invoice.pdf.exe”). The icon is
  the common one of the file type: a program cannot pretend to be a document.
  Invisible “direction-flipping” characters (U+202E and its relatives) are
  removed from names. Polka does not look inside shortcuts from Downloads.
- **Things found by the search.** Only programs show an icon of their own (it
  lies inside the program itself). Everything else gets the common icon of its
  file type.
- **Loading a shelf from a file.** A `*.polka` file could have been sent by
  anyone, so it is first parsed in full and only then changes anything. Only
  what is understood is taken: settings — by name and within their limits,
  groups — one of the three, paths — on local drives (`C:\…`). Network paths
  and everything unfamiliar are skipped. Nothing from the file is started or
  downloaded; a file that is “not ours” changes nothing.
- **Dragging.** Polka answers File Explorer only “link” or “copy” and never
  “move”. A file dropped onto the shelf will not vanish from its place.

### Network

- Polka goes to the internet only to GitHub: to learn whether a new version is
  out and to download it. It sends nothing about you or the computer.
- **Other computers on the network (`\\server\…`).** Accessing such an address
  hands that computer the Windows user name, so Polka does not knock there: it
  does not check where a network shortcut leads, skips network Steam libraries
  and network paths in launcher records, and takes the icons of downloaded and
  found files by file type.

  One exception: Polka shows the icons of your own desktop the same way File
  Explorer does. If you yourself put a shortcut on the desktop whose icon lies
  on the network, Windows will fetch that icon — as it would without Polka.

### The program itself

- **Rights.** An ordinary user, no administrator. Settings — only in
  `HKCU\Software\Polka`.
- **Other programs.** Polka does not inject itself into them, does not open
  their processes and installs no keyboard or mouse hooks. That is why it does
  not get in the way of anti-cheats.
- **Memory.** Strings are copied only with the size of the destination given.
  Windows protections are on: random placement in memory (ASLR) and a ban on
  running data as code (DEP). A stack check is built in: if a bug in the code
  damages the memory next to the stack, Polka closes at once.

## What Polka does not promise

- **`Polka.exe` has no paid publisher signature**, so Windows shows a warning on
  the first start. The signature described above is Polka’s own: it is what
  Polka checks its own updates with.
- **The very first Polka you download yourself**, and nobody checks it for you.
  Take it only from the [releases](https://github.com/valera1w21/Polka/releases)
  page of this repository.
- **Polka is not an antivirus.** If a harmful program is already running on the
  computer with your rights, Polka will not protect you from it.

## What to keep secret

This part is for the author. There are only two secrets: the file
`polka-update-key.pem` and the `POLKA_SIGN_KEY` secret on GitHub. If the key
leaks — make a new one (`tools\make_update_key.bat`) and release a version
with it.

## Found a hole

Do not put the details into public Issues — everyone can see them.

If the **Security** tab of the repository page has a **Report a vulnerability**
button — press it: only the author will see the message.

If there is no such button — open an Issue without details (“I found a security
problem, how can I reach you?”), and the author will answer where to write.
