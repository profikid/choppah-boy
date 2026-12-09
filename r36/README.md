# CHOPPAH BOY 0.5

CHOPPAH, Laurens Profittlich's live breakbeat instrument for the M-VAVE FM-1, running its own firmware
on Linux handhelds (PortMaster, made on the R36 Ultra at 720x720) and on the desktop (SDL2).

The engine is CHOPPAH's own code from `app/`, unchanged: the FM-1 firmware runs in fm1-base's simulator,
and this folder (`r36/`) puts a handheld interface around it.

![HOME at 720x720](docs/main_720x720.png)

## What the port adds
- A screen built for the handheld: every CHOPPAH page (HOME, FX, MIXER, TAP, ARP, SEQ, EDIT, GLOBAL)
  with a button cheat sheet at the bottom that follows the layer you hold.
- Full control from the gamepad alone: layers on L1, R1, L1 + R1, hold SELECT, hold START; quick taps on
  START and SELECT.
- Button mapping and MIDI mapping pages (SELECT + START, the R36 menu), with no conflicts possible: one
  action per button per layer, swaps are asked, layer keys warn before a layer goes off.
- USB MIDI controllers found on their own; anything not learnt goes to CHOPPAH's own MIDI map.
- Adaptive layout from 240x240 to 1920x1080 (side cheat sheet on wide screens, the FM-1 screen 1:1 on tiny ones).
- Sample loader and editor (WAV / MP3 / FLAC -> a break in the pack), 8 save slots and timed autosaves.

Controls: [port/choppah/CONTROLS.md](port/choppah/CONTROLS.md).

| Button mapping | MIDI mapping | 1280x720 | 240x240 |
|---|---|---|---|
| ![](docs/p4_buttons.png) | ![](docs/p4_midi.png) | ![](docs/p4_1280x720.png) | ![](docs/p4_240x240.png) |

## Build
From `r36/`, after `git submodule update --init` and the firmware's generated headers
(`base/tools/build.py app --host`, once):

```
make host      # desktop build (sdl2-config)
make aarch64   # handheld binary (zig cc, glibc 2.29; SDL2 headers/libs in CROSS=...)
make port      # PortMaster zip: dist/choppah-boy-<version>.zip
```

Test mode (screenshots without a device): `CHOPPAH_SCRIPT`, `CHOPPAH_RES=WxH`, `SDL_VIDEODRIVER=dummy`
(see `test_script` in input.c).

## Credits
- CHOPPAH (FM-1 firmware): Laurens Profittlich, MPL-2.0
- fm1-base: Charles Vestal, MPL-2.0
- Handheld port: Kim Schultz · @kimschultz.jpg · kimschultz.com.br (bug reports: Instagram @kimschultz.jpg)
- Barlow Semi Condensed: SIL OFL; dr_wav / dr_mp3 / dr_flac: David Reid
