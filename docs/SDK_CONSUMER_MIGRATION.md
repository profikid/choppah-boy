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

The SDK backend is opt-in. `make host ENGINE_BACKEND=sdk` proves the complete desktop application links against the SDK's legacy compatibility surface. `make sdk-aarch64-check ENGINE_BACKEND=sdk` compiles the five SDK engine translation units to AArch64 object files. It does **not** compile or link Boy's application translation units for AArch64. The two desktop builds do compile and link the complete application against each backend. These checks are compile evidence only, not audio parity or device acceptance.

## Context API and adapter status

The SDK exposes caller-owned playback contexts (`brk_engine_context_*` and `brk_*_ctx`) and FX contexts (`brk_fx_context_*` and `brk_fx_*_ctx`). Boy's current SDK build still uses the legacy compatibility entry points, which target the SDK's default singleton instances. This is acceptable for the current single-engine opt-in smoke build, but it is not the intended device adapter and does not prove isolated/multiple playback contexts. The current local backend remains the production default.

Before the SDK backend can become a real Boy runtime option, the adapter must own aligned playback/FX memory, initialize and pair exactly one context, route every engine and FX call through that pair, and keep PCM/ADPCM and external FX work buffers alive until the engine releases them. Reset/teardown must happen only after audio rendering has stopped. The UI and platform layer must not call SDK globals directly.

## Next adapter work

Do not delete, overwrite or silently redirect Boy's current DSP source set.

1. Complete the SDK-backed desktop and AArch64 compile checks while keeping the local backend green.
2. Add a narrow Boy-owned adapter for paired playback/FX context allocation, initialization, rendering, control forwarding and teardown. Keep device code out of the SDK.
3. Keep Boy-specific UI, editor, input, MIDI, saves, sample-bank loading and PortMaster packaging unchanged.
4. Add deterministic render comparisons for playback, slice changes, tempo/pitch, FX, split, layer loops/shots and sample-bank lifetime.
5. Make the SDK backend the default only after host regressions, AArch64 linking and handheld audio/controller tests pass.
6. Remove duplicated local engine files only after the adapter and regression evidence are accepted.

## Acceptance gates

- [ ] SDK submodule points to the exact commit recorded above.
- [ ] Local backend still builds and remains the default.
- [ ] SDK backend host build passes.
- [ ] All five SDK engine translation units pass the AArch64 compile check.
- [ ] Boy-owned adapter uses paired caller-owned playback/FX contexts; no legacy singleton calls remain in the SDK device path.
- [ ] Full Boy application translation units compile and link for AArch64 against the intended PortMaster SDL2 bundle.
- [ ] API mapping is documented for every Boy call site crossing the engine boundary.
- [ ] No duplicate or conflicting engine symbols are linked.
- [ ] Audio render regression checks cover playback, slice changes, FX, split and sample-bank lifetime.
- [ ] Full PortMaster AArch64 link passes with the intended SDL2 bundle.
- [ ] Device test on the intended handheld/CFW confirms audio output and controller responsiveness.
- [ ] SDK pin and provenance are visible in Boy release metadata.

## Why this is separate

Boy proves the shared engine on another device class without slowing FM-1 2.0. The FM-1 integration is now pinned to the same SDK revision, but Boy remains on its original local engine until the selectable SDK backend and adapter are proven. This protects the existing handheld implementation and makes SDK adoption measurable rather than cosmetic.
