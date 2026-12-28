#!/usr/bin/env python3
"""Fabrique SM2 Vita à partir de TON disque de Spider-Man 2 (PS2). Mac, Windows, Linux.

    python3 construire.py                      tout, avec l'image du disque posée dans Jeu/
    python3 construire.py CHEMIN/disque.iso    tout, avec cette image

Options :
    --langue FR        langue des textes : FR, EN, DE, ES ou IT
    --voix FR          langue des voix, parmi celles du disque (celle des textes si elle y est)
    --sans-films       ne convertit pas les films (ffmpeg devient inutile)
    --sans-sons        jeu muet : 900 Mo de moins à copier
    --accueil-neutre   n'habille pas l'écran d'accueil avec les images du disque
    --programme        seulement le programme, sans disque
    --donnees          seulement les fichiers du disque, sans compiler
    --refaire          recommence même ce qui est déjà fait
    --verifier         regarde ce qui manque, sans rien faire
    --english, --francais   langue de ces messages (sinon celle de l'ordinateur)

Le résultat est dans pour_la_vita/. Rien n'est envoyé nulle part, et rien de tout cela ne doit être publié.
On peut arrêter et relancer : ce qui est fini n'est pas refait. Python 3.8 ou plus, aucune autre dépendance obligatoire.
"""
import concurrent.futures
import contextlib
import hashlib
import io
import json
import locale
import os
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

RACINE = Path(__file__).resolve().parent
sys.path.insert(0, str(RACINE / "tools"))

JEU = RACINE / "Jeu"
SORTIE = RACINE / "pour_la_vita"
DONNEES = SORTIE / "sm2vita"                 # à copier tel quel dans ux0:data/
OUTILS = RACINE / "build" / "outils"
OBJETS = RACINE / "build" / "programme"
VITA = RACINE / "engine" / "plateformes" / "vita"
LANGUES = {"FR": "FRENCH", "EN": "ENGLISH", "DE": "GERMAN", "ES": "SPANISH", "IT": "ITALIAN"}
ESSAYEE = "SLES-52372"

# Le compilateur : une version précise de VitaSDK, contrôlée par son empreinte. C'est celle qui a servi aux essais sur la console.
SDK = "https://github.com/vitasdk/autobuilds/releases/download/sdk-snapshot-20261220.1024.1/vitasdk-bootstrap-{}.tar.bz2"
EMPREINTES_SDK = {
    "x86_64-linux-gnu": "7da3b5029b7b06a3fd51d1d6b77f88b598e8f904be70c0cfa2cd761eefa73731",
    "aarch64-linux-gnu": "78132849b37d89b354b52b2d92506ae95326cf0b28ab4fc7253702cf9777e700",
    "x86_64-apple-darwin": "d9de1a7b0a1823f008da365c3368a80b23b9bb64b13ee57295469144dc89dfc0",
    "arm64-apple-darwin": "98a0f4f28c297f884e801b53e57aac73ef745082c285d8dab766a1ae3f30af26",
    "x86_64-w64-mingw32": "d56c5faa3eb19104d6d9a2d0c04df2e20eab00f289963272ba807a116892b8a2",
}
TAIHEN = ("https://github.com/yifanlu/taiHEN/releases/download/v0.11/taihen.tar.gz", "6a7d4592b983292e8b8c53c624fa800e33ff69fe06c9d267cafc33d0ded4d2a9")
NEON = ["-mtune=cortex-a9", "-mfpu=neon", "-ffast-math"]
# Les bibliothèques, compilées depuis leurs sources à un enregistrement précis. `empreinte` porte sur les fichiers employés.
BIBLIOTHEQUES = [
    {"nom": "mathneon", "depot": "Rinnegatamante/math-neon", "version": "0faab814782c071ff4015527f1ca955ab1ccc470", "empreinte": "b5dac8dc1bc3c2ca830905c472fcf06512116b359300f3688d3845650c2512d0",
     "sources": ["source/*.c"], "options": ["-O2", "-ftree-vectorize", *NEON], "entetes": ["source/math_neon.h"]},
    {"nom": "SceShaccCgExt", "depot": "bythos14/SceShaccCgExt", "version": "d3c83efceedeca3be863d0c1f19bb145daf1685f", "empreinte": "681202b95b0f9fc877fa2660570a3fa6d31e7d2dc5e0386041b52e0a24bb4f66",
     "sources": ["src/*.c", "src/*.cpp"], "options": ["-O3", "-ftree-vectorize", "-fno-optimize-sibling-calls", "-Iinclude", *NEON],
     "c": ["-std=gnu11", "-Wno-error=implicit-function-declaration", "-Wno-error=int-conversion", "-Wno-error=incompatible-pointer-types"],
     "cpp": ["-std=gnu++11", "-fno-exceptions", "-fno-rtti", "-fpermissive"], "entetes": ["include/shacccg_ext.h"]},
    {"nom": "vitashark", "depot": "Rinnegatamante/vitaShaRK", "version": "df24065e65098b2d1ac533760109ad4367573f28", "empreinte": "a7ab25d7fd7fa528fbc84320caeff6dd17f8d412b046964649e8ec0b8aa99a7f",
     "sources": ["source/*.c"], "options": ["-O2", "-ftree-vectorize", *NEON], "entetes": ["source/vitashark.h"]},
    {"nom": "vitaGL", "depot": "Rinnegatamante/vitaGL", "version": "a226645aa83088ec6824b3e2c695c9bdf5b51217", "empreinte": "88a2e599ff129782bb3e93874ca2262854007935acdaa9be00552d8a1da08a17",
     "sources": ["source/*.c", "source/utils/*.c", "source/utils/*.cpp", "source/utils/preprocessor/*.cpp"],
     "options": ["-O3", "-Wno-stringop-overflow", "-mfp16-format=ieee", '-DVGL_GIT_HASH="a226645"', "-Isource", "-DSKIP_ERROR_HANDLING", *NEON],
     "c": ["-Wno-incompatible-pointer-types"], "cpp": ["-fexceptions", "-std=gnu++11", "-Wno-write-strings"], "entetes": ["source/vitaGL.h"]},
]

