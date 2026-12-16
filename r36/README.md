# CHOPPAH BOY 0.6 — native runtime

CHOPPAH BOY is a standalone SDL2 / PortMaster breakbeat instrument. The application owns its display, input, audio device, sample loading, editing and storage. Playback, sequencing and FX run through caller-owned contexts from the CHOPPAH SDK.

## Native features

- Native SDL2 window, renderer, audio callback and game-controller event handling.
- Caller-owned SDK playback and FX contexts; legacy singleton APIs are excluded from the build.
- WAV sample browser with folder-based packs (two directory levels) using SDL2 decoding and conversion to mono 44.1 kHz engine PCM.
- Sixteen playable slices and a native waveform editor for the 15 internal cut boundaries.
- Six-slot FX chain, four momentary performance FX pads and per-slot controls.
- Native one-lane 16-step sequencer with slice, ratchet, probability and pitch per step.
- BPM and transport controls, including native raw-MIDI Start/Continue/Stop and 24 PPQN clock sync.
- MIDI notes 36–51 trigger slices 1–16; the first `/dev/snd/midiC*D*` input is auto-detected or selected with `CHOPPAH_MIDI_DEVICE`.
- Native stereo output recorder writing 44.1 kHz / 16-bit WAV files to the data directory, with a preallocated audio-thread ring buffer.
- A loaded sample's tempo and bars are read from its name and length.
- Versioned session persistence in `session.bin` (0.5's `state.bin` is read past, never written) for the loaded sample, custom slice boundaries, sequencer, BPM and FX state. Writes are atomic and restored values are validated.
- Desktop build, AArch64 cross-build and PortMaster packaging targets.

## Build on desktop

Install SDL2 development libraries and a C compiler:

```sh
make host
mkdir -p samples
./build/choppah.host ./samples
```

Put WAV files in `samples/`; arrange them in pack subfolders up to two levels deep. The browser keeps relative pack paths, and session restore reopens the same sample. SDL2 decodes supported formats and converts them to mono 44.1 kHz engine PCM.

## Controls

- Arrows: browse samples; Enter: load selected sample.
- Space: play/stop; - / =: tempo down/up; Escape: quit (asks first).
- MIDI: notes 36–51 trigger slices 1–16; Start/Continue/Stop control transport and MIDI Clock syncs tempo.
- 1–8: trigger slices; release to stop the held slice.
- Q/W/E/R: momentary FX pads.
- F: FX chain; [ / ] select slot, E changes effect, T bypasses, comma/period adjust slot mix, W/V adjust master wet.
- S: one-lane sequencer; arrows select steps/slices, Enter toggles, R ratchets, P changes probability, Z/X changes pitch.
- C: waveform slice editor; left/right select a cut point, up/down move it, Page Up/Down fine-adjust.
- M: start/stop recording the final stereo output to `data/recording-*.wav`.
- F5 saves and F9 restores the session; session state is also saved on exit and restored at startup.

On a controller, D-pad + face buttons trigger slices 1–8; hold R1 for slices 9–16; hold L1 + face buttons for FX pads, or hold L1 + Back to start/stop recording. Left stick browses, Back loads, R2 or Start plays/stops, the right stick sets the tempo, L3 opens FX, R3 opens the sequencer, and Start + Back together (or Guide) asks to quit. In the slice editor, D-pad selects/moves cut points; hold R1 for fine movement.

## PortMaster

Install Zig and the PortMaster AArch64 SDL2 cross-toolchain, then:

```sh
make aarch64 CROSS=/path/to/cross
make port CROSS=/path/to/cross
```

The launcher supplies `CHOPPAH_SAMPLES` and `CHOPPAH_DATA`; the native application honors both. The archive contains the native BOY executable, launcher, controls and credits. It does not package external firmware or simulator files.

## Remaining native work

Sample-pack archive import and additional codecs, mappings and expanded performance workflows remain to be implemented as native BOY modules. They must use the CHOPPAH SDK and native SDL2/PortMaster interfaces; no FM-1 firmware or simulator is an allowed dependency.
