# CHOPPAH BOY

CHOPPAH BOY is a standalone native breakbeat instrument for Linux handhelds and desktop SDL2. It owns its UI, input, audio device, sample browser and persistence. The only shared engine implementation is [CHOPPAH SDK](https://github.com/profikid/choppah-sdk).

## Screenshots

Captured from the running native SDL2 application renderer in CI using a deterministic demo break. The gallery is generated from the native screen registry; adding a registered screen automatically adds its capture and README entry.

<!-- BOY_SCREEN_GALLERY_START -->
| Performance | FX chain |
| --- | --- |
| ![CHOPPAH BOY Performance screen](docs/imgs/01-performance.png) | ![CHOPPAH BOY FX chain screen](docs/imgs/02-fx-chain.png) |
| Step sequencer | Slice editor |
| --- | --- |
| ![CHOPPAH BOY Step sequencer screen](docs/imgs/03-sequencer.png) | ![CHOPPAH BOY Slice editor screen](docs/imgs/04-slice-editor.png) |
<!-- BOY_SCREEN_GALLERY_END -->

| Performance | FX chain |
| --- | --- |
| ![CHOPPAH BOY performance screen](docs/imgs/01-performance.png) | ![CHOPPAH BOY FX chain](docs/imgs/02-fx-chain.png) |

| Step sequencer | Slice editor |
| --- | --- |
| ![CHOPPAH BOY step sequencer](docs/imgs/03-sequencer.png) | ![CHOPPAH BOY waveform slice editor](docs/imgs/04-slice-editor.png) |

## Build

```sh
git clone --recurse-submodules https://github.com/profikid/choppah-boy.git
cd choppah-boy/r36
make host
./build/choppah.host ./samples
```

Requires a C99 compiler and SDL2 development libraries. For a PortMaster AArch64 build, install Zig and the PortMaster SDL2 cross-toolchain, then run `make aarch64 CROSS=/path/to/cross` and `make port`.

A sample's tempo and bars come from its file name (`amen_170.wav`) when its length agrees, else from its length. Loading one while stopped takes its tempo; while playing, the tempo that is on stays.

Put WAV breaks in `r36/samples/`; organize them in pack subfolders if desired. BOY discovers WAVs up to two directory levels deep. SDL2 decodes supported WAV formats and BOY converts them to mono 44.1 kHz engine PCM; additional codecs and pack import are planned.

## Controls

- Arrow keys: browse samples.
- Enter / controller Back: load selected sample.
- Space / controller R2 or Start: play or stop.
- 1–8: trigger slices; release the key to stop the held slice.
- - / = / controller right stick: tempo down/up (stick left/right: tenths of a BPM).
- M: record/stop the final stereo output to a WAV in `data/`; hold controller L1 and press Back to record.
- MIDI input: notes 36–51 trigger slices 1–16; MIDI Start/Continue/Stop control transport; 24 PPQN MIDI Clock controls tempo.
- Escape / controller Start + Back together, or Guide: quit, after a question.
- C opens the waveform slice editor. Left/right selects one of the 15 cut points; up/down moves it, Page Up/Down makes fine adjustments. The 16 cuts are kept ordered and saved with the session.
- F5 saves and F9 restores the session. BPM, selected sample, custom slice boundaries, sequencer steps and FX settings are restored from `data/session.bin` at startup and saved on exit.
- Controller D-pad + face buttons: trigger slices 1–8; hold R1 for slices 9–16. Hold L1 + face buttons for four momentary FX pads; hold L1 + Back to record/stop. Left stick browses samples; Back loads, Start plays/stops, L3 opens FX, R3 opens the sequencer, and hold R1 + L3 for the waveform slice editor. Right stick up/down sets the tempo; Start + Back asks to quit.
- Keyboard Q/W/E/R: momentary FX pads. F opens the six-slot FX page; S opens the one-lane 16-step sequencer; C opens the waveform slice editor. In FX view, [ / ] select a slot, E changes its effect, T bypasses it, comma/period change slot mix and W/V change master wet. In the sequencer, arrows select steps/slices, Enter toggles a step, R ratchets, P changes probability and Z/X changes pitch.

MIDI input auto-detects the first `/dev/snd/midiC*D*` device on Linux; set `CHOPPAH_MIDI_DEVICE` to choose a specific raw-MIDI device. Recordings are written as 44.1 kHz stereo 16-bit WAV files in `data/recording-*.wav`; the app shows a REC indicator while capturing. The native BOY runtime owns its UI, controls, audio, sample browser, slice editor, sequencer, FX chain, recording and session persistence. The CHOPPAH SDK is the only shared engine implementation; no FM-1 runtime or simulator is linked.

## Licensing

BOY application and SDK integration are MPL-2.0. See [LICENSE](LICENSE).