ANGLAIS = False
AU_TERMINAL = bool(getattr(sys.stdout, "isatty", lambda: False)())


def langue_ordinateur():
    """Deux lettres, ou rien si elle est inconnue. Windows l'écrit en toutes lettres : « French_France »."""
    nom = (locale.getlocale()[0] or os.environ.get("LANG", "")).split("_")[0].split(".")[0]
    longs = {"French": "FR", "English": "EN", "German": "DE", "Spanish": "ES", "Italian": "IT", "C": ""}
    return longs.get(nom, nom[:2]).upper()


def t(francais, anglais):
    return anglais if ANGLAIS else francais


class Arret(Exception):
    """Ce qui empêche de continuer, avec ce qu'il faut faire."""


def dire(texte=""):
    print(texte, flush=True)


class Avance:
    """Une ligne qui se remplit : rien de plus qu'un pourcentage, et rien du tout si la sortie n'est pas un terminal."""

    def __init__(self, quoi, total):
        self.quoi, self.total, self.fait, self.vu = quoi, max(1, total), 0, 0.0

    def plus(self, n):
        self.fait += n
        if AU_TERMINAL and time.time() - self.vu > 0.2:
            self.vu = time.time()
            print(f"\r  {self.quoi} : {100 * self.fait // self.total} %   ", end="", flush=True)

    def fin(self, texte):
        print(("\r" if AU_TERMINAL else "") + f"  {texte}" + " " * 24, flush=True)


# ---------------------------------------------------------------- ce que l'on a déjà fait

