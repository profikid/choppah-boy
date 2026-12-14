# CHOPPAH BOY engineering notes

CHOPPAH BOY is a native SDL2 / PortMaster application. The CHOPPAH SDK is the sole shared engine implementation.

## Architecture rules

- **No FM-1 code or dependency.** Do not add fm1-base, firmware app sources, firmware UI, firmware platform code, host simulator, generated firmware headers, firmware build scripts, or FM-1 device abstractions.
- BOY owns SDL2 audio, video, input/gamepad, MIDI transport, sample file loading, sample lifetime, saves, settings, UI and PortMaster integration.
- The SDK owns playback, sequencing, sample voices, split/layer behavior and DSP/FX.
- Use caller-owned SDK playback and FX contexts only. Link the SDK context-only engine target / source set with `CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT`; never use default-instance `brk_*` or `brk_fx_*` compatibility APIs.
- No simulator, compatibility runtime, or alternate local DSP engine.
- Keep BOY modules composable and native. The executable must build without any source outside this repository and the SDK submodule.

## Build and validation

From `r36/`:

- `make host`: native desktop SDL2 application.
- `make aarch64 CROSS=...`: PortMaster AArch64 executable.
- `make sdk-native-smoke`: SDK context consumer and singleton-symbol guard.
- `make port`: PortMaster archive.

CI must build the native app and run its headless startup smoke. Do not gate BOY on unrelated firmware builds, emulators, device simulators, or firmware toolchains.

## Porting priorities

1. Preserve native buildability while replacing the old firmware-bound shell.
2. Add full sample import/pack support and robust sample-bank ownership.
3. Port transport, slices, FX controls/pads, patterns/sequencer, recorder/editor, MIDI, mapping and saves as BOY-owned modules.
4. Add behavioral tests for every ported feature against the SDK contexts.
5. Delete migration scaffolding once the native implementation has feature parity.
