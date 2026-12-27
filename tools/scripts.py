#!/usr/bin/env python3
"""Scripts du jeu (ressources de type 0x0C d'AMALGA.PAK) : missions, défis, objets, circulation des trains...

    python3 tools/scripts.py liste   AMALGA.PAK [mot]              scripts, ou fonctions dont le nom contient le mot
    python3 tools/scripts.py lire    AMALGA.PAK PAQUET SCRIPT [fonction]   instructions, une par ligne
    python3 tools/scripts.py natives AMALGA.PAK                    fonctions du moteur appelées, par fréquence
    python3 tools/scripts.py mesurer AMALGA.PAK                    contrôle de tout le disque

Le jeu exécute ces scripts avec une machine à pile (0x00422764 dans notre exécutable). Un mot de 16 bits donne l'instruction
(7 bits), le genre d'argument (5 bits) et la taille en octets (4 bits) ; l'argument suit, sur 0, 2 ou 4 octets.
"""
import collections
import re
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from disque import Lecteur  # noqa: E402

ENTETE, CODE = 0x800, 0x68
T_SCRIPT = 0x0C
NOMS = {0: "add", 1: "et", 2: "si_faux", 3: "saut", 4: "native", 5: "appel", 6: "fil", 7: "fil_de", 8: "moins_un", 9: "div", 10: "double",
        11: "egal", 12: "sup_egal", 13: "sup", 14: "plus_un", 15: "fin", 16: "inf_egal", 18: "non", 20: "inf", 21: "reste", 22: "mult",
        23: "different", 24: "oppose", 26: "inverse_bits", 27: "ou", 28: "retire", 29: "pousse", 30: "retour", 31: "decale_g", 32: "decale_d",
        33: "reserve", 34: "sous", 35: "ou_exclusif", 36: "texte_egal", 37: "texte_different", 40: "op40", 41: "op41", 42: "evenement_attendu_de",
        43: "evenement_attendu", 44: "evenement_de", 45: "evenement", 46: "tue_fils_de", 47: "si_faux_garde", 48: "nombre_en_texte",
        49: "vecteur_en_texte", 50: "joint_textes", 51: "op51", 52: "op52", 53: "pousse_case", 54: "indice", 55: "op55", 56: "retire_case",
        63: "dors_fin"}
# genre d'argument -> octets qui suivent l'instruction
SUITE = {0: 0, 1: 4, 2: 4, 3: 4, 4: 2, 5: 2, 6: 2, 7: 2, 8: 4, 9: 4, 10: 4, 11: 4, 12: 0, 13: 0, 14: 0, 15: 2, 16: 2, 17: 4}
ARGUMENTS = {0: "", 1: "nombre", 2: "mot", 3: "texte", 4: "taille", 5: "vers", 6: "pile", 7: "membre", 8: "statique", 9: "fonction", 10: "native",
             11: "objet nommé", 12: "a12", 13: "a13", 14: "a14", 15: "signal", 16: "cadre", 17: "partage"}

Fonction = collections.namedtuple("Fonction", "objet signature parametres debut mots drapeaux")
Instruction = collections.namedtuple("Instruction", "place op genre taille valeur")


def u32(b, p):
    return struct.unpack_from("<I", b, p)[0]


class Archive(Lecteur):
    def __init__(self, chemin):
        self.f = open(chemin, "rb")
        tete = self.f.read(0x30)
        self.base = u32(tete, 0x10)
        self.f.seek(0)
        t = self.f.read(self.base)
        self.paquets = {}
        for p in range(0x30, self.base - 0x37, 0x38):
            nom = t[p:p + 0x1C].split(b"\0")[0].decode("latin1")
            if nom and u32(t, p + 0x1C) == 0x13000000:
                self.paquets.setdefault(nom, struct.unpack_from("<2I", t, p + 0x20))

    def ressources(self, paquet, genre):
        position, taille = self.paquets[paquet]
        self.f.seek(self.base + position)
        b = self.f.read(taille)
        debut, p = u32(b, 0x18), 0x30
        while p + 0x28 <= debut:                     # entrées de 0x28 octets, avec des trous entre les genres
            nom, (t, d, n) = b[p:p + 0x1C], struct.unpack_from("<3I", b, p + 0x1C)
            if n and debut + d + n <= len(b) and re.fullmatch(rb"[A-Z0-9_.\-]{2,27}\0+", nom):
                if t >> 24 == genre:
                    yield nom.split(b"\0")[0].decode(), b[debut + d:debut + d + n]
                p += 0x28
            else:
                p += 4