def etat():
    try:
        return json.loads((SORTIE / "etat.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def noter(nom, cle):
    e = etat()
    e[nom] = {"cle": cle, "octets": (DONNEES / nom).stat().st_size}
    SORTIE.mkdir(parents=True, exist_ok=True)
    (SORTIE / "etat.json").write_text(json.dumps(e, indent=1), encoding="utf-8")


def deja(nom, cle):
    p, e = DONNEES / nom, etat().get(nom)
    return bool(e and e["cle"] == cle and p.is_file() and p.stat().st_size == e["octets"])


# ---------------------------------------------------------------- le disque

def trouver_image(donnee):
    if donnee:
        p = Path(donnee.strip().strip("\"'")).expanduser()
        if not p.is_file():
            raise Arret(t(f"« {p} » n'existe pas.", f"'{p}' does not exist."))
        return p
    images = [p for p in sorted(JEU.glob("*")) if p.suffix.lower() in (".iso", ".cdr", ".bin", ".img")] if JEU.is_dir() else []
    if len(images) == 1:
        return images[0]
    if len(images) > 1:
        raise Arret(t("Plusieurs images dans Jeu/ : donne celle qu'il faut, « construire.py Jeu/NOM.iso ».",
                      "Several images in Jeu/: name the right one, 'construire.py Jeu/NAME.iso'."))
    if AU_TERMINAL and sys.stdin and sys.stdin.isatty():
        dire(t("Aucune image de disque dans le dossier Jeu/.\nGlisse le fichier .iso de TON disque dans cette fenêtre, puis appuie sur Entrée (ou Entrée seule pour arrêter) :",
               "No disc image in the Jeu/ folder.\nDrag the .iso of YOUR disc into this window and press Enter (or just Enter to stop):"))
        reponse = input("> ").strip()
        if os.name != "nt":
            reponse = re.sub(r"\\(.)", r"\1", reponse)       # le terminal protège les espaces par une barre
        if reponse:
            return trouver_image(reponse)
    raise Arret(t("Il faut l'image de ton disque PS2 : fais-en un fichier .iso avec le lecteur DVD de l'ordinateur et pose-le dans le dossier Jeu/.\n"
                  "Le fichier README.fr.md explique comment, pour chaque système.",
                  "The image of your PS2 disc is needed: make an .iso with the computer's DVD drive and put it in the Jeu/ folder.\n"
                  "README.md explains how, for each system."))


def ouvrir_disque(image):
    from disque import Disque, ErreurDisque, VERSIONS, numero
    try:
        d = Disque(image)
        n = numero(d.executable())
        if d.manquant:
            raise Arret(t(f"Image incomplète : il manque {d.manquant // 10**6} Mo. Refais la copie du disque.",
                          f"Incomplete image: {d.manquant // 10**6} MB are missing. Dump the disc again."))
        d.trouver("AMALGA.PAK")
    except ErreurDisque as e:
        raise Arret(t(f"{Path(image).name} : {e}.\nCe n'est pas une image lisible de Spider-Man 2 sur PS2.",
                      f"{Path(image).name}: {e}.\nThis is not a readable image of Spider-Man 2 for PS2."))
    dire(t(f"  Disque : {n}, {VERSIONS.get(n, 'version inconnue')}", f"  Disc: {n}"))
    if n != ESSAYEE:
        dire(t(f"  Attention : seule la version {ESSAYEE} a été essayée. Avec une autre, le résultat n'est pas garanti.",
               f"  Warning: only version {ESSAYEE} has been tested. Other versions may not work."))
    return d, n


def langues_du_disque(paquet):
    return sorted({b.rsplit("_", 1)[-1] for b in paquet.banques if b.startswith("STREAMS_VOICE_")})


def choisir_langues(textes, voix, disponibles):
    """(langue des textes, langue des voix). Sans demande : celle de l'ordinateur, sinon le français."""
    if voix and voix not in disponibles:
        raise Arret(t(f"Pas de voix {voix} sur ce disque. Il a : {', '.join(disponibles)}.",
                      f"No {voix} voices on this disc. It has: {', '.join(disponibles)}."))
    ici = langue_ordinateur()
    textes = textes or (ici if ici in LANGUES else "FR")
    voix = voix or next((l for l in (textes, "EN", "FR") if l in disponibles), disponibles[0] if disponibles else "FR")
    dire(t(f"  Textes : {textes}. Voix : {voix} (le disque a {', '.join(disponibles)})", f"  Text: {textes}. Voices: {voix} (this disc has {', '.join(disponibles)})"))
    return textes, voix


def copier_jeu(d, cle):
    nom = "AMALGA.PAK"
    if deja(nom, cle):
        return dire(t(f"  {nom} : déjà fait", f"  {nom}: already done"))
    _, secteur, taille = d.trouver(nom)
    DONNEES.mkdir(parents=True, exist_ok=True)
    brouillon = DONNEES / (nom + ".partiel")
    a = Avance(nom, taille)
    with open(brouillon, "wb") as f:
        for m in d.morceaux(secteur, taille):
            f.write(m)
            a.plus(len(m))
    os.replace(brouillon, DONNEES / nom)
    noter(nom, cle)
    a.fin(f"{nom} : {taille // 10**6} " + t("Mo", "MB"))


def preparer_sons(paquet, langue, cle):
    import sons
    nom, cle = "SONS.PAK", f"{cle}|{langue}|2"
    if deja(nom, cle):
        return dire(t(f"  {nom} : déjà fait", f"  {nom}: already done"))
    DONNEES.mkdir(parents=True, exist_ok=True)
    brouillon = DONNEES / (nom + ".partiel")
    dire(t(f"  Voix {langue}, musiques et bruitages : quelques minutes", f"  {langue} voices, music and effects: a few minutes"))
    with contextlib.redirect_stdout(io.StringIO()):          # le détail des cent banques n'intéresse que qui emploie l'outil seul
        sons.preparer(paquet, brouillon, langue)
    os.replace(brouillon, DONNEES / nom)
    noter(nom, cle)
    dire(f"  {nom} : {(DONNEES / nom).stat().st_size // 10**6} " + t("Mo", "MB"))


def ffmpeg_manque():
    """Vide si ffmpeg convient, sinon ce qu'il faut faire."""
    ou = shutil.which("ffmpeg")
    installer = {"Windows": "winget install Gyan.FFmpeg", "Darwin": "brew install ffmpeg"}.get(platform.system(), "sudo apt install ffmpeg")
    if not ou:
        return t(f"ffmpeg n'est pas installé. Pour l'avoir : « {installer} », puis rouvre la fenêtre et relance : seuls les films seront faits.",
                 f"ffmpeg is not installed. To get it: '{installer}', then open a new window and run again: only the movies will be made.")
    connus = subprocess.run([ou, "-hide_banner", "-demuxers"], capture_output=True, text=True, errors="replace").stdout
    codeurs = subprocess.run([ou, "-hide_banner", "-encoders"], capture_output=True, text=True, errors="replace").stdout
    if not re.search(r"\bipu\b", connus) or "libx264" not in codeurs:
        return t(f"Ce ffmpeg ({ou}) ne sait pas lire les films du disque ou écrire en H.264 : il faut la version 4.4 ou plus, complète. « {installer} »",
                 f"This ffmpeg ({ou}) cannot read the disc's movies or write H.264: version 4.4 or later is needed, full build. '{installer}'")
    return ""


def convertir_films(image, langue, cle, refaire):
    import films
    cle = f"{cle}|{langue}"
    dossier, temoin = DONNEES / "films", SORTIE / "films.json"
    table = films.Films(image)
    faits = {}
    if not refaire and temoin.is_file():
        e = json.loads(temoin.read_text(encoding="utf-8"))
        faits = e["films"] if e.get("cle") == cle else {}
    reste = [f["nom"].lower() for f in table.table
             if not ((dossier / (f["nom"].lower() + ".mp4")).is_file() and faits.get(f["nom"].lower()) == (dossier / (f["nom"].lower() + ".mp4")).stat().st_size)]
    if not reste:
        return dire(t(f"  Films : déjà faits ({len(table.table)})", f"  Movies: already done ({len(table.table)})"))
    for i, nom in enumerate(reste, 1):
        if AU_TERMINAL:
            print(f"\r  {i}/{len(reste)} {nom}…" + " " * 20, end="", flush=True)
        with contextlib.redirect_stdout(io.StringIO()):
            films.convertir(table, dossier, image, langue, [nom])
        faits[nom] = (dossier / (nom + ".mp4")).stat().st_size
        temoin.write_text(json.dumps({"cle": cle, "films": faits}, indent=1), encoding="utf-8")
        dire(("\r" if AU_TERMINAL else "") + f"  {i}/{len(reste)} {nom} : {faits[nom] / 1e6:.1f} " + t("Mo", "MB") + " " * 20)


# ---------------------------------------------------------------- le compilateur et les bibliothèques

def machine():
    """Le nom que VitaSDK donne à cet ordinateur ; vide s'il n'a pas d'archive pour lui."""
    m, s = platform.machine().lower(), platform.system()
    bras = m in ("arm64", "aarch64")
    if s == "Darwin":
        return "arm64-apple-darwin" if bras else "x86_64-apple-darwin"
    if s == "Windows":
        return "x86_64-w64-mingw32"                          # les Windows ARM exécutent les programmes x86-64
    if s == "Linux" and (bras or m in ("x86_64", "amd64")) and platform.libc_ver()[0] == "glibc":
        return "aarch64-linux-gnu" if bras else "x86_64-linux-gnu"
    return ""


def telecharger(adresse, empreinte, nom=None):
    """Un fichier, gardé dans build/outils/telechargements. `empreinte` vide : c'est l'appelant qui contrôle le contenu."""
    dossier = OUTILS / "telechargements"
    dossier.mkdir(parents=True, exist_ok=True)
    cible = dossier / (nom or adresse.rsplit("/", 1)[-1])

    def bon(p):
        if not empreinte:
            return p.stat().st_size > 0
        h = hashlib.sha256()
        with open(p, "rb") as f:
            for m in iter(lambda: f.read(1 << 20), b""):
                h.update(m)
        return h.hexdigest() == empreinte
    if cible.is_file() and bon(cible):
        return cible
    brouillon = cible.with_name(cible.name + ".partiel")
    try:
        with urllib.request.urlopen(urllib.request.Request(adresse, headers={"User-Agent": "sm2vita"}), timeout=60) as r, open(brouillon, "wb") as f:
            a = Avance(cible.name, int(r.headers.get("Content-Length") or 0) or 10**8)
            for m in iter(lambda: r.read(1 << 18), b""):
                f.write(m)
                a.plus(len(m))
        a.fin(f"{cible.name} : {brouillon.stat().st_size / 1e6:.1f} " + t("Mo", "MB"))
    except (urllib.error.URLError, OSError) as e:             # certificats absents du Python de Mac, par exemple : curl a les siens
        curl = shutil.which("curl")
        if not curl or subprocess.run([curl, "-fsSL", "--retry", "3", "-o", str(brouillon), adresse]).returncode:
            raise Arret(t(f"Téléchargement impossible : {adresse}\n({e}). Vérifie la connexion et relance.",
                          f"Download failed: {adresse}\n({e}). Check the connection and run again."))
    if not bon(brouillon):
        brouillon.unlink()
        raise Arret(t(f"{cible.name} n'est pas le fichier attendu : je n'y touche pas. Relance ; si cela se répète, signale-le.",
                      f"{cible.name} is not the expected file: not using it. Run again; if it happens again, report it."))
    os.replace(brouillon, cible)
    return cible


def dans(dossier, nom):
    """Le chemin d'un membre d'archive, refusé s'il sort du dossier."""
    p = (dossier / nom).resolve()
    if dossier.resolve() not in p.parents and p != dossier.resolve():
        raise Arret(t(f"Archive refusée : elle voudrait écrire dans {p}.", f"Archive refused: it wants to write to {p}."))
    return p


def deballer(archive, dossier):
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as z:
            for n in z.namelist():
                dans(dossier, n)
            z.extractall(dossier)
        return
    with tarfile.open(archive) as a:
        membres = a.getmembers()
        for m in membres:
            dans(dossier, m.name)
            if m.issym() or m.islnk():
                dans(dossier, m.linkname if m.islnk() else str(Path(m.name).parent / m.linkname))
        if hasattr(tarfile, "tar_filter"):
            a.extractall(dossier, filter="tar")
        else:
            a.extractall(dossier)


def executer(commande, ou, quoi):
    r = subprocess.run([str(x) for x in commande], cwd=str(ou), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=environnement())
    if r.returncode:
        raise Arret(t(f"Échec : {quoi}", f"Failed: {quoi}") + "\n" + r.stdout.decode(errors="replace")[-3000:])
    return r.stdout.decode(errors="replace")


def sdk():
    return Path(os.environ["VITASDK"]) if not machine() and os.environ.get("VITASDK") else OUTILS / "vitasdk"


def outil(nom):
    return sdk() / "bin" / (nom + (".exe" if os.name == "nt" else ""))


def environnement():
    e = dict(os.environ, VITASDK=str(sdk()), LC_ALL="C")
    e["PATH"] = str(sdk() / "bin") + os.pathsep + e.get("PATH", "")
    return e


def verifier_dossier():
    """Le compilateur de Windows ne lit pas les chemins accentués, et beaucoup de ses fichiers ont un nom long."""
    if os.name == "nt" and (len(str(RACINE)) > 90 or not str(RACINE).isascii() or " " in str(RACINE)):
        raise Arret(t(f"Le dossier du projet a un nom trop long, un espace ou un accent :\n  {RACINE}\nDéplace-le, par exemple dans C:\\sm2vita, et relance.",
                      f"The project folder has a long name, a space or an accent:\n  {RACINE}\nMove it, for instance to C:\\sm2vita, and run again."))


def installer_sdk():
    m = machine()
    if not m:
        if os.environ.get("VITASDK") and outil("arm-vita-eabi-g++").is_file():
            return dire(t(f"  VitaSDK déjà installé : {sdk()}", f"  VitaSDK already installed: {sdk()}"))
        raise Arret(t("VitaSDK n'a pas d'archive pour cet ordinateur. Installe-le d'après https://vitasdk.org, définis VITASDK et relance.",
                      "VitaSDK has no archive for this computer. Install it from https://vitasdk.org, set VITASDK and run again."))
    temoin = OUTILS / "vitasdk" / "sm2vita.txt"
    if temoin.is_file() and temoin.read_text() == EMPREINTES_SDK[m]:
        return dire(t("  Compilateur : déjà installé", "  Compiler: already installed"))
    archive = telecharger(SDK.format(m), EMPREINTES_SDK[m])
    dire(t("  Déballage du compilateur : une à deux minutes", "  Unpacking the compiler: a minute or two"))
    if (OUTILS / "vitasdk").exists():
        shutil.rmtree(OUTILS / "vitasdk")
    deballer(archive, OUTILS)
    temoin.write_text(EMPREINTES_SDK[m])
    archive.unlink()


def empreinte_sources(dossier, fichiers):
    h = hashlib.sha256()
    for p in sorted(fichiers, key=lambda p: p.relative_to(dossier).as_posix()):
        h.update(p.relative_to(dossier).as_posix().encode() + b"\0" + hashlib.sha256(p.read_bytes()).digest())
    return h.hexdigest()


def compiler(taches, quoi):
    """[(commande, dossier, nom)] sur tous les cœurs."""
    a = Avance(quoi, len(taches))
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 2) as e:
        suites = [e.submit(executer, c, ou, nom) for c, ou, nom in taches]
        try:
            for s in concurrent.futures.as_completed(suites):
                s.result()
                a.plus(1)
        except BaseException:
            for s in suites:
                s.cancel()
            raise
    a.fin(quoi + t(" : fait", ": done"))


def installer_bibliotheques():
    ici, lib, inc = OUTILS / "sources", OUTILS / "libs" / "lib", OUTILS / "libs" / "include"
    recette = hashlib.sha256(json.dumps([TAIHEN, BIBLIOTHEQUES, EMPREINTES_SDK], sort_keys=True).encode()).hexdigest()
    temoin = OUTILS / "libs" / "recette.txt"
    if temoin.is_file() and temoin.read_text() == recette:
        return dire(t("  Bibliothèques : déjà faites", "  Libraries: already done"))
    if (OUTILS / "libs").exists():
        shutil.rmtree(OUTILS / "libs")
    lib.mkdir(parents=True)
    inc.mkdir(parents=True)
    d = ici / "taihen"
    deballer(telecharger(*TAIHEN), d)
    for p in (d / "include").rglob("*.h"):
        q = inc / p.relative_to(d / "include")
        q.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p, q)
    shutil.copyfile(d / "lib" / "libtaihen_stub.a", lib / "libtaihen_stub.a")
    for b in BIBLIOTHEQUES:
        court = b["depot"].split("/")[1]
        d = ici / f"{court}-{b['version']}"
        if not d.is_dir():
            deballer(telecharger(f"https://github.com/{b['depot']}/archive/{b['version']}.zip", "", f"{court}-{b['version'][:8]}.zip"), ici)
        sources = [p for m in b["sources"] for p in sorted(d.glob(m))]
        entetes = [p for p in d.rglob("*.h") if p.relative_to(d).parts[0] in ("source", "include", "src")]
        if empreinte_sources(d, sources + entetes) != b["empreinte"]:
            raise Arret(t(f"Les sources de {court} ne sont pas celles attendues. Efface build/outils/sources et relance.",
                          f"The sources of {court} are not the expected ones. Delete build/outils/sources and run again."))
        objets, taches = d / "objets", []
        objets.mkdir(exist_ok=True)
        for p in sources:
            r = p.relative_to(d).as_posix()
            c = r.endswith(".c")
            taches.append(([outil("arm-vita-eabi-gcc" if c else "arm-vita-eabi-g++"), "-g0", "-w", *b["options"], *b.get("c" if c else "cpp", []), f"-I{inc}",
                            "-c", r, "-o", "objets/" + r.replace("/", "_") + ".o"], d, f"{court}/{r}"))
        compiler(taches, court)
        archive = lib / f"lib{b['nom']}.a"
        executer([outil("arm-vita-eabi-gcc-ar"), "-rc", archive, *("objets/" + p.relative_to(d).as_posix().replace("/", "_") + ".o" for p in sources)], d, archive.name)
        for e in b["entetes"]:
            shutil.copyfile(d / e, inc / Path(e).name)
    temoin.write_text(recette)


