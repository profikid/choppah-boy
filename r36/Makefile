# CHOPPAH BOY: PortMaster port and handheld redefinition of CHOPPAH, built around its source firmware.
#
#   make host ENGINE_BACKEND=local  desktop build using the preserved local DSP
#   make host ENGINE_BACKEND=sdk    desktop build against the pinned public SDK
#   make aarch64 ENGINE_BACKEND=... handheld binary (Zig + SDL2 from CROSS)
#   make sdk-aarch64-check           compile the five SDK engine units for AArch64 (not a full app build)
#   make port                        PortMaster zip
#   make sd                          copy the port onto the SD card (SDCARD=...)
#
# Run from r36/. The firmware's generated headers (app/build/gen) come from base/tools/build.py app --host once.

VERSION  := 0.5
ROOT     := ..
BASE     := $(ROOT)/base
APP      := $(ROOT)/app
SDK      := $(ROOT)/sdk
GEN      := build/gen
CROSS    ?= $(ROOT)/../decks4all/cross
SDCARD   ?= /Volumes/STORAGE/games-internal/roms/ports
PY       ?= python3
ZIG      ?= $(shell command -v zig 2>/dev/null || (python3 -c "import ziglang" 2>/dev/null && echo "python3 -m ziglang"))
SDL2_ARM64_ROOT ?= /tmp/sdl2-arm64

ENGINE_BACKEND ?= local
FWFLAGS  := -ffp-contract=off -DPLAT_HOST -DFM1B_BACKUP=1 -DFM1B_BUILD=0x2e10157eu -DFM1B_BLE=1 -DFM1B_BLE_CENTRAL=1
INC      := -I$(BASE)/device -I$(BASE)/include -I$(BASE)/lib -I$(APP) -I$(APP)/build/gen -I$(APP)/dsp -I$(BASE)/host -I$(GEN) -Ithird_party

