#!/usr/bin/env python3
"""Films de Spider-Man 2 (MOVIESP.PAK), convertis pour la PS Vita.

    python3 tools/films.py lister    SOURCE [SONS]                 films, durée, et son trouvé pour chacun
    python3 tools/films.py convertir SOURCE DOSSIER [FR] [SONS]    un .mp4 par film (il faut ffmpeg)

SOURCE est MOVIESP.PAK ou l'image du disque. SONS est SOUNDS.PAK ou l'image du disque : le son des films y est rangé à part,
sous le même nom que le film. Si SOURCE est l'image, le son est pris dedans. Sans lui, les films sont muets.

MOVIESP.PAK : répertoire à 0x258, une entrée de 0x28 octets par film (nom, genre 0x1A, position, taille), données à partir de 0x800.
Un film est un fichier « ipum » : taille, largeur, hauteur, nombre d'images, puis les images au format de la puce IPU de la PS2
(25 par seconde en Europe). Le jeu l'affiche sur tout l'écran 4:3.
"""
import array
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from disque import Disque, ErreurDisque, Lecteur  # noqa: E402
import sons  # noqa: E402

REPERTOIRE, ENTREE, GENRE_FILM, CADENCE = 0x258, 0x28, 0x1A, 25
LARGEUR, HAUTEUR = 960, 544


class Films(Lecteur):
    def __init__(self, chemin):
        self.f, self.debut, self.table = open(chemin, "rb"), 0, []
        tete = self.f.read(0x800)
        self.image = tete[REPERTOIRE + 0x1F:REPERTOIRE + 0x20] != bytes([GENRE_FILM])
        if self.image:                                      # pas le paquet lui-même : c'est donc l'image du disque
            with Disque(chemin) as d:
                self.debut = d.trouver("MOVIESP.PAK")[1] * 2048
            if d.pas != 2048:
                raise ErreurDisque("il faut une image à secteurs de 2048 octets (.iso)")
            tete = self.lire(0, 0x800)
        base = struct.unpack_from("<I", tete, 0x18)[0]
        for p in range(REPERTOIRE, base - ENTREE + 1, ENTREE):
            genre, position, taille = struct.unpack_from("<3I", tete, p + 0x1C)
            if genre >> 24 != GENRE_FILM:
                break
            nom = tete[p:p + 0x1C].split(b"\0")[0].decode("latin1")
            e = self.lire(base + position, 16)
            if e[:4] != b"ipum":
                raise ErreurDisque(f"film {nom} illisible")
            _, l, h, n = struct.unpack_from("<I2HI", e, 4)
            self.table.append({"nom": re.sub(r"_PAL$", "", nom), "position": base + position, "octets": taille, "l": l, "h": h, "images": n})

    def lire(self, position, taille):
        self.f.seek(self.debut + position)
        return self.f.read(taille)


def sons_des_films(chemin, films, langue):
    """Le jeu demande le son par le nom du film (0x0038D7E0) ; la banque n'est pas connue d'avance : on les parcourt toutes."""
    p, trouves = sons.Paquet(chemin), {}
    voulus = {f["nom"].upper(): f["nom"] for f in films}
    banques = sorted((b for b in p.banques if b.startswith("STREAMS")), key=lambda b: not b.endswith("_" + langue)) \
        + [b for b in p.banques if not b.startswith("STREAMS")]
    for b in banques:
        if re.fullmatch(r"STREAMS_[A-Z]+_[A-Z]{2}", b) and not b.endswith("_" + langue):
            continue
        for s in p.sons(b):
            nom = re.sub(r"_PAL$", "", s["nom"].upper())
            if nom in voulus:
                trouves.setdefault(voulus[nom], (b, s))
    return p, trouves


def ecrire_wav(p, s, sortie):
    pistes = sons.decoder(p.lire(s["position"], s["octets"]), s["canaux"])
    n = min(s["echantillons"], *map(len, pistes))
    meles = array.array("h", bytes(2 * n * len(pistes)))
    for c, q in enumerate(pistes):
        meles[c::len(pistes)] = array.array("h", q[:n])
    if sys.byteorder == "big":
        meles.byteswap()
    with wave.open(str(sortie), "wb") as w:
        w.setparams((len(pistes), 2, s["taux"], n, "NONE", ""))
        w.writeframes(meles.tobytes())


def bandes(ffmpeg, ipu):
    """Lignes vraiment utilisées (certains films ont des bandes noires) : (haut, hauteur) ou None."""
    r = subprocess.run([ffmpeg, "-hide_banner", "-f", "ipu", "-i", str(ipu), "-vf", "select='not(mod(n,20))',cropdetect=24:2:0", "-f", "null", "-"],
                       stderr=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True, errors="replace").stderr
    vus = [tuple(map(int, m)) for m in re.findall(r"crop=(\d+):(-?\d+):(\d+):(\d+)", r)]
    vus = [v for v in vus if v[0] > 0 and v[1] > 0]
    if not vus:
        return None
    haut, bas = min(v[3] for v in vus), max(v[3] + v[1] for v in vus)
    return haut, bas - haut


