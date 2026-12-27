#!/bin/sh
# Mac : double-clic. Fabrique SM2 Vita à partir de l'image de ton disque, posée dans Jeu/.
# Mac: double-click. Builds SM2 Vita from the image of your own disc, placed in Jeu/.
cd "$(dirname "$0")" || exit 1
if ! python3 --version >/dev/null 2>&1; then
    echo "Python 3 manque. Lance « xcode-select --install », accepte, attends la fin, puis recommence."
    echo "Python 3 is missing. Run 'xcode-select --install', accept, wait, then try again."
    exit 1
fi
exec python3 construire.py "$@"
