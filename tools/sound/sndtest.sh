#!/bin/sh
# tools/sound/sndtest.sh SORTIE [DOSSIER_SON_MAC] [DOSSIER_SON_PC] : construit et lance le test du dorsal de son SDL3
# (tools/sound/sndtest.c) sans haut-parleur : mixage hors ligne écrit en WAV dans SORTIE, puis un essai sur le
# périphérique SDL « dummy ». Les références sont décodées par tools/sound/hxread.py dans SORTIE/ref.
# SORTIE ne doit pas être dans le dépôt.
# EN: tools/sound/sndtest.sh OUTPUT [MAC_SOUND_DIR] [PC_SOUND_DIR]: builds and runs the test of the SDL3 sound
# backend (tools/sound/sndtest.c) without a speaker: offline mix written as WAV in OUTPUT, then a try on the SDL
# "dummy" device. The references are decoded by tools/sound/hxread.py into OUTPUT/ref. OUTPUT must not be in
# the repo.
set -eu
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:?usage : sndtest.sh SORTIE [DOSSIER_SON_MAC] [DOSSIER_SON_PC]}
R3ENV=${R3ENV:-/Volumes/r3env}
MAC=${2:-"$R3ENV/guest-root/Applications/Rayman 3/Data/GAMEDATABIN/World/Sound"}
PC=${3:-$R3ENV/pc/Gamedatabin/World/Sound}
CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
SDL=${SDL:-/opt/homebrew/opt/sdl3}
mkdir -p "$OUT/ref" "$OUT/mac" "$OUT/pc"
# construction : test + dorsal SDL3 (sa partie commune y est incluse par port/sound/sdl3/r3snd_common.c)
# EN: build: test + SDL3 backend (its common part is included there by port/sound/sdl3/r3snd_common.c)
$CC -O2 -Wall -Wextra -I "$ROOT/port" -I "$SDL/include" "$ROOT/tools/sound/sndtest.c" "$ROOT"/port/sound/sdl3/*.c \
    "$ROOT/port/sys/posix/r3_sys_posix.c" \
    -L "$SDL/lib" -Wl,-rpath,"$SDL/lib" -lSDL3 -o "$OUT/sndtest"
# références (décodage de hxread.py / ubiadpcm.c)
# EN: references (decoding by hxread.py / ubiadpcm.c)
ref() { R3_SON="$MAC" python3 "$ROOT/tools/sound/hxread.py" extraire "$1" "$OUT/ref" --filtre "$2" > /dev/null; }
ref FIXE '^RS_HelicoStart01$'
ref FIXE '^RSb_Helico01$'
ref FIXE '^MJ_RmDeath01$'
ref FIXE '^VO_RmSpeWin02$'
ref BALLMAP '^OI_WheelFistCan$'
st=0
echo "=== Mac : $MAC"
"$OUT/sndtest" "$MAC" "$OUT/ref" "$OUT/mac" || st=$((st+$?))
if [ -d "$PC" ]; then
    echo "=== PC : $PC"
    "$OUT/sndtest" "$PC" "$OUT/ref" "$OUT/pc" --pc || st=$((st+$?))
fi
echo "=== périphérique SDL dummy"
SDL_AUDIO_DRIVER=dummy "$OUT/sndtest" "$MAC" - - --dummy || st=$((st+$?))
echo "sndtest : $st échec(s) ; WAV dans $OUT/mac et $OUT/pc"
exit $st
