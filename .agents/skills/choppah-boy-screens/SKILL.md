# CHOPPAH BOY screen contribution skill

Use this workflow whenever adding, renaming, or materially changing a user-facing CHOPPAH BOY screen.

The interface is Kim Schultz's design. Keep its layout, colours, type and wording unless a change to the design is what was
asked for; new screens follow the ones there are (`r36/view.c`, `r36/menu.c`, `r36/editor.c`).

## Source of truth

- Register each screen exactly once in `r36/tools/screens.txt`: a stable, lowercase, filename-safe name, a title, and the
  buttons that get there. There is no second screenshot list.
- Pictures come from the real program (`r36/tools/shots.py`), never from mockups or a separate simulator.

## Screenshot requirements

- Each entry starts from an empty data folder, so the pictures are stable and representative.
- Show at least one useful, populated state of a screen. Add another only when it looks materially different.
- CI fails if a listed screen can't be photographed.
- Look at 720x720, 640x480, 1280x720, 480x320 and 240x240 (`shots.py --res`) before merging.

## Documentation and validation

- The Native BOY workflow takes the pictures and regenerates the README gallery between the
  `BOY_SCREEN_GALLERY_START/END` markers (`r36/tools/gallery.py`). Do not hand-edit it.
- Run `make host test`, the screenshots and the PortMaster build before merging.
- When a screen's controls change, update `r36/README.md` and `r36/port/choppah/CONTROLS.md`.
