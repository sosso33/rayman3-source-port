#!/bin/sh
# convert_films.sh SORTIE DOSSIER_HD [DOSSIER_PC] [DOSSIER_MAC] [DOSSIER_XBOX] : films du jeu pour la PS Vita (décodage matériel
# de l'image par SceAvPlayer), lus aussi par le dorsal ffmpeg (Mac).
#   - image : SORTIE/<nom>.mp4, H.264 Baseline 3.1 (le décodeur de la console ne démarre pas sur du Main avec images
#             B, que Vita3K accepte ; R3_X264_PROFILE pour un autre profil), sans son, 30 images/s ;
#   - son   : SORTIE/<nom>_<n>.ogg (Ogg Vorbis, langue n = piste n − 1 du .bik, numérotation des .smil du Mac) pour
#             les films à plusieurs langues, SORTIE/<nom>.ogg sinon.
# Côtés multiples de 16 (pas de lignes de bourrage à deviner au décodage) ; 16:9 noté dans le fichier (setdar).
# Sources, par ordre de préférence : version HD (DOSSIER_HD, .bik 1280×720, réduits à 960×544), Xbox 2003
# (DOSSIER_XBOX, dossier videos : .xmv WMV2 640×480 gardés tels quels, son PCM ; 9 films que la HD n'a pas),
# PC (DOSSIER_PC, .bik 320×400 dont l'image 4:3 de 320×300 au centre, agrandie à 640×480), Mac (DOSSIER_MAC :
# feral.mov, zonic.mov, propres au Mac). Un film vient entier d'une source (montages différents : balloon fait 879
# images sur Xbox, 917 sur PC). ffmpeg finit la lecture d'un .xmv par « Input/output error » : sans effet. Les fichiers produits sont des données du jeu : jamais dans le dépôt.
# Variables : R3_CRF (qualité x264, 20 par défaut), R3_OGG_Q (qualité Vorbis, 5 par défaut), JOBS (films en parallèle).
# EN: convert_films.sh OUTPUT HD_DIR [PC_DIR] [MAC_DIR] [XBOX_DIR]: movies of the game for the PS Vita (hardware
# decoding of the picture by SceAvPlayer), also read by the ffmpeg backend (Mac).
# - picture: OUTPUT/<nom>.mp4, H.264 Baseline 3.1 (the console decoder does not start on Main with B-frames,
# which Vita3K accepts; R3_X264_PROFILE for another profile), without sound, 30 frames/s;
# - sound  : OUTPUT/<nom>_<n>.ogg (Ogg Vorbis, language n = track n − 1 of the .bik, numbering of the Mac .smil)
# for movies with several languages, OUTPUT/<nom>.ogg otherwise.
# Sides multiple of 16 (no padding lines to guess at decoding); 16:9 noted in the file (setdar).
# Sources, in order of preference: HD version (HD_DIR, 1280×720 .bik, reduced to 960×544), Xbox 2003
# (XBOX_DIR, videos folder: 640×480 WMV2 .xmv kept as is, PCM sound; 9 movies that HD does not have), PC
# (PC_DIR, 320×400 .bik of which the 320×300 4:3 picture in the center, upscaled to 640×480), Mac (MAC_DIR:
# feral.mov, zonic.mov, Mac-specific). A movie comes entirely from one source (different edits: balloon has 879
# frames on Xbox, 917 on PC). ffmpeg ends the reading of an .xmv with "Input/output error": no effect. The files
# produced are game data: never in the repo.
# Variables: R3_CRF (x264 quality, 20 by default), R3_OGG_Q (Vorbis quality, 5 by default), JOBS (movies in
# parallel).
set -eu
[ $# -ge 2 ] || { echo "usage : $0 SORTIE DOSSIER_HD [DOSSIER_PC] [DOSSIER_MAC] [DOSSIER_XBOX]"; exit 2; }
OUT=$1 HD=$2 PC=${3:-} MAC=${4:-} XB=${5:-}
CRF=${R3_CRF:-20} OGGQ=${R3_OGG_Q:-5}
mkdir -p "$OUT"
X264="-c:v libx264 -profile:v ${R3_X264_PROFILE:-baseline} -level 3.1 -preset slow -crf $CRF -pix_fmt yuv420p -r 30 -movflags +faststart"

# chemin du fichier nom.ext du dossier d, casse ignorée (vide si absent)
# EN: path of the file nom.ext of folder d, case ignored (empty if absent)
find_ci() { [ -n "$1" ] && [ -d "$1" ] && find "$1" -maxdepth 1 -type f -iname "$2" ! -name '._*' | head -1 || true; }

convert() {   # source, nom, filtre d'image
    src=$1 name=$2 vf=$3
    n=$(ffprobe -v error -select_streams a -show_entries stream=index -of csv=p=0 "$src" | wc -l | tr -d ' ')
    ffmpeg -v error -y -i "$src" -map 0:v:0 -an -vf "$vf" $X264 "$OUT/$name.mp4"
    if [ "$n" -gt 1 ]; then
        k=0
        while [ $k -lt "$n" ]; do
            ffmpeg -v error -y -i "$src" -map 0:a:$k -vn -c:a libvorbis -q:a "$OGGQ" "$OUT/${name}_$((k + 1)).ogg"
            k=$((k + 1))
        done
    elif [ "$n" -eq 1 ]; then
        ffmpeg -v error -y -i "$src" -map 0:a:0 -vn -c:a libvorbis -q:a "$OGGQ" "$OUT/$name.ogg"
    fi
    echo "$name : $(basename "$src"), $n piste(s) de son"
}

FILMS="ubi trailer intro fact22 kna60 menu10 menu20 menu30 mount4x outro swamp51 balloon brkplier bulb crzplier
       hammer harry james satyr toilet"
for f in $FILMS; do
    s=$(find_ci "$HD" "$f.bik")
    if [ -n "$s" ]; then
        convert "$s" "$f" "scale=960:544:flags=lanczos,setdar=16/9" &
    elif s=$(find_ci "$XB" "$f.xmv") && [ -n "$s" ]; then
        convert "$s" "$f" "setsar=1" &
    elif s=$(find_ci "$PC" "$f.bik") && [ -n "$s" ]; then
        convert "$s" "$f" "crop=320:300:0:50,scale=640:480:flags=lanczos,setsar=1" &
    else
        echo "$f : aucune source"
    fi
    while [ "$(jobs -p | wc -l)" -ge "${JOBS:-4}" ]; do sleep 1; done
done
for f in feral zonic; do
    s=$(find_ci "$MAC" "$f.mov")
    [ -n "$s" ] && case $f in
        feral) convert "$s" "$f" "scale=960:544:flags=lanczos,setdar=16/9" & ;;
        *) convert "$s" "$f" "scale=320:240:flags=lanczos,setsar=1" & ;;
    esac
done
wait
du -sh "$OUT" | sed 's/^/total : /'
