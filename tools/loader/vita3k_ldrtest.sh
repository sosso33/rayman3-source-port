#!/bin/sh
# Lance le banc du chargeur Vita (build/ldrtest_vita/ldrtest.vpk) dans Vita3K et compare ses images à translate.py
# --cible=armv7.   tools/loader/vita3k_ldrtest.sh [--pc] NIVEAU…   (fix : le fixe seul)
# Vita3K : ~/Applications/Vita3K.app ; stockage émulé : ~/Library/Application Support/Vita3K/rayman3-fs (le chemin
# est dans la configuration GLOBALE de Vita3K, pref-path, reposé ici avant chaque lancement). Les données y sont des
# liens symboliques (ux0:data/r3/mac, ux0:data/r3/pc), jamais des copies.
# EN: Launches the Vita loader test bench (build/ldrtest_vita/ldrtest.vpk) in Vita3K and compares its images with
# translate.py --cible=armv7.   tools/loader/vita3k_ldrtest.sh [--pc] LEVEL…   (fix: the fix alone)
# Vita3K: ~/Applications/Vita3K.app; emulated storage: ~/Library/Application Support/Vita3K/rayman3-fs (the path
# is in the GLOBAL configuration of Vita3K, pref-path, set back here before each launch). The data there are
# symbolic links (ux0:data/r3/mac, ux0:data/r3/pc), never copies.
set -e
R=$(cd "$(dirname "$0")/../.." && pwd)
APP="$HOME/Applications/Vita3K.app/Contents/MacOS/Vita3K"
FS="$HOME/Library/Application Support/Vita3K/rayman3-fs"
G="$HOME/Library/Application Support/Vita3K/Vita3K/config.yml"
TITLE=R3LD00001
PC=""; SRC=mac; [ "${1:-}" = "--pc" ] && { PC="-pc "; SRC=pc; shift; }
D="$FS/ux0/data/r3"
mkdir -p "$D" "$FS/ux0/app/$TITLE"
R3ENV=${R3ENV:-/Volumes/r3env}
ln -sfn "$R3ENV/guest-root/Applications/Rayman 3/Data/GAMEDATABIN" "$D/mac"
ln -sfn "$R3ENV/pc/Gamedatabin" "$D/pc"
sed -i '' -e "s|^pref-path:.*|pref-path: \"$FS/\"|" "$G"
rm -rf "$FS/ux0/app/$TITLE"/*; (cd "$FS/ux0/app/$TITLE" && unzip -qo "$R/build/ldrtest_vita/ldrtest.vpk")
: > "$D/ldrtest.txt"
for L in "$@"; do
    if [ "$L" = fix ]; then echo "${PC}ux0:data/r3/$SRC -q -o ux0:data/r3/out_fix.bin" >> "$D/ldrtest.txt"
    else echo "${PC}ux0:data/r3/$SRC $L -q -o ux0:data/r3/out_$L.bin" >> "$D/ldrtest.txt"; fi
done
rm -f "$D/ldrtest.log" "$D"/out_*.bin
"$APP" --frontend sdl -r $TITLE > "$R/build/ldrtest_vita/vita3k.log" 2>&1 &
V=$!
i=0
while [ $i -lt ${LDR_VITA_TIMEOUT:-600} ] && ! grep -q TERMINÉ "$D/ldrtest.log" 2>/dev/null; do
    kill -0 $V 2>/dev/null || { echo "Vita3K s'est arrêté avant la fin (build/ldrtest_vita/vita3k.log) :"; tail -3 "$R/build/ldrtest_vita/vita3k.log"; break; }
    sleep 1; i=$((i + 1))
done
kill $V 2>/dev/null || true; wait $V 2>/dev/null || true
cat "$D/ldrtest.log" 2>/dev/null || { echo "pas de journal (voir build/ldrtest_vita/vita3k.log)"; exit 1; }
# comparaison avec la référence (translate.py --cible=armv7)
# EN: comparison with the reference (translate.py --cible=armv7)
python3 "$R/tools/loader/ldrcompare.py" --cible=armv7 "--images=$D" ${PC:+--pc} -j 2 "$@"