ifeq ($(ENGINE_BACKEND),sdk)
ifeq ($(wildcard $(SDK)/src/engine/brk.c),)
$(error ENGINE_BACKEND=sdk requires the sdk submodule at $(SDK); run git submodule update --init sdk)
endif
FWFLAGS  += -DCHOPPAH_SDK_BACKEND=1
O2SRC    := $(SDK)/src/engine/adpcm.c $(SDK)/src/engine/brk.c $(SDK)/src/engine/brk_fx.c $(SDK)/src/engine/brk_math.c $(SDK)/src/engine/brk_split.c
# The SDK's namespaced headers must win over the preserved flat compatibility headers in app/dsp.
INC      := -I$(SDK)/include/choppah/engine -I$(SDK)/include $(INC)
else ifeq ($(ENGINE_BACKEND),local)
O2SRC    := $(wildcard $(APP)/dsp/*.c)
else
$(error Unknown ENGINE_BACKEND '$(ENGINE_BACKEND)'; use local or sdk)
endif

O2HOST   := build/o2host-$(ENGINE_BACKEND)
O2ARM    := build/o2arm-$(ENGINE_BACKEND)
BACKEND_STAMP := build/.engine-backend-$(ENGINE_BACKEND)
SRC      := main.c input.c saves.c bank.c draw.c view.c editor.c menu.c
WARN     := -Wall -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -Wno-sign-compare -Wno-missing-field-initializers

.PHONY: host aarch64 sdk-aarch64-check sdk-aarch64-app-check sdk-aarch64-link-check port sd clean font

font: $(GEN)/r36_font.h
$(GEN)/r36_font.h: tools/gen_font.py
	@mkdir -p $(GEN)
	DYLD_LIBRARY_PATH=/opt/homebrew/lib $(PY) tools/gen_font.py $(BASE)/assets/fonts $@

$(BACKEND_STAMP):
	@mkdir -p build
	rm -f build/.engine-backend-*
	touch $@

host: build/choppah.host
build/choppah.host: $(SRC) $(O2SRC) $(GEN)/r36_font.h $(BACKEND_STAMP)
	@mkdir -p $(O2HOST)
	for f in $(O2SRC); do cc -O2 -std=c99 -w $(FWFLAGS) $(INC) -c $$f -o $(O2HOST)/$$(basename $$f .c).o || exit 1; done
	cc -O2 -std=gnu99 $(WARN) $(FWFLAGS) $(INC) $$(sdl2-config --cflags) -o $@ main.c $(O2HOST)/*.o $$(sdl2-config --libs) -lm -lpthread

aarch64: build/choppah.aarch64
build/choppah.aarch64: $(SRC) $(O2SRC) $(GEN)/r36_font.h $(BACKEND_STAMP)
	@test -f $(CROSS)/include/SDL2/SDL.h || { echo "Missing SDL2 headers under $(CROSS)/include/SDL2"; exit 2; }
	@test -f $(CROSS)/lib/libSDL2-2.0.so.0 || { echo "Missing AArch64 PortMaster SDL2 library under $(CROSS)/lib"; exit 2; }
	@ln -sf libSDL2-2.0.so.0 $(CROSS)/lib/libSDL2.so
	@mkdir -p $(O2ARM)
	for f in $(O2SRC); do $(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=c99 -w $(FWFLAGS) $(INC) -c $$f -o $(O2ARM)/$$(basename $$f .c).o || exit 1; done
	$(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=gnu99 $(WARN) $(FWFLAGS) $(INC) \
	  -I$(CROSS)/include -I$(CROSS)/include/SDL2 -D_REENTRANT -o $@ main.c $(O2ARM)/*.o \
	  -L$(CROSS)/lib -lSDL2 -lm -lpthread -s

# Full SDK-backed Boy link against the same SDL2 bundle used by the PortMaster
# consumer build. This is a real executable link, unlike the header-only app check.
sdk-aarch64-link-check:
	@test "$(ENGINE_BACKEND)" = "sdk" || { echo "Use ENGINE_BACKEND=sdk"; exit 2; }
	@test -f $(CROSS)/include/SDL2/SDL.h || { echo "Missing PortMaster SDL2 headers under $(CROSS)/include/SDL2"; exit 2; }
	@test -f $(CROSS)/lib/libSDL2-2.0.so.0 || { echo "Missing PortMaster AArch64 SDL2 library under $(CROSS)/lib"; exit 2; }
	@rm -f build/choppah.aarch64 $(O2ARM)/boy-main.o
	$(MAKE) aarch64 ENGINE_BACKEND=sdk CROSS="$(CROSS)"
	python3 tools/check_aarch64_elf.py build/choppah.aarch64 $(CROSS)/lib/libSDL2-2.0.so.0

# Compile the SDK engine translation units for the handheld target ABI.
# This does not compile Boy app sources or replace the full PortMaster SDL2 link.
sdk-aarch64-check:
	@test "$(ENGINE_BACKEND)" = "sdk" || { echo "Use ENGINE_BACKEND=sdk"; exit 2; }
	@command -v $(firstword $(ZIG)) >/dev/null 2>&1 || { echo "Install Zig or the ziglang Python package"; exit 2; }
	@mkdir -p $(O2ARM)
	@for f in $(O2SRC); do \
	  $(ZIG) cc -target aarch64-linux-gnu -mcpu=cortex_a35 -O2 -std=c99 $(FWFLAGS) $(INC) -c $$f -o $(O2ARM)/$$(basename $$f .c).o || exit 1; \
	done

# Compile Boy's entire unity application translation unit for AArch64.
# This checks app/UI call sites and the SDK context adapter, but does not link SDL2.
sdk-aarch64-app-check:
	@test "$(ENGINE_BACKEND)" = "sdk" || { echo "Use ENGINE_BACKEND=sdk"; exit 2; }
	@command -v $(firstword $(ZIG)) >/dev/null 2>&1 || { echo "Install Zig or the ziglang Python package"; exit 2; }
	@mkdir -p $(O2ARM)
	@test -f $(SDL2_ARM64_ROOT)/usr/include/SDL2/SDL.h || { echo "Missing ARM64 SDL2 headers under $(SDL2_ARM64_ROOT)/usr/include/SDL2"; exit 2; }
	@mkdir -p build/sdk-aarch64-app-check
	$(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=gnu99 $(WARN) $(FWFLAGS) $(INC) -I$(SDL2_ARM64_ROOT)/usr/include/SDL2 -I$(SDL2_ARM64_ROOT)/usr/include -I$(SDL2_ARM64_ROOT)/usr/include/aarch64-linux-gnu -D_REENTRANT -c main.c -o build/sdk-aarch64-app-check/boy-main.o
port: build/choppah.aarch64
	rm -rf build/port && mkdir -p build/port/choppah dist
	cp port/choppah-boy.sh build/port/
	cp build/choppah.aarch64 port/choppah/* build/port/choppah/
	cp $(ROOT)/LICENSE build/port/choppah/LICENSE-CHOPPAH-MPL2.txt
	cp $(BASE)/assets/fonts/Barlow-OFL.txt build/port/choppah/LICENSE-Barlow-OFL.txt
	mkdir -p build/port/choppah/samples
	chmod 755 build/port/choppah-boy.sh build/port/choppah/choppah.aarch64
	cd build/port && rm -f ../../dist/choppah-boy-$(VERSION).zip && zip -qr ../../dist/choppah-boy-$(VERSION).zip choppah-boy.sh choppah
	@ls -l dist/choppah-boy-$(VERSION).zip

sd: port
	cp -X build/port/choppah-boy.sh "$(SDCARD)/"
	mkdir -p "$(SDCARD)/choppah"
	cp -RX build/port/choppah/ "$(SDCARD)/choppah/"
	find "$(SDCARD)/choppah" -name "._*" -delete; rm -f "$(SDCARD)/choppah.sh" "$(SDCARD)/._choppah.sh" "$(SDCARD)/._choppah-boy.sh" "$(SDCARD)/._choppah"; sync

clean:
	rm -rf build dist
