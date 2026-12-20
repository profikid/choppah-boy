# CHOPPAH BOY 0.8

A live breakbeat instrument for Linux handhelds (PortMaster) and the desktop: a break cut into 16 slices you play from
the gamepad, effect pads, a six-slot FX chain, the split, patterns with a recorder and a session editor, a sample editor
for your own breaks, MIDI, and save slots. CHOPPAH is by Laurens Profittlich; the handheld interface is by
[Kim Schultz](https://kimschultz.com.br). A native SDL2 program; the engine is the
[CHOPPAH SDK](https://github.com/profikid/choppah-sdk).

**[Install it, play it, every button](r36/README.md)** · [Controls on one page](r36/port/choppah/CONTROLS.md) ·
[Releases](https://github.com/profikid/choppah-boy/releases)

## Screens

Photographed in CI from the running program, one for each line of [`r36/tools/screens.txt`](r36/tools/screens.txt).

<!-- BOY_SCREEN_GALLERY_START -->
| | | |
|---|---|---|
| ![HOME: the break, its slices, the pads](docs/imgs/01-home.png)<br>HOME: the break, its slices, the pads | ![A slice held: its own loop](docs/imgs/02-home-slice.png)<br>A slice held: its own loop | ![HOME: SPLIT](docs/imgs/03-split.png)<br>HOME: SPLIT |
| ![HOME: GENERATOR](docs/imgs/04-generator.png)<br>HOME: GENERATOR | ![HOME: LOOP](docs/imgs/05-loop.png)<br>HOME: LOOP | ![FX: the chain](docs/imgs/06-fx.png)<br>FX: the chain |
| ![ARP: effects on the black keys](docs/imgs/07-arp.png)<br>ARP: effects on the black keys | ![SEQ: a recorded pattern](docs/imgs/08-seq.png)<br>SEQ: a recorded pattern | ![EDIT: the session](docs/imgs/09-edit.png)<br>EDIT: the session |
| ![EDIT: one event](docs/imgs/10-edit-event.png)<br>EDIT: one event | ![MIXER](docs/imgs/11-mixer.png)<br>MIXER | ![GLOBAL](docs/imgs/12-global.png)<br>GLOBAL |
| ![SELECT held: the pages](docs/imgs/13-pages.png)<br>SELECT held: the pages | ![The R36 menu](docs/imgs/14-menu.png)<br>The R36 menu | ![BUTTON MAPPING](docs/imgs/15-button-mapping.png)<br>BUTTON MAPPING |
| ![MIDI MAPPING](docs/imgs/16-midi-mapping.png)<br>MIDI MAPPING | ![SAMPLE EDITOR: the files](docs/imgs/17-editor-files.png)<br>SAMPLE EDITOR: the files | ![SAMPLE EDITOR: the cuts](docs/imgs/18-editor.png)<br>SAMPLE EDITOR: the cuts |
<!-- BOY_SCREEN_GALLERY_END -->

## Build

```sh
git clone --recurse-submodules https://github.com/profikid/choppah-boy.git
cd choppah-boy/r36
make host          # needs SDL2, python3 and Pillow
./build/choppah.host
```

`make test` runs the checks, `make port CROSS=/path/to/cross` makes the PortMaster zip
([more](r36/README.md#building)). What is where in the source: [How it works inside](r36/README.md#how-it-works-inside).

## Licence

MPL-2.0, see [LICENSE](LICENSE). Fonts and decoders: [credits](r36/README.md#credits-and-licences).
