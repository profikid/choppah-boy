#!/bin/bash
# PORTMASTER: choppah-boy.zip, choppah-boy.sh
# CHOPPAH BOY -- PortMaster port and handheld redefinition of Laurens Profittlich's CHOPPAH instrument.
# Port by Kim Schultz -- @kimschultz.jpg -- kimschultz.com.br.
XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}
if [ -d "/opt/system/Tools/PortMaster/" ]; then controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then controlfolder="$XDG_DATA_HOME/PortMaster"
else controlfolder="/roms/ports/PortMaster"; fi
source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/choppah"
BINARY="choppah.${DEVICE_ARCH}"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
echo "== CHOPPAH BOY launcher == $(date)"
echo "CFW=${CFW_NAME} ${CFW_VERSION} device=${DEVICE_NAME} panel=${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

# The pad by PHYSICAL position from the firmware's own map (A = east, B = south, X = north, Y = west).
for p in SOUTH EAST NORTH WEST SELECT START DPAD_UP:UP DPAD_DOWN:DOWN DPAD_LEFT:LEFT DPAD_RIGHT:RIGHT TL:L1 TR:R1 TL2:L2 TR2:R2 THUMBL:L3 THUMBR:R3; do
  src="${p%%:*}"; dst="${p#*:}"
  v="$(eval echo "\${DEVICE_BTN_${src}:-}")"
  [ -n "$v" ] && export "CHOPPAH_BTN_${dst}=$v"
done
[ -f "$GAMEDIR/pad.conf" ] && { set -a; . "$GAMEDIR/pad.conf"; set +a; }

export CHOPPAH_HANDHELD=1
export CHOPPAH_DATA="$GAMEDIR/data"
export CHOPPAH_SAMPLES="$GAMEDIR/samples"
export CHOPPAH_MUSIC="${CHOPPAH_MUSIC:-/$directory/music}"
mkdir -p "$CHOPPAH_DATA" "$CHOPPAH_SAMPLES"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

$ESUDO chmod +x "$GAMEDIR/$BINARY"
# No gptokeyb: SELECT+START is reserved for the R36 menu. Quit from there (hold SELECT).
pm_platform_helper "$GAMEDIR/$BINARY"
./"$BINARY"
echo "[launcher] exit $?"
pm_finish