# ---------------------------------------------------------------- le programme

def recette():
    """Les réglages du programme n'existent qu'à un endroit : engine/plateformes/vita/CMakeLists.txt."""
    s = re.sub(r"(?m)^\s*#.*$", "", (VITA / "CMakeLists.txt").read_text(encoding="utf-8"))

    def bloc(motif):
        m = re.search(motif, s, re.S)
        if not m:
            raise Arret(f"CMakeLists.txt : {motif}")
        return m.group(1)
    chemin = {"${E}": "engine", "${COEUR}": ""}
    sources = []
    for x in bloc(r"add_executable\(sm2vita ([^)]*)\)").split():
        for a, b in chemin.items():
            x = x.replace(a, b)
        if x:
            sources.append(x if "/" in x else "engine/plateformes/vita/" + x)
    sources += [p.relative_to(RACINE).as_posix() for p in sorted((RACINE / "engine" / "core").glob("*.cpp"))]
    bibliotheques = [x if x.startswith("-") else "-l" + x for x in bloc(r"target_link_libraries\(sm2vita ([^)]*)\)").split()]
    vite = bloc(r"set_source_files_properties\(([^)]*?)PROPERTIES").replace("${E}", "engine").split()
    vpk = bloc(r"vita_create_vpk\(([^)]*)\)")
    return {
        "sources": sources,
        "options": ["-Wl,-q", "-std=gnu++17", *bloc(r"target_compile_options\(sm2vita PRIVATE ([^)]*)\)").split()],
        "vite": vite,
        "lien": ["-Wl,-z,nocopyreloc", *bloc(r"target_link_options\(sm2vita PRIVATE ([^)]*)\)").split()],
        "bibliotheques": bibliotheques,
        "sfo": bloc(r"VITA_MKSFOEX_FLAGS \"\$\{VITA_MKSFOEX_FLAGS\} ([^\"]*)\"").split(),
        "titre": vpk.split()[1], "version": re.search(r"VERSION (\S+)", vpk).group(1), "nom": re.search(r'NAME "([^"]+)"', vpk).group(1),
        "fichiers": re.findall(r"FILE (\S+) (\S+)", vpk),
    }