class Script:
    def __init__(self, b):
        self.b = b
        self.nom = b[0x10:0x2C].split(b"\0")[0].decode("latin1")
        self.octets, self.nb_objets, self.nb_textes, self.nb_variables = u32(b, 0x34), u32(b, 0x40), u32(b, 0x4C), u32(b, 0x54)
        self.fonctions, self.textes = [], []
        self._fonctions()
        self._textes()
        # Les objets sont dans un ordre quelconque ; une table donne ensuite la place de l'objet numéro 0, 1, 2...
        noms = list(dict.fromkeys(f.objet for f in self.fonctions))
        ordre = struct.unpack_from(f"<{len(noms)}I", b, self.fin_fonctions)
        self.objets = [[f for f in self.fonctions if f.objet == noms[k]] for k in ordre if k < len(noms)]

    def _chaine(self, p):
        n = u32(self.b, p)
        if not 0 < n < 512 or p + 4 + n > len(self.b) or self.b[p + 3 + n]:
            return None, p
        s = self.b[p + 4:p + 3 + n]
        return (s.decode("latin1"), p + 4 + (n + 3 & ~3)) if 0 not in s else (None, p)

    def _fonctions(self):
        """Une fonction : propriétaire, nom, octets de paramètres, début, mots, 0, 0, drapeaux, puis sa signature."""
        b, p, objet = self.b, CODE + self.octets + 3 & ~3, ""
        self.fin_fonctions = p
        while p + 0x24 <= len(b):
            _, _, parametres, debut, mots, z0, z1, drapeaux = struct.unpack_from("<8I", b, p)
            s, q = self._chaine(p + 0x20)
            if s and s.endswith(")") and "(" in s and debut + 2 * mots <= self.octets and mots and drapeaux < 0x100:
                self.fonctions.append(Fonction(objet, s, parametres, debut, mots, drapeaux))
                p = self.fin_fonctions = q
                continue
            nom = re.match(rb"([A-Za-z_]\w{2,58})\0+", b[p:p + 0x3C])          # champ de 0x3C octets, complété par des zéros
            if nom and nom.end() == 0x3C:
                objet = nom[1].decode()
                p += len(objet) + 4 & ~3
            else:
                p += 4

    def _textes(self):
        """La table des textes : `nb_textes` chaînes à la suite. On la cherche après la dernière fonction."""
        b = self.b
        if not self.nb_textes:
            return
        for p in range(self.fin_fonctions + 4 * self.nb_objets + 0x20 + 4 * self.nb_textes, len(b) - 4, 4):
            q, l = p, []
            while len(l) < self.nb_textes and q + 5 <= len(b):
                s, r = self._chaine(q)
                if s is None:
                    if u32(b, q) == 1 and b[q + 4] == 0:
                        s, r = "", q + 8
                    else:
                        break
                l.append(s)
                q = r
            if len(l) == self.nb_textes:
                self.textes = l
                return

    def instructions(self, f):
        p, fin = CODE + f.debut, CODE + f.debut + 2 * f.mots
        while p < fin:
            m = struct.unpack_from("<H", self.b, p)[0]
            op, genre, taille = m >> 9, m >> 4 & 31, m & 15
            place = p - CODE
            p += 2
            n = SUITE.get(genre)
            if n is None or op not in NOMS or p + n > fin:
                yield Instruction(place, op, genre, taille, None)
                return
            v = None
            if n == 2:
                v = struct.unpack_from("<h", self.b, p)[0]
            elif n == 4:
                haut, bas = struct.unpack_from("<2H", self.b, p)
                v = haut << 16 | bas
            p += n
            yield Instruction(place, op, genre, taille, v)

    def montrer(self, i):
        """Texte d'une instruction."""
        v, g = i.valeur, i.genre
        if v is None:
            a = "" if g == 0 else ARGUMENTS.get(g, "?")
        elif g == 1:
            a = f"{struct.unpack('<f', struct.pack('<I', v))[0]:g}"
        elif g == 3:
            a = repr(self.textes[v >> 16]) if v >> 16 < len(self.textes) else f"texte n° {v >> 16}"
        elif g == 5:
            a = f"vers {i.place + 4 + v:X}"
        elif g == 10:
            a = f"{v >> 16}.{v & 0xFFFF}"
        elif g == 9:
            a = self.nom_de(v)
        else:
            a = f"{ARGUMENTS.get(g, g)} {v if g in (4, 6, 7, 15, 16) else hex(v)}"
        return f"{NOMS.get(i.op, i.op)}{'' if i.taille == 4 else '.' + str(i.taille)} {a}".rstrip()

    def nom_de(self, v):
        o, n = v >> 16, v & 0xFFFF
        if o >= len(self.objets) or n >= len(self.objets[o]):
            return f"fonction {o}.{n} ?"
        f = self.objets[o][n]
        return f"{f.objet}::{f.signature}"


