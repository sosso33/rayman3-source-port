#!/bin/sh
# run.sh SECONDES JOURNAL [VAR=val …] : lance l'exécutable natif (build.sh) sans affichage, avec les données Mac,
# au plus SECONDES secondes, journal limité à 20 Mo (écrit au fil de l eau : awk + fflush, head -c gardait tout en mémoire tampon) ; le processus est toujours arrêté à la fin (kill -9).
# Arguments du jeu : R3_ARGS (ex. R3_ARGS=-level:intro_10). Variables utiles : R3_TRACE_FILES=1, R3_RENDER_STATS=1, R3_SOUND_STATS=1.
# EN: run.sh SECONDS LOG [VAR=val …]: runs the native executable (build.sh) without display, with the Mac data,
# at most SECONDS seconds, log limited to 20 MB (written as it goes: awk + fflush, head -c kept everything
# buffered); the process is always stopped at the end (kill -9).
# Game arguments: R3_ARGS (e.g. R3_ARGS=-level:intro_10). Useful variables: R3_TRACE_FILES=1,
# R3_RENDER_STATS=1, R3_SOUND_STATS=1.
set -u
S=${1:-30}; LOG=${2:-/dev/stdout}; shift 2 2>/dev/null || true
O=${R3_NATIVE_OUT:-${TMPDIR:-/tmp}/r3_native}
R3ENV=${R3ENV:-/Volumes/r3env}
export R3_DATA_DIR=${R3_DATA_DIR:-"$R3ENV/guest-root/Applications/Rayman 3/Data"}
export R3_USER_DIR=${R3_USER_DIR:-"$O/user"}
export SDL_VIDEO_DRIVER=${SDL_VIDEO_DRIVER:-dummy}
export SDL_AUDIO_DRIVER=${SDL_AUDIO_DRIVER:-dummy}   # pas de son sur les haut-parleurs par défaut
mkdir -p "$R3_USER_DIR"
# numéro du processus du jeu noté par le lancement lui-même (pgrep -n visait le plus récent : avec des lancements en
# parallèle, les autres n'étaient jamais arrêtés)
# EN: game process number noted by the launch itself (pgrep -n targeted the most recent one: with parallel
# launches, the others were never stopped)
PF=$(mktemp "${TMPDIR:-/tmp}/r3run.XXXXXX")
{ env "$@" "$O/r3" ${R3_ARGS:-} 2>&1 & echo $! > "$PF"; wait; } | awk -v m=20000000 '{n+=length($0)+1; if (n > m) exit; print; fflush()}' > "$LOG" &
sleep 1
PID=$(cat "$PF"); rm -f "$PF"
i=0
while [ $i -lt "$S" ] && kill -0 "$PID" 2>/dev/null; do sleep 1; i=$((i + 1)); done
if kill -0 "$PID" 2>/dev/null; then kill -9 "$PID" 2>/dev/null; echo "stopped after $S s"; else wait; echo "done"; fi
