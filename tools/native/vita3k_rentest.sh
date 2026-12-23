#!/bin/sh
# Lance le banc de rendu (build/rentest_vita/rentest.vpk) dans Vita3K, affiche son journal et recopie l'image dans
# build/rentest_vita/rentest.png. Vita3K doit avoir libshacccg.suprx dans son ur0:data (copié depuis la console).
# Vita3K et son stockage : voir tools/loader/vita3k_ldrtest.sh (pref-path reposé ici avant le lancement).
# EN: Launches the render test bench (build/rentest_vita/rentest.vpk) in Vita3K, prints its log and copies the
# image to build/rentest_vita/rentest.png. Vita3K must have libshacccg.suprx in its ur0:data (copied from the
# console). Vita3K and its storage: see tools/loader/vita3k_ldrtest.sh (pref-path set back here before the
# launch).
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
APP="$HOME/Applications/Vita3K.app/Contents/MacOS/Vita3K"
FS="$HOME/Library/Application Support/Vita3K/rayman3-fs"
G="$HOME/Library/Application Support/Vita3K/Vita3K/config.yml"
TITLE=R3RT00001
D="$FS/ux0/data/r3"
mkdir -p "$D" "$FS/ux0/app/$TITLE"
sed -i '' -e "s|^pref-path:.*|pref-path: \"$FS/\"|" "$G"
rm -rf "$FS/ux0/app/$TITLE"/*; (cd "$FS/ux0/app/$TITLE" && unzip -qo "$R/build/rentest_vita/rentest.vpk")
rm -f "$D/rentest.log" "$D/rentest.png"
# Vita3K rend sur le GPU de l'hôte et ne recopie pas les surfaces dans la mémoire émulée (disable-surface-sync) :
# la relecture de l'image n'y verrait que des zéros. Synchronisation rétablie le temps du banc, valeur remise après.
# EN: Vita3K renders on the host GPU and does not copy surfaces back into emulated memory (disable-surface-sync):
# reading back the image would see only zeros there. Synchronization restored for the duration of the test,
# value put back afterwards.
SYNC=$(grep '^disable-surface-sync:' "$G" | sed 's/.*: *//')
sed -i '' -e 's|^disable-surface-sync:.*|disable-surface-sync: false|' "$G"
trap 'sed -i "" -e "s|^disable-surface-sync:.*|disable-surface-sync: ${SYNC:-true}|" "$G"' EXIT
"$APP" --frontend sdl -r $TITLE > "$R/build/rentest_vita/vita3k.log" 2>&1 &
V=$!
i=0
while [ $i -lt ${RENTEST_VITA_TIMEOUT:-120} ] && ! grep -q TERMINÉ "$D/rentest.log" 2>/dev/null; do
    kill -0 $V 2>/dev/null || { echo "Vita3K s'est arrêté avant la fin (build/rentest_vita/vita3k.log) :"; tail -3 "$R/build/rentest_vita/vita3k.log"; break; }
    sleep 1; i=$((i + 1))
done
kill $V 2>/dev/null || true; wait $V 2>/dev/null || true
cat "$D/rentest.log" 2>/dev/null || { echo "pas de journal (voir build/rentest_vita/vita3k.log)"; exit 1; }
[ -f "$D/rentest.png" ] && cp "$D/rentest.png" "$R/build/rentest_vita/rentest.png" && echo "image : build/rentest_vita/rentest.png"
grep -q TERMINÉ "$D/rentest.log"
