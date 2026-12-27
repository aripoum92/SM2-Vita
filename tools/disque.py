#!/usr/bin/env python3
"""Lit une image de disque PS2 sans l'extraire (Python seul, aucune dépendance).

    python3 tools/disque.py resume  IMAGE              version du jeu, fichiers, exécutable
    python3 tools/disque.py extraire IMAGE FICHIER DOSSIER   copie un seul fichier

L'image peut être en secteurs de 2048 octets (.iso) ou 2352 (.bin).
"""
import hashlib
import struct
import sys
from pathlib import Path

VERSIONS = {
    "SLUS-20776": "États-Unis (NTSC)",
    "SLES-52372": "Europe (PAL)",
    "SLES-52493": "Europe (PAL)",
    "SLPM-66121": "Japon (NTSC), réédition Taito Best",
}
# SHA-1 de l'exécutable américain publié par le projet Spider2Decomp.
SHA1_US = "6edceac6f639c10a6409423485696a5c027fca14"
AUTRES_FORMATS = {b"7z\xbc\xaf\x27\x1c": "archive 7z", b"PK\x03\x04": "archive zip", b"Rar!": "archive rar",
                  b"MComprHD": "image CHD", b"CISO": "image CSO"}


class ErreurDisque(Exception):
    pass


class Lecteur:
    """Un fichier ouvert, à employer avec « with » : Windows refuse d'effacer ou de renommer ce qui l'est encore."""

    def fermer(self):
        self.f.close()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.fermer()


