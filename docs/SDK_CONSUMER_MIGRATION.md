# CHOPPAH SDK consumer migration audit

Status: **compatibility audit only — do not replace the current Boy DSP build yet.**

## SDK candidate

- Repository: https://github.com/profikid/choppah-sdk
- Candidate source pin: `5ce867ba0973e5c8b3d85a72853f66f8da04e839`
- Package: `ChoppahCore`, CMake target `choppah::core`
- SDK status: public `0.2.x` preview; not a stable ABI.

The SDK CI at this pin passed its native host tests, installed-package external consumer test and Linux AArch64 static-library cross-build.

## Existing Boy engine

Boy 0.5 currently compiles the local `app/dsp/*.c` sources directly in `r36/Makefile`. These are not byte-identical to the current SDK source snapshot.

A direct comparison of the five engine implementation files and five public headers found differences in **all ten files**:

- `adpcm.c`, `brk.c`, `brk_fx.c`, `brk_math.c`, `brk_split.c`
- `adpcm.h`, `brk.h`, `brk_fx.h`, `brk_math.h`, `brk_split.h`

The SDK headers also use namespaced include paths and C++ linkage guards. The Boy build and application code currently use the local flat header layout. A source swap without an explicit compatibility pass risks compile failures or, worse, behavioural changes in the handheld port.

## Integration decision

Do not delete, overwrite or silently redirect Boy's current DSP source set.

The next implementation step is a dedicated SDK adapter seam in Boy:

1. Pin the public SDK to an immutable commit (replace this preview commit with a version tag once the first preview release is published).
2. Map Boy's existing engine-facing calls and data structures to the SDK surface in one adapter layer.
3. Keep Boy-specific UI, editor, input, MIDI, saves, sample-bank loading and PortMaster packaging unchanged.
4. Add a build option to select the SDK backend while retaining the existing local backend as a temporary comparison path.
5. Build and test both desktop and AArch64 targets; compare rendered output and key musical behaviours before making the SDK backend the default.
6. Remove duplicated local engine files only after the adapter and regression evidence are accepted.

## Acceptance gates

- [ ] API mapping documented for every Boy call site that crosses the engine boundary.
- [ ] No duplicate or conflicting engine symbols are linked.
- [ ] Host build and existing Boy test suite pass.
- [ ] AArch64 cross-build passes using the same SDK pin.
- [ ] Audio render regression checks cover playback, slice changes, FX, split and sample-bank lifetime.
- [ ] Device test on the intended handheld/CFW confirms audio output and controller responsiveness.
- [ ] SDK pin and provenance are visible in the Boy release metadata.

## Why this is a separate step

The purpose of Boy is to prove the shared engine on another device class without slowing FM-1 2.0. Keeping the current Boy backend intact while the adapter is validated protects the existing contributor work and makes the SDK adoption measurable rather than cosmetic.
