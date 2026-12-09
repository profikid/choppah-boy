# CHOPPAH BOY: PortMaster port and handheld redefinition of CHOPPAH, built around its source firmware.
#
#   make host       desktop build      build/choppah.host       (Homebrew / distro SDL2: sdl2-config)
#   make aarch64    handheld binary    build/choppah.aarch64    (zig cc, glibc 2.29, SDL2 from CROSS)
#   make port       PortMaster zip     dist/choppah-boy-<v>.zip
#   make sd         copy the port onto the SD card (SDCARD=...)
#
# Run from r36/. The firmware's generated headers (app/build/gen) come from `base/tools/build.py app --host` once.

VERSION  := 0.5
ROOT     := ..
BASE     := $(ROOT)/base
APP      := $(ROOT)/app
GEN      := build/gen
CROSS    ?= $(ROOT)/../decks4all/cross
SDCARD   ?= /Volumes/STORAGE/games-internal/roms/ports
PY       ?= python3
ZIG      ?= $(shell command -v zig 2>/dev/null || (python3 -c "import ziglang" 2>/dev/null && echo "python3 -m ziglang"))

FWFLAGS  := -ffp-contract=off -DPLAT_HOST -DFM1B_BACKUP=1 -DFM1B_BUILD=0x2e10157eu -DFM1B_BLE=1 -DFM1B_BLE_CENTRAL=1
INC      := -I$(BASE)/device -I$(BASE)/include -I$(BASE)/lib -I$(APP) -I$(APP)/build/gen -I$(APP)/dsp -I$(BASE)/host -I$(GEN) -Ithird_party
O2SRC    := $(wildcard $(APP)/dsp/*.c)
SRC      := main.c input.c saves.c bank.c draw.c view.c editor.c menu.c
WARN     := -Wall -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -Wno-sign-compare -Wno-missing-field-initializers

.PHONY: host aarch64 port sd clean font

font: $(GEN)/r36_font.h
$(GEN)/r36_font.h: tools/gen_font.py
	@mkdir -p $(GEN)
	DYLD_LIBRARY_PATH=/opt/homebrew/lib $(PY) tools/gen_font.py $(BASE)/assets/fonts $@

host: build/choppah.host
build/choppah.host: $(SRC) $(O2SRC) $(GEN)/r36_font.h
	@mkdir -p build/o2host
	for f in $(O2SRC); do cc -O2 -std=c99 -w $(FWFLAGS) $(INC) -c $$f -o build/o2host/$$(basename $$f .c).o || exit 1; done
	cc -O2 -std=gnu99 $(WARN) $(FWFLAGS) $(INC) $$(sdl2-config --cflags) -o $@ main.c build/o2host/*.o $$(sdl2-config --libs) -lm -lpthread

aarch64: build/choppah.aarch64
build/choppah.aarch64: $(SRC) $(O2SRC) $(GEN)/r36_font.h
	@mkdir -p build/o2arm
	for f in $(O2SRC); do $(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=c99 -w $(FWFLAGS) $(INC) -c $$f -o build/o2arm/$$(basename $$f .c).o || exit 1; done
	$(ZIG) cc -target aarch64-linux-gnu.2.29 -mcpu=cortex_a35 -O2 -std=gnu99 $(WARN) $(FWFLAGS) $(INC) \
	  -I$(CROSS)/include -I$(CROSS)/include/SDL2 -D_REENTRANT -o $@ main.c build/o2arm/*.o \
	  -L$(CROSS)/lib -lSDL2 -lm -lpthread -s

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