class Disque(Lecteur):
    def __init__(self, chemin):
        self.chemin = Path(chemin)
        self.f = open(self.chemin, "rb")
        try:
            self._reconnaitre()
        except BaseException:
            self.fermer()
            raise

    def _reconnaitre(self):
        self.taille = self.chemin.stat().st_size
        debut = self.f.read(16)
        for signature, nom in AUTRES_FORMATS.items():
            if debut.startswith(signature):
                raise ErreurDisque(f"{nom} : il faut d'abord en sortir l'image .iso")
        for self.pas, self.decalage in ((2048, 0), (2352, 24), (2352, 16)):
            if self.lire_secteurs(16, 1)[1:6] == b"CD001":
                break
        else:
            raise ErreurDisque("pas une image de disque ISO 9660 (ou téléchargement à peine commencé)")
        pvd = self.lire_secteurs(16, 1)
        self.secteurs = struct.unpack_from("<I", pvd, 80)[0]
        self.racine = struct.unpack_from("<I", pvd, 156 + 2)[0], struct.unpack_from("<I", pvd, 156 + 10)[0]

    def lire_secteurs(self, premier, nombre):
        if self.pas == 2048:
            self.f.seek(premier * 2048)
            return self.f.read(nombre * 2048)
        morceaux = []
        for s in range(premier, premier + nombre):
            self.f.seek(s * self.pas + self.decalage)
            morceaux.append(self.f.read(2048))
        return b"".join(morceaux)

    @property
    def manquant(self):
        """Octets absents par rapport à la taille annoncée par le disque."""
        return max(0, self.secteurs * self.pas - self.taille)

    def fichiers(self):
        """[(chemin, secteur, taille)] de tout le disque, dans l'ordre des dossiers."""
        sortie, vus = [], set()

        def parcourir(secteur, taille, prefixe):
            if secteur in vus:
                return
            vus.add(secteur)
            donnees = self.lire_secteurs(secteur, (taille + 2047) // 2048)
            p = 0
            while p < min(taille, len(donnees)):
                n = donnees[p]
                if n == 0:                       # les entrées ne chevauchent pas deux secteurs
                    p = (p // 2048 + 1) * 2048
                    continue
                if n < 34 or p + n > len(donnees):
                    raise ErreurDisque(f"dossier « {prefixe or '/'} » illisible")
                s, t = struct.unpack_from("<I", donnees, p + 2)[0], struct.unpack_from("<I", donnees, p + 10)[0]
                drapeaux, ln = donnees[p + 25], donnees[p + 32]
                brut = donnees[p + 33:p + 33 + ln]
                p += n
                if brut in (b"\0", b"\1"):
                    continue
                nom = prefixe + brut.decode("latin-1").split(";")[0]
                if drapeaux & 2:
                    parcourir(s, t, nom + "/")
                else:
                    sortie.append((nom, s, t))

        parcourir(*self.racine, "")
        return sortie

    def trouver(self, nom):
        for chemin, s, t in self.fichiers():
            if chemin.upper() == nom.upper().replace("\\", "/").lstrip("/"):
                return chemin, s, t
        raise ErreurDisque(f"« {nom} » n'est pas sur le disque")

    def morceaux(self, secteur, taille, bloc=512):
        reste = taille
        while reste:
            n = min(bloc, (reste + 2047) // 2048)
            d = self.lire_secteurs(secteur, n)[:reste]
            if len(d) < min(reste, n * 2048):
                raise ErreurDisque("fichier coupé : image incomplète")
            yield d
            secteur += n
            reste -= len(d)

    def lire(self, nom):
        _, s, t = self.trouver(nom)
        return b"".join(self.morceaux(s, t))

    def executable(self):
        """Nom de l'exécutable principal, donné par la ligne BOOT2 de SYSTEM.CNF."""
        for ligne in self.lire("SYSTEM.CNF").decode("latin-1").splitlines():
            cle, _, valeur = ligne.partition("=")
            if cle.strip().upper() == "BOOT2":
                return valeur.strip().split(":")[-1].lstrip("\\/").split(";")[0]
        raise ErreurDisque("SYSTEM.CNF sans ligne BOOT2 : ce n'est pas un disque PS2")


def numero(executable):
    """SLES_524.93 -> SLES-52493"""
    return executable.upper().replace("_", "-").replace(".", "")


def infos_elf(d):
    if d[:4] != b"\x7fELF":
        raise ErreurDisque("l'exécutable n'est pas un ELF")
    entree, = struct.unpack_from("<I", d, 24)
    table, = struct.unpack_from("<I", d, 32)
    pas, nombre, noms = struct.unpack_from("<HHH", d, 46)
    sections = []
    if nombre and table + pas * nombre <= len(d):
        brutes = [struct.unpack_from("<10I", d, table + i * pas) for i in range(nombre)]
        base = brutes[noms][4] if noms < nombre else 0
        for b in brutes:
            fin = d.find(b"\0", base + b[0])
            sections.append((d[base + b[0]:fin].decode("latin-1"), b[1], b[3], b[5]))
    symboles = sum(t // 16 for _, genre, _, t in sections if genre == 2)
    return {"entree": entree, "sections": sections, "symboles": symboles}


def milliers(n):
    return f"{n:,}".replace(",", " ")


def resume(chemin):
    with Disque(chemin) as d:
        _resume(d)


def _resume(d):
    if d.manquant:
        print(f"IMAGE INCOMPLÈTE : il manque {d.manquant / 1e6:.0f} Mo sur {d.secteurs * d.pas / 1e6:.0f}.")
    exe = d.executable()
    n = numero(exe)
    print(f"Version      : {n}, {VERSIONS.get(n, 'inconnue de cet outil')}")
    fichiers = d.fichiers()
    print(f"Fichiers     : {len(fichiers)}, {sum(t for _, _, t in fichiers) / 1e6:.0f} Mo")
    for nom, _, t in sorted(fichiers, key=lambda x: -x[2])[:12]:
        print(f"  {milliers(t):>13}  {nom}")
    contenu = d.lire(exe)
    sha1 = hashlib.sha1(contenu).hexdigest()
    i = infos_elf(contenu)
    print(f"Exécutable   : {exe}, {milliers(len(contenu))} octets, entrée 0x{i['entree']:08X}")
    print(f"SHA-1        : {sha1}")
    print(f"Symboles     : {i['symboles'] or 'aucun'}")
    print(f"Sections     : {' '.join(s[0] for s in i['sections'] if s[0])}")
    print("Spider2Decomp: " + ("même exécutable, utilisable directement" if sha1 == SHA1_US
                              else "exécutable différent, il faudra faire correspondre les fonctions"))


def extraire(chemin, nom, dossier):
    with Disque(chemin) as d:
        complet, s, t = d.trouver(nom)
        cible = Path(dossier) / Path(complet).name
        if cible.exists():
            raise ErreurDisque(f"{cible} existe déjà")
        cible.parent.mkdir(parents=True, exist_ok=True)
        with open(cible, "wb") as f:
            for m in d.morceaux(s, t):
                f.write(m)
        print(f"{cible} : {t} octets")


def main(args):
    try:
        if len(args) == 2 and args[0] == "resume":
            resume(args[1])
        elif len(args) == 4 and args[0] == "extraire":
            extraire(*args[1:])
        else:
            print(__doc__.strip())
            return 2
    except (ErreurDisque, OSError) as e:
        print(f"Erreur : {e}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