def fabriquer_programme():
    r = recette()
    OBJETS.mkdir(parents=True, exist_ok=True)
    entetes = hashlib.sha256()
    for p in sorted((RACINE / "engine").rglob("*")):
        if p.suffix in (".hpp", ".inc", ".h") and "tests" not in p.parts:
            entetes.update(p.relative_to(RACINE).as_posix().encode() + p.read_bytes())
    entetes.update((OUTILS / "libs" / "recette.txt").read_bytes())
    inc = OUTILS / "libs" / "include"
    taches, objets, cles = [], [], []
    for s in r["sources"]:
        o = OBJETS / (s.replace("/", "_") + ".o")
        options = r["options"] + (["-O3"] if s in r["vite"] else [])
        cle = hashlib.sha256(entetes.digest() + " ".join(options).encode() + (RACINE / s).read_bytes()).hexdigest()
        objets.append(o)
        temoin = o.with_suffix(".cle")
        if o.is_file() and temoin.is_file() and temoin.read_text() == cle:
            continue
        taches.append(([outil("arm-vita-eabi-g++"), *options, f"-I{inc}", "-c", s, "-o", o], RACINE, s))
        cles.append((temoin, cle))
    if taches:
        compiler(taches, t("Moteur", "Engine"))
        for temoin, cle in cles:
            temoin.write_text(cle)
    liste = OBJETS / "objets.txt"                             # la ligne de commande de Windows est trop courte pour tous ces noms
    liste.write_text("\n".join('"' + o.as_posix() + '"' for o in objets), encoding="utf-8")
    elf, velf, eboot, sfo, vpk = (OBJETS / n for n in ("sm2vita.elf", "sm2vita.velf", "eboot.bin", "param.sfo", "sm2vita.vpk"))
    for bourrage in (0, 9000, 21000):                         # le code qui finit juste avant une limite de 64 Ko gêne vita-elf-create : l'allonger
        ajout = []
        if bourrage:
            (OBJETS / "bourrage.c").write_text(f"const char sm2_bourrage[{bourrage}] = {{1}};\n")
            executer([outil("arm-vita-eabi-gcc"), "-c", OBJETS / "bourrage.c", "-o", OBJETS / "bourrage.o"], RACINE, "bourrage")
            ajout = ["-Wl,-u,sm2_bourrage", OBJETS / "bourrage.o"]
        executer([outil("arm-vita-eabi-g++"), *r["lien"], *ajout, f"@{liste.as_posix()}", "-o", elf, f"-L{OUTILS / 'libs' / 'lib'}", *r["bibliotheques"]],
                 RACINE, "sm2vita.elf")
        try:
            executer([outil("vita-elf-create"), elf, velf], RACINE, "sm2vita.velf")
            break
        except Arret as e:
            if "overlap" not in str(e) or bourrage == 21000:
                raise
    executer([outil("vita-make-fself"), "-c", velf, eboot], RACINE, "eboot.bin")
    executer([outil("vita-mksfoex"), *r["sfo"], "-s", f"APP_VER={r['version']}", "-s", f"TITLE_ID={r['titre']}", r["nom"], sfo], RACINE, "param.sfo")
    ajouts = [x for source, cible in r["fichiers"] for x in ("-a", f"{(VITA / source).as_posix()}={cible}")]
    executer([outil("vita-pack-vpk"), *ajouts, "-s", sfo, "-b", eboot, vpk], RACINE, "sm2vita.vpk")
    dire(t(f"  Programme {r['version']} : {vpk.stat().st_size / 1e6:.1f} Mo", f"  Program {r['version']}: {vpk.stat().st_size / 1e6:.1f} MB"))
    return vpk


