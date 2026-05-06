# Provenance

Exact Sudoku is a standalone GTK2/Cairo implementation created for jailbroken Kindle devices.

Local upstream reference:

- `gnome-sudoku/`: GNOME Sudoku source tree used as project lineage/context.

The current Kindle implementation does not copy GNOME Sudoku UI code directly. It follows the Kindle game-port packaging conventions used in this workspace and includes GPL-family license texts because this project is intended to remain compatible with the GNOME Games lineage and the surrounding port collection.

Runtime libraries bundled in release zips remain under their own upstream licenses and are listed in `LICENSES/RUNTIME-LIBS.txt` inside the package.
