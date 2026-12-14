# CHOPPAH BOY

CHOPPAH BOY is a native breakbeat instrument for Linux handhelds and desktop SDL2. It owns its UI, input, audio device, sample browser and persistence. The only shared engine implementation is [CHOPPAH SDK](https://github.com/profikid/choppah-sdk).

**There is no FM-1 firmware dependency, firmware simulator, or FM-1 runtime in this repository.** BOY is a native application, not a firmware shell.

## Build

```sh
git clone --recurse-submodules https://github.com/profikid/choppah-boy.git
cd choppah-boy/r36
make host
./build/choppah.host ./samples
```

Requires a C99 compiler and SDL2 development libraries. For a PortMaster AArch64 build, install Zig and the PortMaster SDL2 cross-toolchain, then run `make aarch64 CROSS=/path/to/cross` and `make port`.

Put mono/stereo 16-bit PCM WAV breaks in `r36/samples/`. The native sample reader currently supports PCM WAV; additional codecs and pack import are planned.

## Controls

- Arrow keys: browse samples.
- Enter / controller Back: load selected sample.
- Space / controller Start: play or stop.
- 1–8: trigger slices; release the key to stop the held slice.
- - / =: tempo down/up.
- Escape: quit.
- Controller D-pad + face buttons: trigger slices 1–8; hold R1 for slices 9–16.

This is the native-runtime migration baseline. The SDK-backed playback path and native application shell are in place; the full feature set (FX UI, sequencer, editor, MIDI, saves, and the remaining source instrument workflows) is being ported incrementally. No legacy firmware code is kept as a fallback.

## Licensing

BOY application and SDK integration are MPL-2.0. See [LICENSE](LICENSE).
