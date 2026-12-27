#!/usr/bin/env python3
"""Sons de Spider-Man 2 (SOUNDS.PAK), lus directement dans l'image du disque.

    python3 tools/sons.py liste    IMAGE [mot]            banques, ou sons dont le nom contient le mot
    python3 tools/sons.py ecouter  IMAGE BANQUE SON SORTIE.wav
    python3 tools/sons.py preparer IMAGE SORTIE.PAK [FR]  paquet réduit pour la Vita, voix de la langue choisie

SOUNDS.PAK : répertoire à 0x258, une entrée de 0x28 octets par banque (nom, drapeaux, position, taille), puis les banques
« WAVEBK11 » bout à bout. Le paquet réduit garde ce format : le moteur lit aussi bien l'un que l'autre.
"""
import re
import struct
import sys
import wave
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from disque import Disque, ErreurDisque, Lecteur  # noqa: E402

REPERTOIRE, ENTREE, SON = 0x258, 0x28, 0x28
SECTEUR = 0x800
FLUX, BOUCLE = 0x02, 0x08

# Ce qui sert dans la ville : (banque, motif des noms gardés).
CHOIX = [
    ("CITY", r"."),
    ("TIMED_ARENA_00", r"^IMP_"),
    ("STREAMS_SFX", r"."),
    ("STREAMS_INTERFACE", r"."),
    ("STREAMS_MUSIC", r"."),
    ("STREAMS_AMBIENT1", r"^BG_(OCEAN|MT_DAY|MT_HIGH|MT_LN_STREET|MT_EVE|DT_DAY|DT_LN_STREET|EB_DAY|CENTRALPARK_NIGHT|DO|BA|GY|MY|JE)"),
    ("STREAMS_AMBIENT2", r"^BG_(OCEAN|MT_DAY|DT_DAY|CENTRALPARK_DAY|CENTRALPARK_POND_DAY|DAY_PIER|BA|OC|DA|RE|PI)"),
    ("STREAMS_MISC_{langue}", r"."),
    ("STREAMS_VOICE_{langue}", r"."),
]


def u32(b, p):
    return struct.unpack_from("<I", b, p)[0]


def texte(b, p):
    return b[p:b.index(b"\0", p)].decode("latin1")


class Paquet(Lecteur):
    """SOUNDS.PAK, dans l'image du disque ou comme simple fichier."""

    def __init__(self, chemin):
        self.f = open(chemin, "rb")
        self.debut = 0
        if b"WAVEBK11" not in self.f.read(0x20000):         # pas le paquet lui-même : c'est donc l'image du disque
            with Disque(chemin) as d:
                self.debut = d.trouver("SOUNDS.PAK")[1] * 2048
            if d.pas != 2048:
                raise ErreurDisque("il faut une image à secteurs de 2048 octets (.iso)")
        tete = self.lire(0, 0x20000)
        self.base = tete.index(b"WAVEBK11")
        self.banques = {}
        for p in range(REPERTOIRE, self.base, ENTREE):
            nom = tete[p:p + 0x1C].split(b"\0")[0].decode("latin1")
            if not nom:
                break
            _, position, taille = struct.unpack_from("<3I", tete, p + 0x1C)
            self.banques[nom] = (self.base + position, taille)

    def lire(self, position, taille):
        self.f.seek(self.debut + position)
        return self.f.read(taille)

    def sons(self, banque):
        base, _ = self.banques[banque]
        t = self.lire(base, 0x80)
        if t[:8] != b"WAVEBK11":
            raise ErreurDisque(f"banque {banque} illisible")
        tete = self.lire(base, u32(t, 0x10))
        table, noms = u32(tete, 0x44), u32(tete, 0x64)
        for i in range(u32(tete, 0x40)):
            r = tete[table + i * SON:table + (i + 1) * SON]
            depart = u32(r, 0x1C) + (0 if r[5] & FLUX else len(tete))
            yield {"nom": texte(tete, noms + u32(r, 0)), "codec": r[4], "drapeaux": r[5], "canaux": 2 if r[6] == 3 else 1,
                   "octets": u32(r, 8), "echantillons": u32(r, 12), "genre": texte(tete, noms + u32(r, 16)),
                   "position": base + depart, "taux": u32(r, 0x20)}


def decoder(donnees, canaux):
    """ADPCM de la PS2 : blocs de 16 octets pour 28 échantillons ; stéréo par tranches de 0x800 octets."""
    k1, k2 = (0, 60, 115, 98, 122), (0, 0, -52, -55, -60)
    pistes = [donnees] if canaux == 1 else [
        b"".join(donnees[i + c * SECTEUR:i + (c + 1) * SECTEUR] for i in range(0, len(donnees), 2 * SECTEUR)) for c in (0, 1)]
    sortie = []
    for piste in pistes:
        a = b = 0
        s = []
        for p in range(0, len(piste) - 15, 16):
            decalage, filtre = piste[p] & 15, min(piste[p] >> 4, 4)
            for o in piste[p + 2:p + 16]:
                for n in (o & 15, o >> 4):
                    v = ((n - 16 if n > 7 else n) << 12 >> decalage) + ((a * k1[filtre] + b * k2[filtre] + 32) >> 6)
                    a, b = max(-32768, min(32767, v)), a
                    s.append(a)
        sortie.append(s)
    return sortie


