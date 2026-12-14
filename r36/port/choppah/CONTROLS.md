# CHOPPAH BOY — native controls

CHOPPAH BOY is a native SDL2 application. It uses the handheld's SDL game-controller mapping directly.

## FX chain and pads

- Keyboard Q / W / E / R: hold one of four FX pads.
- Press F (or click L3) to open the six-slot FX chain; press S (or click R3) to open the one-lane 16-step sequencer. Left/right selects a slot; E cycles its effect; T bypasses it; comma/period change slot mix; W/V change master wet.
- Hold L1 and press Y/X/A/B for the four momentary FX pads. Release the face button to release its effect.

## Sequencer

- Left / right: select step.
- Up / down: change the selected step's slice.
- Enter / A: toggle step on/off.
- R / controller B: cycle ratchet 1–4.
- P / controller X: cycle probability.
- Z / X: pitch down/up.
- Controller D-pad: left/right selects step, up/down changes slice. A toggles, B ratchets, X changes probability and Y changes pitch.

## Keyboard

| Key | Action |
|---|---|
| Left / Up | Previous sample |
| Right / Down | Next sample |
| Enter | Load selected WAV |
| Space | Play / stop |
| 1–8 | Hold slices 1–8 (release to stop) |
| - / = | Tempo down / up |
| Escape / Q | Quit |

## Game controller

| Control | Action |
|---|---|
| D-pad | Hold slices 1–4 |
| Y / X / A / B | Hold slices 5–8 |
| Hold R1 + D-pad / face buttons | Hold slices 9–16 |
| Left stick | Browse samples |
| Back | Load selected WAV |
| Start | Play / stop |
| Guide | Quit |
| R1 | Select upper slice bank |

Samples are WAV files in the `samples/` directory. SDL2 decodes supported WAV formats and converts them to mono 44.1 kHz engine PCM. This is the initial native control surface; additional pages and mappings are being implemented natively.
