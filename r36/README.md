# CHOPPAH BOY 0.5

**A PortMaster port and handheld redefinition of CHOPPAH by Kim Schultz.** CHOPPAH BOY brings Laurens Profittlich's
live breakbeat instrument to Linux handhelds, reshaping its screen, controls and performance flow for gamepads.
Built for the R36 Ultra (720x720), it adapts to displays from 240x240 to 1920x1080 and also runs on desktop.

![HOME at 720x720](docs/main_720x720.png)

- **Download:** [the latest release](https://github.com/profikid/choppah-boy/releases) (`choppah-boy-<version>.zip`, PortMaster)
- **Controls on the device:** [port/choppah/CONTROLS.md](port/choppah/CONTROLS.md) (also inside the zip)
- **Bug reports:** Instagram [@kimschultz.jpg](https://instagram.com/kimschultz.jpg)

## Contents

1. [What it is](#what-it-is)
2. [Install](#install)
3. [Features](#features)
4. [How the buttons work](#how-the-buttons-work)
5. [The layers](#the-layers)
6. [The pages](#the-pages)
7. [The R36 menu](#the-r36-menu)
8. [Button mapping](#button-mapping)
9. [MIDI](#midi)
10. [Sample editor](#sample-editor)
11. [Saves and autosaves](#saves-and-autosaves)
12. [Screen sizes](#screen-sizes)
13. [Files and settings](#files-and-settings)
14. [Desktop build and keyboard](#desktop-build-and-keyboard)
15. [Building](#building)
16. [Test mode](#test-mode)
17. [How it works inside](#how-it-works-inside)
18. [Known limits](#known-limits)
19. [Credits and licences](#credits-and-licences)

## What it is

The original CHOPPAH is a live breakbeat instrument: breaks cut into 16 slices, effect pads, a six-slot FX chain,
split, arpeggiator and pack layer, step sequencer, recorder and session editor. CHOPPAH BOY is its PortMaster port,
reworked for handheld screens and gamepad performance. The [main README](../README.md) and
[original CHOPPAH manual](../app/docs/MANUAL.md) describe the source instrument.

CHOPPAH BOY keeps CHOPPAH's original sound engine and musical behavior, then rebuilds the experience for
PortMaster handhelds: adaptive page layouts, layered controls, button and MIDI mapping, a sample editor, and save
slots with autosaves.

## Install

1. Download `choppah-boy-<version>.zip` from the releases.
2. Unzip it into your ports folder (`roms/ports/`). You get `choppah-boy.sh` and the existing `choppah/`
   data folder, which keeps saves and samples in place when upgrading.
3. Start **CHOPPAH BOY** from Ports.

Needs an aarch64 handheld with PortMaster. Made and tested on the R36 Ultra with ROCKNIX. The launcher reads the
firmware's own button map on ROCKNIX; on other firmwares the pad opens as an SDL game controller (by position).
If buttons are wrong on your device, see `pad.conf` under [Files and settings](#files-and-settings).

To use your own breaks, put WAV, MP3 or FLAC files in `ports/choppah/samples/` (or `roms/music/`) and open the
[sample editor](#sample-editor).

## Features

- **The original break engine:** CHOPPAH's source firmware, sample for sample, at 44.1 kHz.
- **A handheld screen for every page:** HOME, FX, MIXER, TAP, ARP, SEQ, EDIT, GLOBAL, each redrawn for a big
  screen while retaining the firmware's original 240x240 page view where useful.
- **Button cheat sheet** at the bottom of the screen. It always shows what each button does in the layer you are
  holding, and changes the moment you hold one. Choose ALWAYS or only while a layer is held.
- **Full control from the gamepad:** every instrument key, button and knob is reachable through the layers below.
  Nothing needs a touch screen, keyboard or mouse.
- **Layers:** hold R1, hold L1, hold both, hold SELECT, hold START. Quick presses of START and SELECT have their
  own actions.
- **Sticks are the knobs K1-K4,** always. Hold a slice or pad and turn them to tune it, as in CHOPPAH.
- **Button mapping** for every layer, with **no conflicts possible**.
- **MIDI:** USB controllers found by themselves, CHOPPAH's built-in MIDI map, and MIDI learn on top.
- **Adaptive layout** from 240x240 to 1920x1080, square, wide or tiny.
- **Sample editor:** cut your own files into 16-slice breaks and load them into CHOPPAH BOY as a pack.
- **8 save slots and timed autosaves** that never overwrite your slots. Quitting keeps where you were.
- **Light on the R36:** the screen is redrawn only when something changes.

## How the buttons work

- **Slices and pads sound the moment you press them.** No button that plays ever waits to see if it is a hold.
- **START and SELECT** are the only tap-or-hold buttons: hold one and its layer is on at once; let go quickly
  (under a quarter second, nothing else pressed) and it does its tap.
- **L2 is SEL**, the source instrument's shift, in every layer, so its SEL combinations work.
- **The sticks are K1-K4:** left stick X = K1, Y = K2; right stick X = K3, Y = K4. With SELECT held the left stick
  is the volume.
- **SELECT + START** held together always opens the R36 menu. Nothing can remap it, so you can never lock yourself out.

## The layers

These are the defaults. Every layer except the two locked keys can be changed in
[Button mapping](#button-mapping).

### PLAY (nothing held)

| Button | Does |
|---|---|
| D-pad LEFT UP RIGHT DOWN | slices 1-4 |
| Y X A B | slices 5-8 |
| R2 | PLAY / STOP |
| L2 | SEL |
| L3 / R3 (click the sticks) | the break - / + |
| START tap | REC |
| SELECT tap | the next item (the source instrument's SELECT) |

### Hold R1: slices 9-16

The same eight buttons play slices 9-16.

### Hold L1: pads

| Button | Pad |
|---|---|
| D-pad LEFT UP RIGHT DOWN | R8, R16, R32, REV |
| Y X A B | GLT, HLF, STP, GAT |

### Hold L1 + R1: more pads

| Button | Pad |
|---|---|
| D-pad LEFT UP RIGHT | RND, FLT, DUB |

### Hold SELECT: pages

| Button | Does |
|---|---|
| Y X A B | HOME, FX, ARP, SEQ |
| UP LEFT RIGHT DOWN | EDIT, TAP, MIXER, GLOBAL |
| the same page button again | its next part |
| L1 / R1 | OCT - / OCT + |
| left stick | volume |
| START | the R36 menu |

### Hold START: navigate

| Button | Does |
|---|---|
| UP / DOWN | walk up / down the page's items |
| LEFT / RIGHT | PRESETS - / + |
| Y | tap tempo |
| X | SAVE |
| A | UNDO / REDO |
| B | FX slot on / off (the source instrument's SEL + FX) |
| L3 / R3 | pattern - / + |
| SELECT | the R36 menu |

## The pages

Every CHOPPAH BOY page has its own handheld screen. The knob boxes K1-K4 sit under the page and show what each stick
turns right now; the cheat sheet sits under them.

| Page | What you see |
|---|---|
| **HOME** | the break as 16 slice blocks with the Slice Map's K S H P marks, the playhead, the bar, BPM and pattern. Its parts: PERFORM, SPLIT, GENERATOR, LOOP. |
| **FX** | the six FX slots as a chain, the selected slot's effect and its four knobs, bypass state. |
| **MIXER** | the levels and the route of BREAK, LOOPS and SHOTS; the groove. |
| **TAP** | tap tempo and the tempo as it is. |
| **ARP** | the black keys with what each plays (FX pad, loop, shot), the pack's pads and layer, every knob bank. |
| **SEQ** | steps 1-16 and 17-32 with each step's slice and dots for pads, layer and moves, plus the KICK / SNARE / HAT lanes. Footer: recording, playing, next pattern. |
| **EDIT** | the session editor: session > pattern > bar, 16 cells a level with bar counts and events. |
| **GLOBAL** | CONNECT (MIDI, channel, LINK), PLAY (pitch, voices), SYSTEM, all sections at once. |

![SEQ](docs/seq.png) ![GLOBAL](docs/global.png)

## The R36 menu

**SELECT + START.** CHOPPAH BOY keeps playing under it.

RESUME · SAVE TO SLOT · LOAD · SAMPLE EDITOR · BUTTON MAPPING · MIDI MAPPING · AUTOSAVE · CHEAT SHEET · VOLUME · QUIT

D-pad moves, A picks, LEFT / RIGHT changes a value, B goes back.

## Button mapping

**Menu > BUTTON MAPPING.**

![Button mapping](docs/p4_buttons.png)

- **Tabs:** PLAY, HOLD R1, HOLD L1, L1 + R1, HOLD SELECT, HOLD START, and TAPS (the quick press of START and SELECT).
  L1 / R1 or LEFT / RIGHT change the tab.
- **Change a button:** UP / DOWN picks the button, A opens the action list. LEFT / RIGHT in the list jump a group:
  NOTHING, SLICES, PADS, PAGES, PLAY AND SAVE, NAVIGATE, KNOBS, LAYER KEY, R36.
- **X** clears a button, **Y** puts this layer back to the defaults, **START** puts everything back.
- **Every change is saved at once** (to `mapping.conf`).

**No conflicts, ever:**
- An action is on one button per layer. Picking one that is already on another button asks to **swap** the two.
- A button you hold to open a layer is **locked** inside that layer (R1 in HOLD R1, L1 in HOLD L1, both in L1 + R1).
- L1 and R1 are the layer keys. Taking that job away first tells you **which layers would go off**, and asks.
- SELECT + START is always the R36 menu; the sticks are always K1-K4.

## MIDI

**Menu > MIDI MAPPING.**

![MIDI mapping](docs/p4_midi.png)

**Plug and play.** Plug a USB MIDI controller in at any time; it is found by itself (checked every 2 seconds) and
the page shows its name. Everything it sends goes to **CHOPPAH's built-in MIDI map** (GLOBAL > MIDI):

| Message | Does |
|---|---|
| notes 48-63 | slices 1-16 |
| notes 64-74 | the pads |
| notes 24-35 | breaks |
| notes 36 / 38 / 42 / 39 | the Slice Map's kick / snare / hat / perc |
| CC 20-23 | K1-K4 |
| CC 24-39 | the FX slots' knobs |
| clock, start, stop | follows the external clock |

**MIDI learn.** To give a note or knob another job: A on **LEARN A NEW ONE**, play the note or move the knob,
then pick the action. A knob can turn K1-K4 directly (**K FOLLOWS THE CC**); a note, or a CC going over 64,
presses its action and lets go with the note off.

- On a learnt one: **A** changes its action, **Y** learns its note or knob again, **X** deletes it.
- Learning one that is already used asks before replacing it. A row tells you when it takes over one of the
  firmware's notes (for example, "INSTEAD OF KICK").
- The page shows the last message in, live. Up to 64 learnt messages.

The controller is read straight from Linux's raw MIDI devices (`/dev/snd/midiC*D*`): no extra libraries.

## Sample editor

**Menu > SAMPLE EDITOR.** Tabs FILES / PACK / EDIT (L1 / R1). Samples come from `ports/choppah/samples` and
`roms/music` (WAV, MP3, FLAC).

- **FILES:** A opens a sample, B goes up a folder, Y switches between samples and music.
- **EDIT:** the break with its start, 15 slice marks and end.
  - UP / DOWN picks a mark, LEFT / RIGHT moves it (hold R1 for x10, L1 for 1 ms steps); left stick slides, right
    stick zooms.
  - A plays the slice, X loops the break, Y snaps the marks to the hits; L2 / R2 undo / redo.
  - SELECT opens the tools: reverse, mute, gain, grid, hits, tempo, x2, /2, one bar, level, fade the edges,
    name, pack quality (22.05 / 16 / 11.025 kHz).
  - START puts the break into the pack; B goes back.
- **PACK:** up to 16 breaks. L2 / R2 move one, Y hears it, X removes it, A edits it. START sends the pack into
  CHOPPAH BOY, which restarts with your breaks first, as CHOPPAH does after a pack install.

## Saves and autosaves

- **8 save slots:** menu > SAVE TO SLOT. A save holds everything: settings, patterns, the pack, the layer
  (the source instrument's complete saved state).
- **Autosaves:** menu > AUTOSAVE: off, every 2, 5, 10 or 15 minutes. One is also made on quit and before every
  load. They are named by date (`AUTOSAVE  TUE 08 DEC 2026  15:42`), never overwrite a slot, and the newest 12 are
  kept.
- **LOAD** lists the slots and the autosaves; loading asks first.
- **Quitting keeps where you were:** the next start carries on from the same state.

## Screen sizes

720x720 is the reference. Other screens get a layout of their own:

| Screen | Layout |
|---|---|
| square and 4:3 (720x720, 640x480) | the square layout, page on top, cheat sheet under it |
| 3:2 and wider (480x320, 1280x720, 1920x1080) | the page at full height, the cheat sheet as a column on the right |
| under 300 pixels (240x240, 320x240) | the original firmware page, sharp, with the cheat sheet over it while a layer is held |

| 1280x720 | 240x240 |
|---|---|
| ![1280x720](docs/p4_1280x720.png) | ![240x240](docs/p4_240x240.png) |

## Files and settings

Everything lives in `ports/choppah/`:

| File | What it is |
|---|---|
| `data/state.bin` | the instrument's saved state: what its firmware remembers between starts |
| `data/saves/slotN.chsave`, `auto_*.chsave` | save slots and autosaves |
| `data/r36.conf` | the port's settings: autosave, cheat sheet, volume, pack quality |
| `data/mapping.conf` | button and MIDI mapping (written by the mapping pages; delete it for the defaults) |
| `samples/` | your WAV / MP3 / FLAC files |
| `log.txt` | the last run's log (audio, pad, MIDI) |
| `pad.conf` | optional pad settings, read by the launcher |

### mapping.conf

Written by the mapping pages; you can also edit it by hand. One line a button:

```
LAYER BUTTON = ACTION
TAP START|SELECT = ACTION
MIDI NOTE|CC CHANNEL NUMBER = ACTION
```

- **Layers:** `PLAY`, `HI` (hold R1), `PADS` (hold L1), `PADS2` (both), `SELECT`, `START`.
- **Buttons:** `A B X Y L1 R1 L2 R2 L3 R3 UP DOWN LEFT RIGHT`.
- **Actions:**
  - `KEY w1`-`w16`: white keys (the slices); `KEY b1`-`b11`: black keys (the pads)
  - `BTN NAME` (held as long as the button) or `PULSE NAME` (one press): `FX SEL TAP MIXER EDIT GLOBAL HOME SAVE ARP SEQ PLAY REC OCT- OCT+`
  - `ENC NAME -|+|~`: turn `SELECT BREAK PRESETS K1 K2 K3 K4` down or up; `~` follows a CC's value
  - `MOD 1` / `MOD 2`: the layer key, only on L1 (`MOD 1`) and R1 (`MOD 2`) in the PLAY layer
  - `MENU`: the R36 menu; `NONE`: nothing
  - `SEL` in front: with SEL held, e.g. `SEL BTN FX`

Examples:

```
PLAY UP = KEY w4
HI L3 = SEL ENC BREAK -
TAP SELECT = PULSE SEL
MIDI NOTE 1 60 = PULSE PLAY
MIDI CC 1 74 = ENC K1 ~
```

### pad.conf

Optional, next to the binary; for handhelds where the buttons come out wrong.

| Setting | Does |
|---|---|
| `CHOPPAH_PAD=native` or `gc` | read the firmware's raw button map, or open the pad as an SDL game controller |
| `CHOPPAH_PAD_DEBUG=1` | log every button and axis to `log.txt` |
| `CHOPPAH_INVERT_LX=1` (`LY`, `RX`, `RY`) | invert a stick axis |
| `CHOPPAH_AXIS_LX=n` (`LY`, `RX`, `RY`) | which joystick axis a stick uses |
| `CHOPPAH_BTN_SOUTH=n` (`EAST NORTH WEST L1 R1 L2 R2 L3 R3 SELECT START UP DOWN LEFT RIGHT`) | a button's raw number |
| `CHOPPAH_DEADZONE=0.2` | the sticks' dead zone (default 0.16) |

## Desktop build and keyboard

The same program runs on Linux and macOS desktops in a resizable window (any size works).

| Key | Button |
|---|---|
| arrows | D-pad |
| Z X A S | B A Y X |
| Q W | L1 R1 |
| 1 2 | L2 R2 |
| 3 4 | L3 R3 |
| Enter | START |
| Backspace or Right Shift | SELECT |
| F H / T G | left stick (K1 / K2) |
| J L / I K | right stick (K3 / K4) |
| Esc | the R36 menu (or back, inside it) |

A game controller works too. Environment settings:

| Variable | Does |
|---|---|
| `CHOPPAH_RES=WxH` | window size (any, to try other screens) |
| `CHOPPAH_FULLSCREEN=1` | full screen |
| `CHOPPAH_DATA=dir` | where state, saves and mapping go (default `./data`) |
| `CHOPPAH_SAMPLES=dir`, `CHOPPAH_MUSIC=dir` | where the sample editor looks |
| `CHOPPAH_MIDI_DEV=/dev/snd/midiC1D0` or `none` | pick a MIDI device, or no MIDI |
| `CHOPPAH_BLOCK=n`, `CHOPPAH_LATENCY=n` | audio buffer and frames kept ahead (512 / 1024) |

## Building

From `r36/`, in a clone with the submodule:

```
git submodule update --init
(cd .. && python3 base/tools/build.py app --host)   # the firmware's generated headers, once
make host        # desktop build: build/choppah.host (needs sdl2-config)
make aarch64     # handheld binary: build/choppah.aarch64
make port        # PortMaster zip: dist/choppah-boy-<version>.zip
make sd SDCARD=/path/to/roms/ports   # copy the port onto an SD card
```

- `make aarch64` cross-compiles with **zig cc** (`pip3 install ziglang`), for glibc 2.29 and the Cortex-A35.
  It needs SDL2's aarch64 headers and `libSDL2.so` in `CROSS=` (`include/`, `lib/`).
- The font header is generated from the firmware's Barlow font with `tools/gen_font.py` (needs Pillow;
  `PY=` picks the Python).
- No dependencies besides SDL2. Audio files are read with dr_wav, dr_mp3 and dr_flac (`third_party/`).

## Test mode

Screenshots and checks without a device or a window:

```
SDL_VIDEODRIVER=dummy CHOPPAH_MIDI_DEV=none CHOPPAH_DATA=/tmp/cb CHOPPAH_RES=720x720 CHOPPAH_SECONDS=6 \
CHOPPAH_SCRIPT="500:down=R2,1500:tap=SELECT,2500:shot=/tmp/home.bmp,4000:menu,5000:shot=/tmp/menu.bmp" \
./build/choppah.host
```

`CHOPPAH_SCRIPT` is a list of `ms:command`: `down=BUTTON`, `up=BUTTON`, `tap=BUTTON`, `stick=n:value`,
`shot=file.bmp`, `menu`, `quit`, `midi=90 3C 7F` (a MIDI message in hex), `editor=...`.
`CHOPPAH_SECONDS` ends the run.

## How it works inside

- `main.c` is a unity build: it includes the firmware's host platform (fm1-base's simulator, which includes
  CHOPPAH's `app.c` and all its pages) and then the port's files.
- The source instrument runs in its own thread, under one mutex; the main loop locks it, reads input and MIDI, draws, unlocks.
  Audio goes through a ring buffer to SDL; underruns are counted in `log.txt`.
- CHOPPAH BOY drives the original instrument core through its keys, buttons and knobs. That is why every
  CHOPPAH feature works and nothing in the engine had to change.
- The pages read CHOPPAH's own state to draw; CHOPPAH's 240x240 screen is still drawn and used on tiny screens.

| File | Does |
|---|---|
| `main.c` | startup, audio, the loop, the instrument thread |
| `input.c` | the pad, the layers, the default map, `mapping.conf`, test mode |
| `midi.c` | USB MIDI in, learnt messages, CHOPPAH's own map |
| `view.c` | the pages, the layouts, the cheat sheet |
| `draw.c` | drawing and the font |
| `menu.c` | the R36 menu |
| `mapping.c` | the button and MIDI mapping pages |
| `editor.c` | the sample editor |
| `bank.c` | building a pack in CHOPPAH's bank format |
| `saves.c` | save slots, autosaves, `r36.conf` |

## Known limits

- Only START and SELECT have separate quick-press actions. Giving one to a button that plays slices would make
  it wait, which costs timing, so it is left out on purpose.
- ARP's PACK tab, EDIT's EVENT and REC items still show CHOPPAH's own screen, scaled. SPLIT and LOOP use HOME's view.
- Bluetooth MIDI and LINK (pairing two FM-1s) need the FM-1's radio, which the PortMaster handheld does not have; use USB MIDI.
- USB MIDI has been tested with simulated messages; a real controller on the R36 still needs a test.

## Credits and licences

- **CHOPPAH** (the FM-1 firmware, `app/`): Laurens Profittlich, [fm1-break-choppah](https://github.com/profikid/fm1-break-choppah), MPL-2.0
- **fm1-base** (the FM-1 platform and its simulator, `base/`): [fm1-base](https://github.com/charlesvestal/fm1-base), MPL-2.0
- **PortMaster port, adaptive layout, sample editor and saves** (`r36/`): Kim Schultz · [@kimschultz.jpg](https://instagram.com/kimschultz.jpg) · [kimschultz.com.br](https://kimschultz.com.br), MPL-2.0
- Barlow Semi Condensed font: SIL Open Font License
- dr_wav, dr_mp3, dr_flac: David Reid, public domain / MIT-0
- SDL2: zlib licence
