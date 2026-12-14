# CHOPPAH BOY 0.6 — native runtime

CHOPPAH BOY is a standalone SDL2 / PortMaster breakbeat instrument. The application owns its display, input, audio device, sample loading and storage. Playback and FX run through caller-owned contexts from the CHOPPAH SDK.

## Current native baseline

- Native SDL2 window, renderer, audio callback and game-controller event handling.
- Caller-owned SDK playback and FX contexts; the legacy singleton API and singleton storage are excluded from the build.
- Native WAV sample browser using SDL2 decoding and conversion to mono 44.1 kHz engine PCM.
- Sixteen-slice break setup, transport, tempo control and slice triggering.
- Desktop build, AArch64 cross-build and PortMaster packaging targets.

## Build on desktop

Install SDL2 development libraries and a C compiler:

```sh
make host
mkdir -p samples
./build/choppah.host ./samples
```

Put WAV files in `samples/`; SDL2 decodes supported formats and converts them to mono 44.1 kHz engine PCM. Controls: arrows browse, Enter loads, Space plays/stops, 1–8 trigger slices (release to stop), +/- changes tempo, Escape quits. On a controller, D-pad + face buttons trigger slices 1–8; hold R1 for slices 9–16; hold L1 + face buttons for four momentary FX pads. Left stick browses, Back loads, Start plays/stops, L3 opens the FX chain, Guide quits. Keyboard Q/W/E/R are FX pads; F opens the FX page; S opens the one-lane 16-step sequencer. In FX view, [ / ] select slots, E cycles effect, T bypasses, comma/period adjust mix and W/V adjust master wet. In the sequencer, arrows select steps/slices, Enter toggles, R ratchets, P changes probability and Z/X changes pitch. R3 opens the sequencer.

## PortMaster

Install Zig and the PortMaster AArch64 SDL2 cross-toolchain, then:

```sh
make aarch64 CROSS=/path/to/cross
make port CROSS=/path/to/cross
```

The archive contains the native BOY executable, launcher, controls and credits. It does not package external firmware or simulator files.

## Migration status

This is the first native runtime baseline, not full feature parity. FX controls/pads, sequencer, MIDI, sample packs/codecs, editor, recorder, saves, mappings and the full performance UI are being ported as native BOY modules. They will not be reintroduced through external firmware imports or a simulator.
