# CHOPPAH BOY — controls (0.7)

CHOPPAH by Laurens Profittlich (github.com/profikid/choppah-boy, MPL-2.0). Interface and R36 port: Kim Schultz · @kimschultz.jpg · kimschultz.com.br.
Bug reports: Instagram @kimschultz.jpg.

The cheat sheet at the bottom of the screen always shows what each button does in the layer you are holding.

## How the buttons work

- Slices and pads sound the moment you press them (no button that plays ever waits to see if it is a hold).
- START and SELECT are the only tap-or-hold buttons: hold one and its layer is on at once; let go quickly
  (under a quarter second, nothing else pressed) and it does its tap.
- L2 is SEL (CHOPPAH's shift) in every layer, so all of CHOPPAH's SEL combinations work.
- The sticks are always K1-K4 (left: K1 left/right, K2 up/down; right: K3, K4). Hold a slice or a pad and turn
  them to tune it. The PLAY panel shows the two live stick circles; their dots follow the sticks and spring back to
  centre on release. With SELECT held the left stick is the volume.
- SELECT + START held together: the R36 menu.

## PLAY (nothing held)

The **PLAY** panel shows the two live stick circles above the compact button footer; the panel under the sticks is the
HIGHWAY session road. Their dots follow the sticks and spring back to centre on release.


| Button | |
|---|---|
| D-pad LEFT UP RIGHT DOWN | slices 1-4 |
| Y X A B | slices 5-8 |
| hold R1 + the same | slices 9-16 |
| hold L1 + the same | pads R8 R16 R32 REV GLT HLF STP GAT |
| hold L1 + R1 + LEFT UP RIGHT | pads RND FLT DUB |
| R2 | PLAY / STOP |
| L2 | SEL |
| L3 / R3 (click the sticks) | the break - / + |
| START tap | REC |
| SELECT tap | the next item (CHOPPAH's SELECT) |

## Hold SELECT: PAGES

| Button | |
|---|---|
| Y X A B | HOME, FX, ARP, SEQ |
| UP LEFT RIGHT DOWN | EDIT, TAP, MIXER, GLOBAL |
| (a page's button again) | its next part |
| L1 / R1 | OCT - / OCT + |
| left stick | volume |
| START | the R36 menu |

## Hold START: NAVIGATE

| Button | |
|---|---|
| UP / DOWN | walk up / down the page's items |
| LEFT / RIGHT | PRESETS - / + |
| Y | tap tempo |
| X | SAVE |
| A | UNDO / REDO |
| B | FX slot on / off (CHOPPAH's SEL + FX) |
| L3 / R3 | pattern - / + |
| SELECT | the R36 menu |

## HIGHWAY (EDIT's session road)

Open EDIT from the PAGES layer, then hold **SELECT + L2** and press **UP**. HIGHWAY shows the recorded session as a
full-screen perspective road: slices become lanes, pads become gates, and held events keep their duration. SELECT zooms
from the whole session toward the current window. With SEL held, SELECT walks the window. Press EDIT again to return to
SESSION.

## The R36 menu (SELECT + START)

RESUME · SAVE TO SLOT (8 slots) · LOAD (slots and autosaves) · SAMPLE EDITOR ·
RECORD TO WAV (again: stop; into `data/recordings/`) · BUTTON MAPPING · MIDI MAPPING ·
AUTOSAVE (off, 2, 5, 10, 15 min) ·
CHEAT SHEET (always, or only while holding a layer) · VOLUME · QUIT. CHOPPAH keeps playing under it.
D-pad to move, A to pick, LEFT / RIGHT to change, B back.

Autosaves never overwrite your slots: they are named like `AUTOSAVE  TUE 08 DEC 2026  15:42`, the newest 12 kept.
One is made on quit and before every load. Quitting also keeps where you were: the next start carries on.

## Button mapping (menu > BUTTON MAPPING)

Every layer has its own tab: PLAY, HOLD R1, HOLD L1, L1 + R1, HOLD SELECT, HOLD START, and TAPS (a quick press of
START or SELECT). L1 / R1 (or LEFT / RIGHT) change the tab, UP / DOWN pick a button, A opens the action list
(LEFT / RIGHT jump a group: slices, pads, pages, play and save, navigate, knobs, layer key, R36), X clears it,
Y puts the layer back as it came, START puts everything back. Every change is saved at once.

No conflicts are kept:
- an action is on one button a layer: picking one that is on another button asks to swap the two;
- a button held to open a layer does nothing else in it (shown locked);
- L1 and R1 open the layers; taking that away first tells you which layers go off;
- SELECT + START is always the R36 menu (nothing can take it). The sticks are always K1-K4.

## MIDI mapping (menu > MIDI MAPPING)

Plug a USB MIDI controller in (any time: it is found by itself). Everything it sends goes to CHOPPAH's own MIDI map
as on the FM-1 (GLOBAL > MIDI: slices on notes 48-63, pads 64-74, K1-K4 on CC 20-23, the clock, start / stop).
To give a note or a knob another job: A on LEARN A NEW ONE, play the note or move the knob, pick the action.
A knob can turn K1-K4 (K FOLLOWS THE CC). On a learnt one: A changes its action, Y learns its note / knob again,
X deletes it. Learning one that is already used asks first. The page shows the last message in, live.

## Other screens

720x720 is the reference. 3:2 and wider screens get the cheat sheet as a column on the right; screens under 300
pixels show the page at a glance (the break, its slices, the four knobs), the cheat sheet over it while a layer is held.

## Sample editor (menu > SAMPLE EDITOR)

Tabs FILES / PACK / EDIT (L1 / R1). Samples come from `ports/choppah/samples` and `roms/music` (WAV, MP3, FLAC).

- FILES: A opens a sample, B goes up a folder.
- EDIT: UP/DOWN picks a marker (start, 15 slice marks, end), LEFT/RIGHT moves it (hold R1 x10, L1 = 1 ms steps),
  left stick slides it, right stick zooms. A plays the slice, X loops the break, Y snaps marks to the hits,
  L2 / R2 undo / redo, SELECT the tools (reverse, mute, gain, grid, hits, tempo, x2, /2, one bar, level, fade,
  name, pack quality), START puts the break into the pack, B goes back.
- PACK: up to 16 breaks; L2 / R2 move one, Y hears it, X removes it, START sends the pack into CHOPPAH
  (it restarts with your breaks, as an FM-1 does after a pack install).

## Files

`ports/choppah/data/`: `state.bin` (what CHOPPAH remembers), `state-0.5.bin` (0.5's, kept
once), `recordings/`, `saves/` (`slotN.chsave`, `auto_*.chsave`), `r36.conf`,
`mapping.conf` (written by the mapping pages; "LAYER BUTTON = ACTION" and "MIDI NOTE|CC CHANNEL NUMBER = ACTION"
lines; delete it for the defaults). `log.txt` next to the binary. `pad.conf` (optional): `CHOPPAH_PAD=native|gc`,
`CHOPPAH_PAD_DEBUG=1`, `CHOPPAH_INVERT_LY=1`, `CHOPPAH_DEADZONE=0.2`.