def tous(a):
    for paquet in a.paquets:
        for nom, b in a.ressources(paquet, T_SCRIPT):
            yield paquet, nom, Script(b)


def liste(a, mot=""):
    for paquet, nom, s in tous(a):
        if not mot:
            print(f"{paquet:28} {nom:28} {len(s.fonctions):4} fonctions {s.octets:7} octets, {s.nb_objets} objets")
        for f in s.fonctions if mot else []:
            if mot.lower() in f.signature.lower() or mot.lower() in f.objet.lower():
                print(f"{paquet:28} {nom:28} {f.objet}::{f.signature}")


def lire(a, paquet, script, fonction=""):
    for nom, b in a.ressources(paquet.upper(), T_SCRIPT):
        if nom != script.upper():
            continue
        s = Script(b)
        for f in s.fonctions:
            if fonction.lower() not in f.signature.lower():
                continue
            print(f"\n{f.objet}::{f.signature}   ({f.parametres} octets de paramètres, drapeaux {f.drapeaux})")
            for i in s.instructions(f):
                print(f"  {i.place:6X}  {s.montrer(i)}")


def natives(a):
    c, ou = collections.Counter(), collections.defaultdict(set)
    for paquet, nom, s in tous(a):
        for f in s.fonctions:
            for i in s.instructions(f):
                if i.genre == 10 and i.valeur is not None:
                    c[i.valeur] += 1
                    ou[i.valeur].add(nom)
    for v, n in c.most_common():
        print(f"{v >> 16:3}.{v & 0xFFFF:<4} {n:6} appels dans {len(ou[v]):3} scripts")
    print(len(c), "fonctions différentes")


def mesurer(a):
    r = collections.Counter()
    for paquet, nom, s in tous(a):
        r["scripts"] += 1
        r["fonctions"] += len(s.fonctions)
        r["octets de code"] += s.octets
        r["textes"] += len(s.textes)
        r["scripts sans leurs textes"] += len(s.textes) != s.nb_textes
        couvert = sorted((f.debut, f.debut + 2 * f.mots) for f in s.fonctions)
        fin = 0
        for d, e in couvert:
            r["trous entre fonctions"] += d != fin
            fin = e
        r["scripts entièrement découpés"] += fin == s.octets
        for f in s.fonctions:
            l = list(s.instructions(f))
            r["instructions"] += len(l)
            r["instructions inconnues"] += any(i.op not in NOMS or i.genre not in SUITE for i in l)
            r["appels vers une fonction absente"] += sum(i.genre == 9 and s.nom_de(i.valeur).endswith("?") for i in l)
            r["fonctions coupées"] += not l or l[-1].valeur is None and SUITE.get(l[-1].genre, 1) > 0
    for k, v in r.items():
        print(f"{v:9} {k}")


def main(a):
    actions = {"liste": (liste, 2, 3), "lire": (lire, 4, 5), "natives": (natives, 2, 2), "mesurer": (mesurer, 2, 2)}
    if len(a) < 2 or a[0] not in actions or not actions[a[0]][1] <= len(a) <= actions[a[0]][2]:
        print(__doc__)
        return 2
    try:
        actions[a[0]][0](Archive(a[1]), *a[2:])
    except (OSError, KeyError, struct.error) as e:
        print("Erreur :", e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
