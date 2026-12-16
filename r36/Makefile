# CHOPPAH BOY: native SDL2 / PortMaster application. Engine and DSP come only from CHOPPAH SDK.
# No external firmware sources, simulator, generated headers or compatibility API.
VERSION := 0.6
ROOT := ..
SDK := $(ROOT)/sdk
CROSS ?= $(ROOT)/../decks4all/cross
SDCARD ?= /Volumes/STORAGE/games-internal/roms/ports
ZIG ?= $(shell command -v zig 2>/dev/null || (python3 -c "import ziglang" 2>/dev/null && echo "python3 -m ziglang"))
CC ?= cc
WARN := -Wall -Wextra -Wno-unused-parameter
SDK_SRC := \
  $(SDK)/src/engine/adpcm.c \
  $(SDK)/src/engine/brk.c \
  $(SDK)/src/engine/brk_render.c \
  $(SDK)/src/engine/brk_pad.c \
  $(SDK)/src/engine/brk_modifier.c \
  $(SDK)/src/engine/brk_voice.c \
  $(SDK)/src/engine/brk_scheduler.c \
  $(SDK)/src/engine/brk_scratch.c \
  $(SDK)/src/engine/brk_generator.c \
  $(SDK)/src/engine/brk_context.c \
  $(SDK)/src/engine/brk_handoff.c \
  $(SDK)/src/engine/brk_voice_render.c \
  $(SDK)/src/engine/brk_layer_render.c \
  $(SDK)/src/engine/brk_layer_api.c \
  $(SDK)/src/engine/brk_defaults.c \
  $(SDK)/src/engine/brk_fx.c \
  $(SDK)/src/engine/brk_fx_chain.c \
  $(SDK)/src/engine/brk_fx_context.c \
  $(SDK)/src/engine/brk_fx_render.c \
  $(SDK)/src/engine/brk_fx_slot_config.c \
  $(SDK)/src/engine/brk_fx_modulation.c \
  $(SDK)/src/engine/brk_fx_delay.c \
  $(SDK)/src/engine/brk_fx_reverb.c \
  $(SDK)/src/engine/brk_fx_presets.c \
  $(SDK)/src/engine/brk_fx_filter.c \
  $(SDK)/src/engine/brk_fx_defaults.c \
  $(SDK)/src/engine/brk_math.c \
  $(SDK)/src/engine/brk_split.c
SDK_FLAGS := -DCHOPPAH_NO_LEGACY_DEFAULT_CONTEXT=1 -I$(SDK)/include
BOY_IMPL := app/sample_browser.inc app/audio_callback.inc app/ui_render.inc app/fx_setup.inc app/session_recording.inc app/fx_controls.inc app/midi.inc app/sequencer.inc app/input.inc app/controller.inc app/self_tests.inc
SDL_CFLAGS := $(shell pkg-config --cflags sdl2 2>/dev/null)
SDL_LIBS := $(shell pkg-config --libs sdl2 2>/dev/null)
.PHONY: host aarch64 port sd clean sdk-native-smoke sdk-manifest-check sdk-audit audio-regression
sdk-audit: audit_native_dependencies.py
	python3 audit_native_dependencies.py

sdk-manifest-check: check_sdk_manifest.py Makefile
	python3 check_sdk_manifest.py

host: sdk-audit sdk-manifest-check build/choppah.host
build/choppah.host: native_main.c $(BOY_IMPL) $(SDK_SRC)
	@mkdir -p build
	$(CC) -O2 -std=c99 $(WARN) $(SDK_FLAGS) $(SDL_CFLAGS) -o $@ native_main.c $(SDK_SRC) $(SDL_LIBS) -lm -lpthread
	@! nm -a $@ | grep -E "default_context|fx_engine" || { echo "legacy singleton state found in BOY"; exit 1; }

aarch64: sdk-audit sdk-manifest-check build/choppah.aarch64
build/choppah.aarch64: native_main.c $(BOY_IMPL) $(SDK_SRC)
	@test -n "$(ZIG)" || { echo "Install Zig or ziglang"; exit 2; }
	@test -f "$(CROSS)/include/SDL2/SDL.h" || { echo "Missing PortMaster SDL2 headers under $(CROSS)/include/SDL2"; exit 2; }
	@test -f "$(CROSS)/lib/libSDL2-2.0.so.0" || { echo "Missing PortMaster AArch64 SDL2 library under $(CROSS)/lib"; exit 2; }
	@ln -sf libSDL2-2.0.so.0 "$(CROSS)/lib/libSDL2.so"
	@mkdir -p build
	$(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=c99 $(WARN) $(SDK_FLAGS) -I$(CROSS)/include -I$(CROSS)/include/SDL2 -D_REENTRANT -o $@ native_main.c $(SDK_SRC) -L$(CROSS)/lib -lSDL2 -lm -lpthread -s

sdk-native-smoke: sdk-audit sdk-manifest-check build/sdk-native-smoke
	./build/sdk-native-smoke

audio-regression: sdk-audit sdk-manifest-check build/audio-regression
	./build/audio-regression
build/sdk-native-smoke: sdk_native_smoke.c $(SDK_SRC)
	@mkdir -p build
	$(CC) -O2 -std=c99 -Wall -Wextra $(SDK_FLAGS) -o $@ sdk_native_smoke.c $(SDK_SRC) -lm
	@! nm -a $@ | grep -E "default_context|fx_engine" || { echo "legacy singleton state found"; exit 1; }

build/audio-regression: audio_regression.c $(SDK_SRC)
	@mkdir -p build
	$(CC) -O2 -std=c99 $(WARN) $(SDK_FLAGS) -o $@ audio_regression.c $(SDK_SRC) -lm
	@! nm -a $@ | grep -E "default_context|fx_engine" || { echo "legacy singleton state found"; exit 1; }

port: build/choppah.aarch64
	rm -rf build/port && mkdir -p build/port/choppah dist
	cp port/choppah-boy.sh build/port/
	cp build/choppah.aarch64 port/choppah/CONTROLS.md port/choppah/CREDITS.txt port/choppah/port.json build/port/choppah/
	cp $(ROOT)/LICENSE build/port/choppah/LICENSE-CHOPPAH-MPL2.txt
	mkdir -p build/port/choppah/samples
	chmod 755 build/port/choppah-boy.sh build/port/choppah/choppah.aarch64
	cd build/port && rm -f ../../dist/choppah-boy-$(VERSION).zip && zip -qr ../../dist/choppah-boy-$(VERSION).zip choppah-boy.sh choppah
	@ls -l dist/choppah-boy-$(VERSION).zip
sd: port
	cp -X build/port/choppah-boy.sh "$(SDCARD)/"
	mkdir -p "$(SDCARD)/choppah"
	cp -RX build/port/choppah/ "$(SDCARD)/choppah/"
	find "$(SDCARD)/choppah" -name "._*" -delete; sync
clean:
	rm -rf build dist