def habiller(vpk, neutre):
    """Pose le vpk dans pour_la_vita/, avec les images d'accueil du disque si on l'a."""
    SORTIE.mkdir(parents=True, exist_ok=True)
    cible = SORTIE / "sm2vita.vpk"
    brouillon = SORTIE / "sm2vita.vpk.partiel"
    shutil.copyfile(vpk, brouillon)
    if not neutre and (DONNEES / "AMALGA.PAK").is_file():
        import livearea
        livearea.depuis_le_disque(str(DONNEES / "AMALGA.PAK"), str(brouillon))
        dire(t("  Écran d'accueil : images de ton disque", "  Home screen: pictures from your disc"))
    os.replace(brouillon, cible)


# ---------------------------------------------------------------- l'enchaînement

def place_libre(octets):
    libre = shutil.disk_usage(RACINE).free
    if libre < octets:
        raise Arret(t(f"Pas assez de place : il faut environ {octets / 1e9:.1f} Go, il en reste {libre / 1e9:.1f}.",
                      f"Not enough space: about {octets / 1e9:.1f} GB are needed, {libre / 1e9:.1f} are left."))


def verifier(o):
    """Ce qui est prêt et ce qui manque, sans rien changer."""
    dire(f"  Python {platform.python_version()}, {platform.system()} {platform.machine()}")
    dire(t("  Compilateur : ", "  Compiler: ") + (machine() or t("à installer soi-même", "install it yourself")))
    dire("  ffmpeg : " + (ffmpeg_manque() or t("convient", "fine")))
    dire(t("  Place libre : ", "  Free space: ") + f"{shutil.disk_usage(RACINE).free / 1e9:.1f} " + t("Go", "GB") + t(" (4 Go conseillés)", " (4 GB advised)"))
    verifier_dossier()
    if not o["programme"]:
        ouvrir_disque(trouver_image(o["image"]))


