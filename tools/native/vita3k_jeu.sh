#!/bin/sh
# Lance le jeu Vita (build/vita/rayman3.vpk, tools/native/build_vita.sh) dans Vita3K pendant SECONDES (90 par
# défaut) et affiche son journal (ux0:data/rayman3/user/r3.log). tools/native/vita3k_jeu.sh [SECONDES]
# Données : dossier ux0:data/rayman3 réel dans le stockage de Vita3K, dont les entrées (GAMEDATABIN, Videos…) sont
# des liens symboliques vers les données du Mac, en lecture seule ; le dossier user (réglages, sauvegardes, cache
# des nuanceurs, journal) est réel. R3_VITA_DATA : autre dossier de données (ex. installation PC).
# EN: Launches the Vita game (build/vita/rayman3.vpk, tools/native/build_vita.sh) in Vita3K for SECONDS (90 by
# default) and prints its log (ux0:data/rayman3/user/r3.log). tools/native/vita3k_jeu.sh [SECONDS]
# Data: a real ux0:data/rayman3 folder in the Vita3K storage, whose entries (GAMEDATABIN, Videos…) are
# symbolic links to the Mac data, read-only; the user folder (settings, saves, shader cache, log) is real.
# R3_VITA_DATA: other data folder (e.g. PC installation).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
APP="$HOME/Applications/Vita3K.app/Contents/MacOS/Vita3K"
FS="$HOME/Library/Application Support/Vita3K/rayman3-fs"
G="$HOME/Library/Application Support/Vita3K/Vita3K/config.yml"
TITLE=R3PORT001
R3ENV=${R3ENV:-/Volumes/r3env}
SRC=${R3_VITA_DATA:-"$R3ENV/guest-root/Applications/Rayman 3/Data"}
D="$FS/ux0/data/rayman3"
mkdir -p "$D/user" "$FS/ux0/app/$TITLE"
for e in "$SRC"/*; do ln -sfn "$e" "$D/$(basename "$e")"; done
sed -i '' -e "s|^pref-path:.*|pref-path: \"$FS/\"|" "$G"
rm -rf "$FS/ux0/app/$TITLE"/*; (cd "$FS/ux0/app/$TITLE" && unzip -qo "$R/build/vita/rayman3.vpk")
rm -f "$D/user/r3.log"
"$APP" --frontend sdl -r $TITLE > "$R/build/vita/vita3k.log" 2>&1 &
V=$!
i=0
while [ $i -lt "${1:-90}" ]; do
    kill -0 $V 2>/dev/null || { echo "Vita3K s'est arrêté (build/vita/vita3k.log) :"; tail -5 "$R/build/vita/vita3k.log"; break; }
    sleep 1; i=$((i + 1))
done
kill $V 2>/dev/null || true; wait $V 2>/dev/null || true
cat "$D/user/r3.log" 2>/dev/null || echo "pas de journal (voir build/vita/vita3k.log)"