def filtre(film, bande):
    l, h = film["l"], film["h"]
    haut, utile = bande or (0, h)
    if utile > h * 0.9:                                     # image pleine : 4:3, bandes à gauche et à droite
        haut, utile = 0, h
    rapport = 4 / 3 * h / utile
    lv, hv = (LARGEUR, round(LARGEUR / rapport / 2) * 2) if rapport > LARGEUR / HAUTEUR else (round(HAUTEUR * rapport / 2) * 2, HAUTEUR)
    return f"crop={l}:{utile}:0:{haut},scale={lv}:{hv}:flags=lanczos,setsar=1,pad={LARGEUR}:{HAUTEUR}:(ow-iw)/2:(oh-ih)/2,format=yuv420p"


def lister(films, son, langue="FR"):
    trouves = sons_des_films(son, films.table, langue)[1] if son else {}
    for f in films.table:
        s = trouves.get(f["nom"])
        dit = f"son {s[0]}, {s[1]['echantillons'] / max(s[1]['taux'], 1):.1f} s" if s else ("pas de son trouvé" if son else "")
        print(f"{f['nom']:18} {f['l']}x{f['h']} {f['images']:5} images {f['images'] / CADENCE:6.1f} s {f['octets'] / 1e6:6.1f} Mo  {dit}")


def convertir(films, dossier, son, langue="FR", choix=None):
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise ErreurDisque("ffmpeg est introuvable. L'installer (Mac : « brew install ffmpeg » ; Linux : paquet ffmpeg), puis recommencer.")
    Path(dossier).mkdir(parents=True, exist_ok=True)
    p, trouves = sons_des_films(son, films.table, langue) if son else (None, {})
    with tempfile.TemporaryDirectory() as t:
        ipu, wav = Path(t, "film.ipu"), Path(t, "film.wav")
        for f in films.table:
            nom, duree = f["nom"].lower(), f["images"] / CADENCE
            if choix and nom not in choix:
                continue
            ipu.write_bytes(films.lire(f["position"], f["octets"]))
            if f["nom"] in trouves:
                ecrire_wav(p, trouves[f["nom"]][1], wav)
                piste = ["-i", str(wav)]
            else:                                           # une piste muette : le lecteur de la Vita règle l'image sur le son
                piste = ["-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo"]
            sortie, brouillon = Path(dossier, nom + ".mp4"), Path(dossier, nom + ".en_cours.mp4")
            r = subprocess.run([ffmpeg, "-y", "-v", "error", "-nostdin", "-r", str(CADENCE), "-f", "ipu", "-i", str(ipu), *piste, "-map", "0:v:0", "-map", "1:a:0",
                                "-vf", filtre(f, bandes(ffmpeg, ipu)), "-c:v", "libx264", "-profile:v", "main", "-level:v", "3.1", "-preset", "medium",
                                "-crf", "20", "-maxrate", "5M", "-bufsize", "5M", "-bf", "2", "-refs", "3", "-g", str(2 * CADENCE),
                                "-c:a", "aac", "-profile:a", "aac_low", "-ar", "48000", "-ac", "2", "-b:a", "160k", "-t", f"{duree:.3f}",
                                "-movflags", "+faststart", str(brouillon)], stderr=subprocess.PIPE, text=True, errors="replace")
            if r.returncode or not brouillon.exists():
                brouillon.unlink(missing_ok=True)
                raise ErreurDisque(f"ffmpeg n'a pas pu convertir {f['nom']} : {r.stderr.strip()[-400:]}")
            brouillon.replace(sortie)
            print(f"{sortie} : {duree:.1f} s, {sortie.stat().st_size / 1e6:.1f} Mo" + ("" if f["nom"] in trouves else ", sans son"), flush=True)


def main(a):
    if len(a) < 2 or a[0] not in ("lister", "convertir") or (a[0] == "convertir" and len(a) < 3):
        print(__doc__)
        return 2
    reste = a[2:] if a[0] == "lister" else a[3:]
    langue = next((x.upper() for x in reste if re.fullmatch(r"[A-Za-z]{2}", x)), "FR")
    son = next((x for x in reste if not re.fullmatch(r"[A-Za-z]{2}", x)), None)
    try:
        films = Films(a[1])
        son = son or (a[1] if films.image else None)
        if a[0] == "lister":
            lister(films, son, langue)
        else:
            convertir(films, a[2], son, langue)
    except (ErreurDisque, OSError) as e:
        print("Erreur :", e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
