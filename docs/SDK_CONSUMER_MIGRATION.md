# CHOPPAH SDK consumer migration audit

Status: **SDK 0.3.0 is pinned and compile-selectable; Boy still defaults to its original local DSP. No backend switch has been accepted yet.**

## SDK pin

- Repository: https://github.com/profikid/choppah-sdk
- Preview version: `0.3.0-preview.1` (not yet published as a GitHub release/tag)
- Immutable source pin: `8f31a4f10c7845fa0656c505ec8e000bffc8a69d`
- Package: `ChoppahCore`, CMake target `choppah::core`
- Public API status: 0.3.x preview; no stable ABI or frozen concurrency contract.

The SDK's own CI is green at this pin, including the paired playback/FX context and layer-isolation regressions, installed-package consumer test and Linux AArch64 build. FM-1 PR #209 has merged and pins this same SDK commit at `app/sdk`; its merge build and beta firmware/emulator publication both passed.

## Existing Boy engine

Boy 0.5 still compiles its local `app/dsp/*.c` sources by default. Keep that backend intact as the known-good comparison path.

The earlier compatibility audit found differences across all five engine source files and all five public headers. The SDK also uses namespaced include paths and C++ linkage guards. The 0.3.0 SDK preserves the legacy `brk_*` and `brk_fx_*` entry points as wrappers over default contexts, but that does not prove every Boy call site, data layout or musical behaviour is compatible.

## Current consumer proof

The repository now carries the SDK as a pinned submodule at `sdk`. The R36 Makefile has an explicit backend selector:

- `ENGINE_BACKEND=local` (default): compiles the preserved Boy `app/dsp` implementation.
- `ENGINE_BACKEND=sdk`: compiles the pinned SDK sources and gives the SDK's namespaced public headers include precedence.

The SDK backend is opt-in. `make host ENGINE_BACKEND=sdk` proves the complete desktop application links against the SDK's legacy compatibility surface. `make sdk-aarch64-check ENGINE_BACKEND=sdk` compiles the five SDK engine translation units to AArch64 object files. `make sdk-aarch64-app-check ENGINE_BACKEND=sdk` additionally compiles Boy's complete unity application translation unit (including app/UI call sites and the context adapter) to an AArch64 object using extracted ARM64 SDL2 development headers. `make sdk-aarch64-link-check ENGINE_BACKEND=sdk CROSS=...` compiles and links the complete executable against the AArch64 SDL2 bundle pinned from `kimschultzdev/decks4all` (commit `ff44acd28adba98ea34e534ffcd65797ff9620d9`), the same PortMaster-oriented bundle used by that consumer project. The link check is still not physical-device audio acceptance. The two desktop builds compile and link the complete application against each backend.

## Context API and adapter status

PR #4 adds `app/dsp/brk_context_adapter.h` to the opt-in SDK build. Boy allocates one aligned caller-owned playback context and one 8-byte-aligned FX context during `app_init`, then binds the existing Boy-owned DUB delay and pad-state buffers. The adapter maps the stateful `brk_*` and `brk_fx_*` application calls to the paired `*_ctx` APIs; the stateless defaults, math helpers and split/resample utilities remain direct shared utility calls. The local backend branch still calls its original `brk_init` / `brk_fx_init` functions.

Boy's app is built as a single unity translation unit: `r36/main.c` includes the host platform, which includes `app.c`; `app.c` includes the UI implementation files after the adapter macros. Thus the adapter remapping covers the app and UI call sites in the SDK build, not only the `app.c` functions. The SDK engine source files are compiled separately and do not see the adapter macros.

If `app_init` runs again (including a simulated reboot), the existing playback and FX contexts are reset before Boy rebinds its external work buffers. The buffers remain Boy-owned and are not allocated or freed in the audio callback. The adapter retains the original allocation pointers and releases both context blocks during normal shutdown, after the FM thread has joined and the SDL audio device has closed. The SDK exposes no separate context destructor; freeing caller-owned storage is the teardown.

The adapter is now implemented. The SDK consumer workflow passes the desktop local build, desktop SDK build, SDK regression suite, AArch64 SDK engine-object compile, and full Boy unity-app AArch64 compile using extracted ARM64 SDL2 headers. The workflow now also performs a full AArch64 executable link against the pinned PortMaster-oriented SDL2 bundle. The first attempt exposed and fixed an object-directory collision: the compile-only unity object had been included by the linker's `*.o` glob, duplicating `main` and the bundled decoder symbols. The compile-only artifact now lives outside the link object directory, and the link check removes stale output before rebuilding. The corrected link now passes in CI: the complete SDK-backed Boy AArch64 executable links against the pinned PortMaster-oriented SDL2 bundle. The local backend remains the default until those gates pass.

## Next migration work

Do not delete, overwrite or silently redirect Boy's current DSP source set.

1. Keep the local backend build green and complete the SDK desktop, AArch64 object and full-app compile checks.
2. Complete a full AArch64 application link against the pinned PortMaster-oriented SDL2 bundle (CROSS/include and CROSS/lib).
3. Add deterministic local-vs-SDK render comparisons for playback, slice changes, tempo/pitch, FX, split, layer loops/shots and sample-bank lifetime.
4. Verify context teardown and failure paths, including repeated initialization and audio-thread shutdown ordering.
5. Test the linked SDK build on the intended handheld for audio output, controller responsiveness, MIDI input and sustained playback.
6. Make the SDK backend the default only after those gates pass; remove duplicated local engine files only after the compatibility evidence is accepted.

## Acceptance gates

- [ ] SDK submodule points to the exact commit recorded above.
- [ ] Local backend still builds and remains the default.
- [ ] SDK backend host build passes.
- [ ] All five SDK engine translation units pass the AArch64 compile check.
- [x] Boy-owned adapter uses paired caller-owned playback/FX contexts; stateful app/UI calls are routed through the context API in the SDK build.
- [x] Full Boy unity application translation unit compiles for AArch64 against extracted ARM64 SDL2 headers (compile-only; not a PortMaster link).
- [x] Full Boy application links for AArch64 against the pinned PortMaster-oriented SDL2 bundle.
- [x] Stateful app/UI API mapping is implemented in the adapter; stateless defaults/math/split helpers remain direct utilities.
- [ ] No duplicate or conflicting engine symbols are linked.
- [ ] Audio render regression checks cover playback, slice changes, FX, split and sample-bank lifetime.
- [ ] Device test on the intended handheld/CFW confirms audio output and controller responsiveness.
- [ ] SDK pin and provenance are visible in Boy release metadata.

## Why this is separate

Boy proves the shared engine on another device class without slowing FM-1 2.0. The FM-1 integration is now pinned to the same SDK revision, but Boy remains on its original local engine until the selectable SDK backend and adapter are proven. This protects the existing handheld implementation and makes SDK adoption measurable rather than cosmetic.
