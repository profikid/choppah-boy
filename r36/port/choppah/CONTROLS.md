# CHOPPAH BOY — native controls

CHOPPAH BOY is a standalone native SDL2 / PortMaster instrument. Playback, sequencing and FX use caller-owned contexts from CHOPPAH SDK; the app does not load FM-1 firmware or a simulator.

## Performance

- D-pad + Y / X / A / B: hold slices 1–8.
- Hold R1: select the upper slice bank (slices 9–16).
- Release a button to stop its held slice.
- R2 or Start: play / stop transport (Start acts when you let it go).
- Right stick: tempo, on every page. Up / down one BPM, left / right a tenth; hold it to go on.
- Left stick: browse WAV samples; Back: load the highlighted sample.
- Hold L1 + Y / X / A / B: momentary FX pads.
- Hold L1 + Back: start / stop stereo output recording.
- Start + Back together, or Guide: quit. A quits, B stays; the session is saved.

## Tempo of a sample

- A number in the file name (`amen_170.wav`) is taken as its tempo when the length agrees; otherwise the length decides (1, 2 or 4 bars, 85 to 180 BPM).
- Loading while stopped takes the sample's tempo. While playing, the tempo that is on stays.
- Of a longer file the first four bars are used.

## Pages

- L3: open FX chain; press L3 again to return to performance.
- R3: open the one-lane 16-step sequencer; press R3 again to return.
- Hold R1 + press L3: open the waveform slice editor. Press L3 to leave it.
- In the slice editor, D-pad left/right selects one of the 15 internal cut points; up/down moves it. Hold R1 for fine movement.

## FX chain and pads

- Keyboard Q / W / E / R: hold one of four FX pads.
- F: open the six-slot FX chain. Left/right selects a slot; E cycles its effect; T bypasses it; comma/period change slot mix; W/V change master wet.
- Hold L1 and press Y/X/A/B for the four momentary FX pads. Release the face button to release its effect.

## Sequencer

- Left / right: select step.
- Up / down: change the selected step's slice.
- Enter / A: toggle step on/off.
- R / controller B: cycle ratchet 1–4.
- P / controller X: cycle probability.
- Z / X: pitch down/up.
- Controller D-pad: left/right selects step, up/down changes slice. A toggles, B ratchets, X changes probability, Y raises the pitch and R1 + Y lowers it.

## Slice editor

- C: open/close the waveform slice editor on keyboard.
- Left / right: select one of the 15 internal cut points.
- Up / down: move the selected cut point while preserving ordered, non-overlapping slices.
- Page Up / Page Down: fine adjustment.
- Custom cut points are included in session saves.

## Recording, MIDI and session

- M: start / stop recording the final stereo output.
- Controller L1 + Back: start / stop recording.
- Recordings are 44.1 kHz stereo 16-bit WAV files under `data/recording-*.wav`.
- MIDI notes 36–51 trigger slices 1–16; MIDI Start / Continue / Stop control transport and 24 PPQN MIDI Clock controls tempo.
- MIDI input auto-detects the first `/dev/snd/midiC*D*` device. Set `CHOPPAH_MIDI_DEVICE` to select a specific raw-MIDI device.
- F5: save session; F9: restore session.
- Session state is saved on exit and restored at startup in `data/session.bin`. Version 0.5's `data/state.bin` is never written, so going back to 0.5 finds it as it was.

## Keyboard

| Key | Action |
|---|---|
| Left / Up | Previous sample |
| Right / Down | Next sample |
| Enter | Load selected WAV |
| Space | Play / stop |
| 1–8 | Hold slices 1–8 (release to stop) |
| - / = | Tempo down / up |
| M | Start / stop recording |
| F | FX chain |
| S | Step sequencer |
| C | Waveform slice editor |
| F5 / F9 | Save / restore session |
| Escape | Quit (asks first) |

Samples are WAV files in the `samples/` directory or in pack folders up to two directory levels deep. SDL2 decodes supported WAV formats and converts them to mono 44.1 kHz engine PCM. The native app owns its UI, controls, audio, MIDI input, recording and storage; CHOPPAH SDK is its only shared engine implementation.