def liste(p, mot):
    for b in p.banques:
        sons = list(p.sons(b))
        if not mot:
            print(f"{b:26} {len(sons):5} sons {sum(s['echantillons'] / max(s['taux'], 1) for s in sons) / 60:7.1f} min {p.banques[b][1] / 1e6:7.1f} Mo")
        for s in sons if mot else []:
            if mot.upper() in s["nom"]:
                print(f"{b:26} {s['nom']:32} {s['echantillons'] / max(s['taux'], 1):6.1f} s {s['taux']:6} Hz {s['canaux']} canal/canaux")


def ecouter(p, banque, nom, sortie):
    s = next(x for x in p.sons(banque) if x["nom"] == nom.upper())
    pistes = decoder(p.lire(s["position"], s["octets"]), s["canaux"])
    n = min(s["echantillons"], *map(len, pistes))
    with wave.open(sortie, "wb") as w:
        w.setparams((s["canaux"], 2, s["taux"], n, "NONE", ""))
        w.writeframes(struct.pack(f"<{n * s['canaux']}h", *(x for t in zip(*(q[:n] for q in pistes)) for x in t)))
    print(f"{sortie} : {n / s['taux']:.1f} s")


def aligner(n):
    return (n + SECTEUR - 1) // SECTEUR * SECTEUR


def banque_reduite(nom, sons):
    """Entête d'une banque où tous les sons sont lus à la demande ; rend l'entête et les positions des données."""
    noms, table = bytearray(), bytearray()
    places = {}

    def chaine(s):
        if s not in places:
            places[s] = len(noms)
            noms.extend(s.encode("latin1") + b"\0")
        return places[s]
    for s in sons:
        chaine(s["nom"]), chaine(s["genre"])
    debut_noms = 0x80 + len(sons) * SON
    entete = aligner(debut_noms + len(noms))
    position, departs = entete, []
    for s in sons:
        departs.append(position)
        r = bytearray(SON)
        struct.pack_into("<I4B2IIiiII", r, 0, chaine(s["nom"]), s["codec"], s["drapeaux"] | FLUX, 3 if s["canaux"] == 2 else 0, 0,
                         s["octets"], s["echantillons"], chaine(s["genre"]), 0, -1, position, s["taux"])
        table += r
        position = aligner(position + s["octets"])
    t = bytearray(entete)
    t[0:8] = b"WAVEBK11"
    struct.pack_into("<3I", t, 0x10, entete, position - entete, position)
    t[0x20:0x20 + len(nom)] = nom.encode()
    struct.pack_into("<2I", t, 0x40, len(sons), 0x80)
    struct.pack_into("<2I", t, 0x60, len(noms), debut_noms)
    t[0x80:0x80 + len(table)] = table
    t[debut_noms:debut_noms + len(noms)] = noms
    return bytes(t), departs, position


def preparer(p, sortie, langue="FR"):
    choix = []
    for banque, motif in CHOIX:
        if banque.startswith("STREAMS_VOICE") and banque.format(langue=langue) not in p.banques:
            debut = banque.split("{")[0]
            raise ErreurDisque(f"voix {langue} absentes ; langues du disque : " + ", ".join(b[len(debut):] for b in p.banques if b.startswith(debut)))
        banque = banque.format(langue=langue)
        if banque not in p.banques:
            continue
        sons = [s for s in p.sons(banque) if re.search(motif, s["nom"])]
        if sons:
            choix.append((banque, sons))
    # Voix et musiques des scènes, bruitages propres à chaque mission : les banques de la langue, ou celles qui n'en portent aucune.
    deja = {b for b, _ in choix}
    scenes = [b for b in p.banques if b.startswith("STREAMS_SCENE") or (not b.startswith("STREAMS") and b not in deja)]
    langues = {b.rsplit("_", 1)[-1] for b in p.banques if b.startswith("STREAMS_VOICE_")}
    for banque in scenes:
        if banque.rsplit("_", 1)[-1] in langues - {langue}:
            continue
        sons = list(p.sons(banque))
        if sons:
            choix.append((banque, sons))
    base = aligner(REPERTOIRE + ENTREE * (len(choix) + 1))
    rep, position, entetes = bytearray(base), 0, []
    for i, (banque, sons) in enumerate(choix):
        e, departs, taille = banque_reduite(banque, sons)
        entetes.append((e, departs))
        q = REPERTOIRE + i * ENTREE
        rep[q:q + len(banque)] = banque.encode()
        struct.pack_into("<3I", rep, q + 0x1C, 0, position, taille)
        position += taille
    with open(sortie, "wb") as f:
        f.write(rep)
        for (banque, sons), (e, departs) in zip(choix, entetes):
            origine = f.tell()
            f.write(e)
            for s, d in zip(sons, departs):
                f.seek(origine + d)
                f.write(p.lire(s["position"], s["octets"]))
            f.write(b"\0" * (aligner(f.tell() - origine) - (f.tell() - origine)))
            print(f"{banque:26} {len(sons):5} sons {(f.tell() - origine) / 1e6:7.1f} Mo")
    print(f"{sortie} : {Path(sortie).stat().st_size / 1e6:.0f} Mo")


def main(a):
    actions = {"liste": (liste, 2, 3), "ecouter": (ecouter, 5, 5), "preparer": (preparer, 3, 4)}
    if len(a) < 2 or a[0] not in actions or not actions[a[0]][1] <= len(a) <= actions[a[0]][2]:
        print(__doc__)
        return 2
    try:
        with Paquet(a[1]) as p:
            if a[0] == "liste":
                liste(p, a[2] if len(a) > 2 else "")
            else:
                actions[a[0]][0](p, *a[2:])
    except (ErreurDisque, OSError) as e:
        print("Erreur :", e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