def tout(o):
    global ANGLAIS
    if o["verifier"]:
        return verifier(o)
    avec_disque, avec_programme = not o["programme"], not o["donnees"]
    etapes = 3 * avec_disque + 3 * avec_programme
    numero = 0

    def etape(texte):
        nonlocal numero
        numero += 1
        dire(f"\n[{numero}/{etapes}] {texte}")
    avertissements = []
    if avec_programme:
        verifier_dossier()
    place_libre((1.3e9 if avec_disque and not deja_tout() else 0) + (1.2e9 if avec_programme and not (OUTILS / "vitasdk").is_dir() else 0))
    if o["refaire"] and avec_disque and (SORTIE / "etat.json").is_file():
        (SORTIE / "etat.json").unlink()
    if avec_disque:
        etape(t("Ton disque", "Your disc"))
        image = trouver_image(o["image"])
        d, version = ouvrir_disque(image)
        cle = f"{version}|{d.taille}"
        copier_jeu(d, cle)
        import sons
        paquet = sons.Paquet(image)
        textes, langue = choisir_langues(o["langue"], o["voix"], langues_du_disque(paquet))
        (DONNEES / "langue.txt").write_text(LANGUES[textes] + "\n", encoding="ascii")
        etape(t("Sons, voix, musiques", "Sounds, voices, music"))
        if o["sans_sons"]:
            dire(t("  Laissés de côté (--sans-sons)", "  Skipped (--sans-sons)"))
        else:
            preparer_sons(paquet, langue, cle)
        etape(t("Films", "Movies"))
        manque = "" if o["sans_films"] else ffmpeg_manque()
        if o["sans_films"]:
            dire(t("  Laissés de côté (--sans-films)", "  Skipped (--sans-films)"))
        elif manque:
            dire("  " + manque)
            avertissements.append(t("Films : pas faits. ", "Movies: not made. ") + manque)
        else:
            convertir_films(image, langue, cle, o["refaire"])
    if avec_programme:
        etape(t("Compilateur (une seule fois, 100 Mo à télécharger)", "Compiler (only once, 100 MB to download)"))
        installer_sdk()
        etape(t("Bibliothèques (une seule fois)", "Libraries (only once)"))
        installer_bibliotheques()
        etape(t("Programme", "Program"))
        habiller(fabriquer_programme(), o["accueil_neutre"])
    dire("\n" + "=" * 72)
    for a in avertissements:
        dire(a)
    if avec_programme:
        dire(t(f"Prêt, dans {SORTIE} :", f"Ready, in {SORTIE}:"))
        dire(t("  1. sm2vita.vpk : copie-le n'importe où sur la Vita et installe-le avec VitaShell.",
               "  1. sm2vita.vpk: copy it anywhere on the Vita and install it with VitaShell."))
        dire(t("  2. le dossier sm2vita : copie-le dans ux0:data/ (on doit y trouver ux0:data/sm2vita/AMALGA.PAK).",
               "  2. the sm2vita folder: copy it into ux0:data/ (you should get ux0:data/sm2vita/AMALGA.PAK)."))
    dire(t("Ces fichiers viennent de ton disque : garde-les pour toi, ne les publie pas.", "These files come from your disc: keep them to yourself, do not publish them."))


