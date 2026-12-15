# CHOPPAH BOY source architecture audit and refactoring plan

Date: 2026-12-15
Audited baseline: `main` at `47262f484c66a211197e9d7dc728d70775c22a6e`

## Executive summary

The native application was functionally well covered by CI, but its application layer was concentrated in `r36/native_main.c` (51,837 bytes, 844 lines). It contained the renderer, screen implementations, sample discovery and WAV conversion, audio callback, recording, session persistence, FX controls, MIDI parsing/transport, sequencer editing, input mapping and process lifecycle.

This is a source-organization and ownership problem, not evidence that the CHOPPAH SDK boundary is broken. The SDK is already consumed through caller-owned playback and FX contexts, and the existing build/audit pipeline explicitly excludes legacy singleton APIs and FM-1/simulator dependencies.

## Audit findings

| Area | Baseline finding | Risk |
|---|---|---|
| Application composition | `main()`, SDL initialization, event loop and shutdown share one file with every subsystem | High coupling; hard to review changes |
| UI | Bitmap font, drawing primitives, four screens, screen registry and screenshot capture are inline | UI changes can accidentally affect audio/input code |
| Sample browser | Directory traversal, sorting, WAV decoding/conversion and engine handoff are inline | File I/O and sample lifecycle are hard to isolate |
| Audio | Real-time callback and SDK rendering are inline beside UI code | Audio-thread constraints are not visually obvious |
| Recording | Lock-free ring, WAV writer, recorder lifecycle and smoke test share the main file | Threading/lifecycle changes are easy to mix with unrelated work |
| Persistence | Binary session serialization and validation are mixed with recorder helpers | State format changes are harder to review |
| MIDI | Raw MIDI parsing, clock estimation, transport and device discovery are inline | Protocol and platform I/O are coupled |
| Controls | FX, slice and sequencer mutations are mixed with event dispatch | UI input handling and engine state changes are hard to reason about |
| Build | Native targets only list `native_main.c` as the app source dependency | Changes to extracted implementation files would not reliably rebuild locally |
| Static audit | SDK boundary scanner covered C and header files, but not C implementation fragments | Future source partitioning could create an audit blind spot |

## Refactoring decisions

1. Keep `main()` as the application composition root: SDL setup, top-level event loop, test modes, lifecycle and teardown.
2. Partition implementation by domain: sample browser, audio callback, UI rendering/screens, FX setup, session/recording, FX/input actions, MIDI, sequencer and keyboard input.
3. Preserve the existing static/private symbol model in this first structural refactor. The implementation fragments are included into the single native translation unit, so there is no new ABI, linker surface, duplicated state, cross-module ownership protocol or runtime overhead.
4. Keep all rendering on the production SDL2 renderer. The existing screen registry remains the single source for navigation and automated screenshots.
5. Make the extracted fragments explicit Makefile prerequisites and include them in the SDK/FM-1 dependency audit.
6. Do not change SDK APIs, sample assets, screen behavior, controls, session format, audio callback behavior or PortMaster packaging as part of a structural move.

## Resulting layout

```text
r36/
  native_main.c                 # SDL lifecycle, app state, event loop, main()
  app/
    sample_browser.inc          # discovery, sorting, WAV decode/conversion
    audio_callback.inc          # real-time SDK render callback
    ui_render.inc               # font, draw primitives, screens, capture
    fx_setup.inc                # FX slot access, initialization and commit
    session_recording.inc       # WAV recording and versioned session persistence
    fx_controls.inc             # FX, pad and slice actions
    midi.inc                    # raw MIDI parser, clock, transport, device I/O
    sequencer.inc               # sequencer state/edit operations
    input.inc                   # keyboard mapping and top-level actions
```

The `.inc` files are intentionally private implementation partitions, not separately linkable modules. This preserves the current shared private state and zero-cost C call path while making domain ownership and review boundaries explicit. A later ABI-level split into independently compiled modules should only follow when a deliberate application context/state interface is designed; doing that mechanically now would create a large public/internal interface and risk behavior changes without improving the product.

## Implementation sequence (completed in this change)

- [x] Extract each domain without changing function bodies or ordering.
- [x] Keep declarations, state layout, screen registry and `main()` in the composition root.
- [x] Add all implementation fragments as host and AArch64 build dependencies.
- [x] Extend static dependency scanning to `.inc` files.
- [x] Document ownership boundaries and the reason for retaining one translation unit.
- [ ] Validate native host build, SDK smoke, audio regression, MIDI/recording/startup smoke, screenshot capture and AArch64 PortMaster package in CI before merge.

## Non-goals

- No redesign of the visual UI.
- No new UI toolkit, SDL_ttf, allocation framework or runtime abstraction.
- No change to the SDK or its context-only API.
- No FM-1 firmware, simulator or legacy compatibility code.
- No removal or modification of break/sample assets.
- No session format migration.
