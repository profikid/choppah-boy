#!/bin/bash
# PORTMASTER: choppah-boy.zip, choppah-boy.sh
# Native SDL2 CHOPPAH BOY. No firmware runtime or simulator.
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
echo "== CHOPPAH BOY native launcher == $(date)"
echo "CFW=${CFW_NAME} ${CFW_VERSION} device=${DEVICE_NAME} panel=${DISPLAY_WIDTH}x${DISPLAY_HEIGHT}"

export CHOPPAH_HANDHELD=1
export CHOPPAH_DATA="$GAMEDIR/data"
export CHOPPAH_SAMPLES="$GAMEDIR/samples"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
mkdir -p "$CHOPPAH_DATA" "$CHOPPAH_SAMPLES"

$ESUDO chmod +x "$GAMEDIR/$BINARY"
pm_platform_helper "$GAMEDIR/$BINARY"
./"$BINARY"
echo "[launcher] exit $?"
pm_finish