def deja_tout():
    return (DONNEES / "AMALGA.PAK").is_file() and (DONNEES / "SONS.PAK").is_file()


def lire_options(mots):
    o = {"image": None, "langue": None, "voix": None, "sans_films": False, "sans_sons": False, "accueil_neutre": False, "programme": False, "donnees": False,
         "refaire": False, "verifier": False}
    global ANGLAIS
    ANGLAIS = "--english" in mots or ("--francais" not in mots and langue_ordinateur() not in ("", "FR"))
    reste = [m for m in mots if m not in ("--english", "--francais")]
    while reste:
        m = reste.pop(0)
        if m in ("--langue", "--voix") and reste:
            o[m[2:]] = reste.pop(0).upper()
            if o[m[2:]] not in LANGUES:
                raise Arret(t(f"Langue inconnue. Choix : {', '.join(LANGUES)}.", f"Unknown language. Choose from: {', '.join(LANGUES)}."))
        elif m.startswith("--") and m[2:].replace("-", "_") in o and isinstance(o[m[2:].replace("-", "_")], bool):
            o[m[2:].replace("-", "_")] = True
        elif not m.startswith("-") and o["image"] is None:
            o["image"] = m
        else:
            raise Arret(__doc__.strip())
    return o


def main(mots):
    for f in (sys.stdout, sys.stderr):
        if hasattr(f, "reconfigure"):
            f.reconfigure(encoding="utf-8", errors="replace")
    if sys.version_info < (3, 8):
        print("Python 3.8 ou plus / Python 3.8 or later")
        return 1
    if "--english" in mots and ("--help" in mots or "-h" in mots):
        print("Builds SM2 Vita from YOUR Spider-Man 2 (PS2) disc. See README.md for the options.")
    if "-h" in mots or "--help" in mots or "--aide" in mots:
        print(__doc__.strip())
        return 0
    from disque import ErreurDisque
    try:
        tout(lire_options(mots))
    except (Arret, ErreurDisque) as e:
        dire("\n" + str(e))
        return 1
    except KeyboardInterrupt:
        dire(t("\nArrêté. Relance quand tu veux : ce qui est fini n'est pas refait.", "\nStopped. Run again any time: finished steps are not redone."))
        return 130
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
