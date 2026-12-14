# CHOPPAH BOY — native controls

CHOPPAH BOY is a native SDL2 application. It uses the handheld's SDL game-controller mapping directly.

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
