# DOS/CX-11

**An operating system written from scratch by Albrecht Richter (Connexion), 2026.**

DOS/CX-11 boots by itself: its own boot sector loads its own kernel, with no Windows or Linux underneath.
It shows a DOS-style prompt where you type commands:

```
C:> ] get-time
Sunday, 13 December 2026  17:57:27
C:> ] set-color orange
Text color is now orange.
```

## Try it (Windows)

1. Install [QEMU](https://www.qemu.org/download/#windows), a free program that pretends to be a computer, so DOS/CX-11 can't touch your files.
2. Download the newest zip from **Releases** and unzip it.
3. Double-click `doscx.exe`. If the keys act weird, use `doscx-window.exe` instead.

## Commands in 0.3

| Command | Short | What it does |
|---|---|---|
| `help` | | show all commands; `help <command>` explains one |
| `get-items` | `dir` | list the files and folders here |
| `set-loc` | `cd` | go into a folder: `cd docs`, `cd ..`, `cd C:>` |
| `new-folder` | `md` | make a folder |
| `get-content` | `type` | show a text file |
| `remove-item` | `del` | delete a file or an empty folder |
| `copy-item` | `copy` | copy a file (into a folder too) |
| `rename-item` | `ren` | rename a file or folder |
| `run:write.com` | | the text editor: `:save name`, `:show`, `:undo`, `:exit` |
| `clear-screen` | `cls` | clear the screen |
| `get-ver` | `ver` | DOS/CX-11 version |
| `get-mem` | `mem` | memory (RAM) |
| `get-time` | `time` | date and time |
| `get-drive` | | space on drive C: (`get-drive -s` adds a bar) |
| `get-cpu` | `cpu` | the processor |
| `get-calc` | `calc` | calculator: `calc 5*12+3` |
| `get-history` | `history` | the commands you typed |
| `write-text` | `echo` | print text |
| `set-color` | `color` | change the text color |
| `restart-cx` | | restart |
| `stop-cx` | | shut down |

**Save what a command prints:** `get-time => time.txt`

**Files are kept on drive C:** (the `doscx11.img` file), so they are still there after a restart.
Paths use `>`: `C:>docs>about.txt`. Tab finishes command names and file names.

## The DOS/CX-11 way

- Folders are separated with `>`: `C:>Users>Albrecht`
- The prompt ends with `]`
- `=>` saves output into a file, `<=` reads from a file
- Programs run with `run:`, like `run:clock.com`
- `.com` programs (up to 64 MB) and `.repos` packages (with `commands.com` inside)
- `.do` scripts, and `startup.do` runs at boot

## Roadmap

- **0.2** `get-drive`, `get-cpu`, `calc`, Tab, history, "did you mean?" (done)
- **0.3** files, folders, `write.com` and `=>` (done)
- **0.4** `.com` programs, `clock.com`, `.do` scripts
- **0.5** `.repos` packages and updates

## Build it yourself (Linux)

Needs `nasm`, `gcc` (with 32-bit support) and `binutils`:

```
./build.sh
qemu-system-i386 -drive file=out/doscx11.img,format=raw -rtc base=localtime
```

## Make your own distro

DOS/CX-11 is open source under the **GNU GPL v3** (see `LICENSE`). You can make your own distro!
Your distro must stay open source too, and it needs **its own name**: say "based on DOS/CX-11".
Only the official version by Albrecht Richter is called DOS/CX-11.
