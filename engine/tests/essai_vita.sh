#!/bin/sh
# Exécute le vrai programme Vita sur PC (Linux, OSMesa). Usage : essai_vita.sh AMALGA.PAK [dossier] [options de g++]
# SONS=/chemin/SONS.PAK : avec le son, enregistré dans son.wav.
set -e
PAK=$(realpath "$1"); D=${2:-/tmp/essai_vita}; shift; [ $# -gt 0 ] && shift
E=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$D"; cd "$D"; rm -f journal.txt photo_*.ppm son.wav SONS.PAK; ln -sf "$PAK" AMALGA.PAK
[ -n "$SONS" ] && ln -sf "$(realpath "$SONS")" SONS.PAK
g++ -std=c++17 -O2 -D__vita__ -DSM2_SANS_FILMS -DSM2_ESSAI -DDOSSIER='"./"' -I "$E/tests/fausse_vita" "$@" "$E"/plateformes/vita/main.cpp "$E"/plateformes/vita/film.cpp "$E"/tests/fausse_vita/systeme.cpp \
  "$E"/plateformes/commun/*.cpp "$E"/core/*.cpp -o essai -lOSMesa -lpthread
[ -n "$SCENARIO" ] && export SCENARIO=$(realpath "$OLDPWD/$SCENARIO" 2>/dev/null || echo "$SCENARIO")
./essai
cat journal.txt
