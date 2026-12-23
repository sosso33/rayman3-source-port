#!/bin/sh
# run.sh DONNÉES [OPTIONS DU JEU] : lance build/macos/r3 dans une fenêtre. DONNÉES (ou R3_DATA_DIR) : dossier « Data »
# d'une installation Mac, ou dossier d'une installation PC ; il doit contenir GAMEDATABIN. Options : ./run.sh --help.
# EN: run.sh DATA [GAME OPTIONS]: runs build/macos/r3 in a window. DATA (or R3_DATA_DIR): "Data" folder of a Mac
# installation, or folder of a PC installation; it must contain GAMEDATABIN. Options: ./run.sh --help.
set -eu
EXE=${R3_EXE:-$(cd "$(dirname "$0")" && pwd)/build/macos/r3}
[ -x "$EXE" ] || { echo "$EXE not found: run ./build.sh first"; exit 1; }
case "${1:-}" in -h|--help) exec "$EXE" --help ;; esac
if [ $# -gt 0 ] && [ -d "$1" ]; then R3_DATA_DIR=$(cd "$1" && pwd); shift; fi
[ -n "${R3_DATA_DIR:-}" ] || { echo "usage: ./run.sh PATH_TO_GAME_DATA [--set Key=Value]..."; exit 2; }
[ -n "$(find -L "$R3_DATA_DIR" -maxdepth 1 -iname gamedatabin -type d 2>/dev/null)" ] ||
    { echo "no GAMEDATABIN folder in: $R3_DATA_DIR"; exit 1; }
export R3_DATA_DIR
exec "$EXE" "$@"
