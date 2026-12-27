#!/usr/bin/env python3
"""Noms des variables que partagent les scripts du jeu et le moteur, lus sur le disque (paquet CITY, ressources MASTER 0x23 et 0x24).

    python3 variables.py AMALGA.PAK [mot...]

SV : variables gardées avec la partie, `partage(1)` ; GV : variables communes, `partage(0)`. Place en octets, hexadécimal.
"""
import struct, sys
from scripts import Archive


def table(archive, genre):
    d = bytes(dict(archive.ressources("CITY", genre))["MASTER"])
    taille, = struct.unpack_from("<I", d, 16)
    nombre, = struct.unpack_from("<I", d, 32)
    q = 44 + taille                      # après l'en-tête et les valeurs de départ (toutes nulles)
    p, r = q + 8 * nombre, {}
    for k in range(nombre):
        l, = struct.unpack_from("<I", d, p)
        r[d[p + 4:p + 3 + l].decode("latin1")] = struct.unpack_from("<I", d, q + 8 * k + 4)[0]
        p = (p + 4 + l + 3) & ~3
    return r


if __name__ == "__main__":
    a = Archive(sys.argv[1])
    for genre, sigle in ((0x23, "SV"), (0x24, "GV")):
        for nom, place in sorted(table(a, genre).items(), key=lambda x: x[1]):
            if len(sys.argv) < 3 or any(m in nom for m in sys.argv[2:]):
                print(f"{sigle}[{place:X}] {nom}")
