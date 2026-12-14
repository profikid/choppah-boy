# CHOPPAH BOY: native SDK migration

Status: **in progress.** The production BOY executable still embeds the FM-1 firmware app through fm1-base's host simulator. The native SDK consumer introduced in PR #5 is a separate foundation target, not yet the production runtime.

## Non-negotiable architecture

- CHOPPAH SDK is the only engine implementation shared by device applications.
- BOY is a native SDL2 / PortMaster application. It must not import FM-1 firmware code, FM-1 platform code, FM-1 UI code, `fm1-base`, or a simulated FM-1 device.
- The FM-1 firmware is a separate native device application over the same SDK. It owns its physical controls, display, audio device, flash, MIDI, Bluetooth and device lifecycle.
- Both applications use explicit caller-owned playback and FX contexts. No application may use the SDK's legacy default-instance `brk_*` or `brk_fx_*` facade.
- The SDK owns playback, sequencing, sample voice rendering, split/layer behavior and DSP/FX. Each app owns its native I/O, UI, storage, sample loading and input mapping.
- No simulator or compatibility runtime is an accepted substitute for a native port.

## Current repository facts

- BOY pins `sdk` to `12dd0ad20cfa339959531878f98e300b69cf659a` (the current modular SDK revision) and still has an `fm1-base` submodule at `base`.
- `r36/main.c` includes `base/host/plat_host.c`, which hosts the FM-1 firmware application. It reaches the firmware state directly.
- `r36/Makefile` still builds from the firmware app and its generated headers. It has both a local DSP backend and an SDK backend.
- The SDK backend currently uses the legacy default-instance API through the copied FM-1 app; it is not an independent native SDK application.
- The SDK exposes caller-owned playback contexts (`brk_engine_context_*`, `brk_*_ctx`) and FX contexts (`brk_fx_context_*`, `brk_fx_*_ctx`). The SDK's legacy facade implementations are `brk_api.c` and `brk_fx_api.c`.
- The native context-only smoke target in PR #5 links SDK engine sources without either compatibility facade or either default singleton state graph (via `CHOPPAH_NO_LEGACY_DEFAULT_CONTEXT`), and without `app/`, `base/` or `plat_host.c`. CI checks the resulting binary for `default_context` and `fx_engine` symbols.

## Migration sequence

### 1. Establish native SDK integration

- [x] Add a BOY-owned C consumer that allocates aligned playback and FX context storage.
- [x] Initialize one playback context and one FX context using public SDK APIs.
- [x] Render and process a block through those contexts.
- [x] Prove the consumer links without the legacy default-instance facade objects.
- [x] Run the consumer from CI.
- [ ] Confirm CI build and runtime smoke pass before merging.

### 2. Build BOY's native runtime

Replace the FM-1 firmware unity build with BOY-owned modules. Keep the existing handheld experience and feature set, but implement its behavior directly against SDK contexts.

- Native SDL2 audio callback and bounded audio ring.
- Native input/gamepad mapping and MIDI input.
- BOY-owned UI, drawing, navigation and editor.
- BOY-owned pack/sample loading and PCM/ADPCM lifetime management.
- BOY-owned saves, autosaves and settings.
- Explicit engine adapter that owns aligned context memory, FX work buffers and teardown ordering.

The UI and platform code call the adapter; they do not reach into SDK internals or use compatibility globals.

### 3. Remove FM-1 and duplicate engine dependencies

Only after the native runtime has replaced the current executable:

- Remove the `base` submodule and every `fm1-base` platform/simulator reference.
- Remove the copied `app/` firmware tree and firmware-generated headers from BOY's build.
- Remove the local duplicate DSP implementation and its alternate backend.
- Make the SDK context-based runtime the only BOY engine path.
- Update build, PortMaster packaging, documentation and CI to build the native application only.

### 4. Migrate FM-1 firmware to the same explicit API

- Allocate and initialize playback and FX contexts in the firmware-owned lifecycle.
- Convert every firmware/UI call site to the corresponding context API.
- Route audio rendering, event reads, status, transport, layer, routing and FX through the paired contexts.
- Keep device-specific PCM, DUB delay and pad-state buffers in firmware-owned memory with documented lifetime and alignment.
- Remove `brk_api.c` and `brk_fx_api.c` from all consumer builds once no consumer or test uses the legacy facade.
- Delete legacy public declarations and implementation only after all repositories and tests have migrated.

## Required validation

- [ ] Native BOY host build and tests pass without any FM-1 source or simulator.
- [ ] Native BOY AArch64 build links against the intended PortMaster SDL2 bundle.
- [ ] BOY regression coverage includes playback, slice changes, tempo/pitch, FX, split, layer loops/shots, MIDI, sample-bank lifetime and save/load.
- [ ] SDK context isolation tests remain green.
- [ ] FM-1 firmware build fits its real RAM/flash budget with explicit contexts.
- [ ] FM-1 host/emulator and physical-device audio/control checks pass.
- [ ] Repository-wide searches show no application calls to legacy default-instance APIs.
- [ ] BOY has no FM-1 runtime, simulator or firmware imports.
- [ ] Both applications consume the same pinned SDK engine implementation.

## Scope boundary

The SDK is device-agnostic. SDL2, PortMaster, FM-1 hardware drivers, audio callbacks, buttons, MIDI transports, Bluetooth, flash, filesystems, rendering and UI belong in their respective applications. Do not move device-specific code into the SDK to make the migration superficially easier.
