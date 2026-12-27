#!/usr/bin/env python3
"""Contrôle à faire avant de publier : ni le dépôt ni son historique ne contiennent un fichier du jeu ou un programme tout fait.

    python3 tools/verifier_depot.py        fichiers suivis par git et tout l'historique

Rend 0 si tout va bien, 1 sinon. Python seul et git, aucune dépendance.
"""
import hashlib
import re
import subprocess
import sys
from pathlib import Path

RACINE = Path(__file__).resolve().parent.parent
IMAGES = "engine/plateformes/vita/sce_sys/"
TAILLE_MAX = 1024 * 1024
# Données de disque, programmes, vidages de mémoire, sauvegardes, sons, films, modèles, archives installables : rien de cela n'a sa place ici.
INTERDITS = re.compile(r"(?i)\.(iso|cdr|img|bin|cue|chd|7z|zip|rar|rom|pak|irx|elf|velf|self|suprx|skprx|vpk|psp2dmp|sav|vag|wav|adx|mp3|ogg|mp4|m2v|ipum|pss|psd|tim2|tm2|dds|bmp|ppm|tga|jpe?g|gif|webp)$"
                       r"|(^|/)(SLUS|SLES|SLPM|SCUS|SCES)[_-]?\d|(^|/)(Jeu|extract|build|pour_la_vita|Retour|reference)/")


def git(*mots, texte=True):
    r = subprocess.run(["git", "-C", str(RACINE), *mots], capture_output=True)
    if r.returncode:
        raise SystemExit("git " + mots[0] + " : " + r.stderr.decode(errors="replace").strip())
    return r.stdout.decode(errors="replace") if texte else r.stdout


def motif(nom, taille, contenu, connues):
    """Pourquoi ce fichier ne devrait pas être publié ; vide si tout va bien."""
    if INTERDITS.search(nom):
        return "genre de fichier interdit"
    if taille > TAILLE_MAX:
        return f"trop gros ({taille // 1024} Ko)"
    if b"\0" in contenu[:8192] and hashlib.sha256(contenu).hexdigest() not in connues:
        return "fichier binaire inconnu"
    return ""


def images_neutres():
    """Les trois images d'accueil du dépôt, dessinées pour ce projet : les seuls fichiers binaires admis."""
    return {hashlib.sha256(p.read_bytes()).hexdigest() for p in (RACINE / IMAGES).rglob("*.png")}


def historique(connues):
    """Chaque contenu jamais enregistré, dans toutes les branches."""
    fautes, vus = [], 0
    lignes = git("rev-list", "--objects", "--all").split("\n")
    noms = {l.split(" ", 1)[0]: l.split(" ", 1)[1] for l in lignes if " " in l}
    entree = "\n".join(noms).encode()
    r = subprocess.run(["git", "-C", str(RACINE), "cat-file", "--batch"], input=entree, capture_output=True).stdout
    p = 0
    while p < len(r):
        fin = r.index(b"\n", p)
        cle, genre, taille = r[p:fin].decode().split(" ")
        contenu = r[fin + 1:fin + 1 + int(taille)]
        p = fin + 2 + int(taille)
        if genre != "blob":
            continue
        vus += 1
        m = motif(noms[cle], int(taille), contenu, connues)
        if m:
            fautes.append(f"historique : {noms[cle]} ({cle[:10]}) : {m}")
    return vus, fautes


def main():
    connues = images_neutres()
    suivis = [n for n in git("ls-files", "-z").split("\0") if n]
    fautes = []
    for n in suivis:
        p = RACINE / n
        if not p.is_file():
            continue
        contenu = p.read_bytes()
        m = motif(n, len(contenu), contenu, connues)
        if m:
            fautes.append(f"dépôt : {n} : {m}")
    vus, f = historique(connues)
    fautes += f
    for x in fautes:
        print(x)
    print(f"{len(suivis)} fichiers suivis, {vus} contenus dans l'historique : "
          + (f"{len(fautes)} problème(s), ne publie pas" if fautes else "rien du jeu, publiable"))
    return 1 if fautes else 0


if __name__ == "__main__":
    sys.exit(main())
