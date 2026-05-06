# Exact Sudoku

Exact Sudoku is an unofficial Sudoku game for jailbroken Kindle devices.

It is a standalone GTK2/Cairo app packaged in the same style as the other Kindle game ports in this workspace. It is designed for e-ink: high contrast, large touch targets, and a simple KUAL launch flow.

## Features

- 9x9 Sudoku board with large touch input.
- Easy, Medium, and Hard generated puzzles.
- Number-entry row, Clear, Hint, Check, Undo, Save, Load, and Quit.
- Save file stored inside `/mnt/us/extensions/exact-sudoku`.
- KUAL extension package with bundled ARM GTK2/Cairo runtime libraries.
- Optional Kindle topbar launch mode via `EXACT_SHOW_TOPBAR=1`.

## Build

```sh
cd exact-sudoku
./docker_rebuild.sh
```

The release zip is written to:

```text
release/exact-sudoku-extension.zip
```

## Install

Unzip `exact-sudoku-extension.zip` at the Kindle USB storage root. It should create:

```text
/mnt/us/extensions/exact-sudoku
/mnt/us/documents/shortcut_exact_sudoku.sh
```

Launch via KUAL:

```text
KUAL -> Exact Sudoku -> Launch
```

## Notes

This is not an official GNOME project or official GnomeGames4Kindle release. See `docs/PROVENANCE.md` for lineage and licensing notes.
