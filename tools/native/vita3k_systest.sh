#!/bin/sh
# Lance le banc de la couche système (build/systest_vita/systest.vpk) dans Vita3K et affiche son journal.
# Vita3K et son stockage : voir tools/loader/vita3k_ldrtest.sh (pref-path reposé ici avant le lancement).
# EN: Launches the test bench of the system layer (build/systest_vita/systest.vpk) in Vita3K and prints its log.
# Vita3K and its storage: see tools/loader/vita3k_ldrtest.sh (pref-path set back here before the launch).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
APP="$HOME/Applications/Vita3K.app/Contents/MacOS/Vita3K"
FS="$HOME/Library/Application Support/Vita3K/rayman3-fs"
G="$HOME/Library/Application Support/Vita3K/Vita3K/config.yml"
TITLE=R3ST00001
D="$FS/ux0/data/r3"
mkdir -p "$D" "$FS/ux0/app/$TITLE"
sed -i '' -e "s|^pref-path:.*|pref-path: \"$FS/\"|" "$G"
rm -rf "$FS/ux0/app/$TITLE"/*; (cd "$FS/ux0/app/$TITLE" && unzip -qo "$R/build/systest_vita/systest.vpk")
rm -f "$D/systest.log"
"$APP" --frontend sdl -r $TITLE > "$R/build/systest_vita/vita3k.log" 2>&1 &
V=$!
i=0
while [ $i -lt ${SYSTEST_VITA_TIMEOUT:-120} ] && ! grep -q TERMINÉ "$D/systest.log" 2>/dev/null; do
    kill -0 $V 2>/dev/null || { echo "Vita3K s'est arrêté avant la fin (build/systest_vita/vita3k.log) :"; tail -3 "$R/build/systest_vita/vita3k.log"; break; }
    sleep 1; i=$((i + 1))
done
kill $V 2>/dev/null || true; wait $V 2>/dev/null || true
cat "$D/systest.log" 2>/dev/null || { echo "pas de journal (voir build/systest_vita/vita3k.log)"; exit 1; }
grep -q "TERMINÉ : .* 0 échec" "$D/systest.log"
