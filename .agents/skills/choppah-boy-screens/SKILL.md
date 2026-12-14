# CHOPPAH BOY screen contribution skill

Use this workflow whenever adding, renaming, or materially changing a user-facing CHOPPAH BOY screen.

## Source of truth

- Register each top-level screen exactly once in `r36/native_main.c` in the `boy_screens` registry.
- Give it a stable, lowercase, filename-safe slug and a user-facing title.
- Keep screen navigation and activation synchronized with the registry. Do not add a second hardcoded screenshot list.
- Screen rendering must use the real native SDL2 renderer and production drawing path. Never substitute mockups or a separate simulator.

## Screenshot requirements

- The native `--capture-screenshots` mode must enumerate the registry; do not manually append one-off capture calls.
- Give every screen deterministic fixture state so CI output is stable and representative.
- Capture at least one useful populated state per registered screen. Add further state captures only when they communicate a materially different UI state.
- The capture manifest and PNG output must contain every registry entry. CI must fail if any registered screen is missing or cannot be captured.

## Documentation and validation

- The Native BOY workflow converts captures to optimized PNGs and regenerates the README gallery between `BOY_SCREEN_GALLERY_START/END` markers.
- Do not hand-edit the generated gallery.
- Run the native build, smoke tests, screenshot capture, and PortMaster build before merging.
- When adding a screen, update its navigation/controls documentation and ensure its title and stable slug are clear.
