#!/usr/bin/env python3
"""Associe les fonctions de la version américaine à celles de notre exécutable européen.

    python3 tools/correspondance.py SLES_523.72 reference/Spider2Decomp sortie.tsv

La liste des adresses américaines et les appels entre fonctions viennent du projet Spider2Decomp
(à cloner dans reference/, hors dépôt). Demande numpy.

1. débuts de fonctions européens : cibles de `jal` et balayage des `jr $ra` ;
2. alignement : décalage constant par morceaux, trouvé par programmation dynamique ;
3. contrôle indépendant : une fonction américaine qui en appelle d'autres doit retrouver, une fois
   transposée, exactement les mêmes appels dans notre exécutable.
"""
import bisect
import re
import struct
import sys
from pathlib import Path

import numpy as np

BASE = 0x100000


def charger_code(chemin):
    d = Path(chemin).read_bytes()
    table, = struct.unpack_from("<I", d, 32)
    pas, nombre, noms = struct.unpack_from("<HHH", d, 46)
    sections = [struct.unpack_from("<10I", d, table + i * pas) for i in range(nombre)]
    base = sections[noms][4]
    for s in sections:
        if d[base + s[0]:].startswith(b".text\0"):
            assert s[3] == BASE
            return np.frombuffer(d, "<u4", s[5] // 4, s[4])
    raise SystemExit("pas de section .text")


def debuts(code):
    """Débuts de fonctions : cibles d'appel, et ce qui suit la fin d'une fonction."""
    fin = BASE + 4 * len(code)
    appels = {int((x & 0x3FFFFFF) << 2) for x in code[code >> 26 == 3]}
    appels = {a for a in appels if BASE <= a < fin}
    r, a = set(appels), BASE + 0x200
    while a < fin:
        debut = loin = a
        r.add(a)
        while a < fin:
            i = int(code[(a - BASE) >> 2])
            op = i >> 26
            if a != debut and a in appels and a > loin:
                break
            branche = op in (4, 5, 6, 7, 20, 21, 22, 23) or (op == 1 and (i >> 16 & 31) in (0, 1, 2, 3, 16, 17, 18, 19)) \
                or (op in (17, 18) and (i >> 21 & 31) == 8)
            if branche:
                loin = max(loin, a + 4 + ((i & 0xFFFF) - ((i & 0x8000) << 1)) * 4)
            if op == 2:
                t = (i & 0x3FFFFFF) << 2
                if debut <= t < debut + 0x20000 and t not in appels:
                    loin = max(loin, t)
            if (i == 0x03E00008 or op == 2) and a >= loin:
                a += 8
                break
            a += 4
        while a < fin and code[(a - BASE) >> 2] == 0 and a not in appels:
            a += 4
    return sorted(r)


def lire_reference(dossier):
    """(adresses américaines, {fonction: fonctions appelées}) d'après les sources."""
    corps = re.compile(r'^(?:extern "C"[^\n;{}]*?|[^\s#/][^;{}\n]*?)\bfunc_([0-9A-F]{8})\s*\([^;{]*\)\s*\{', re.M)
    adresses, appels = set(), {}
    for f in sorted(Path(dossier, "src/cod").glob("*.cpp")):
        t = f.read_text(errors="replace")
        adresses |= {int(x, 16) for x in re.findall(r'INCLUDE_ASM\("[^"]+", func_([0-9A-F]{8})\)', t)}
        alias = dict(re.findall(r'\b(\w+)\s*\([^;()]*(?:\([^()]*\)[^;()]*)*\)\s*__asm__\("(func_[0-9A-F]{8})"\)', t))
        for m in corps.finditer(t):
            i, n = m.end(), 1
            while n and i < len(t):
                n += (t[i] == "{") - (t[i] == "}")
                i += 1
            a = int(m[1], 16)
            adresses.add(a)
            cibles = (re.match(r"func_([0-9A-F]{8})", alias.get(x, x)) for x in re.findall(r"\b(\w+)\s*\(", t[m.end():i]))
            appels[a] = {int(c[1], 16) for c in cibles if c}
    return sorted(adresses), appels


def aligner(us, eu, etendue=0x3000, saut=2.5):
    r = etendue // 4
    n = 2 * r + 1
    est = np.zeros((max(us[-1], eu[-1]) - BASE) // 4 + 2 * n, bool)
    for a in eu:
        est[(a - BASE) // 4 + r] = True
    cout, reste, meilleur = np.zeros(n), np.zeros((len(us), n), bool), np.zeros(len(us), int)
    for i, u in enumerate(us):
        k = (u - BASE) // 4
        b = int(cout.argmin())
        reste[i], meilleur[i] = cout <= cout[b] + saut, b
        cout = np.where(reste[i], cout, cout[b] + saut) + ~est[k:k + n]
    s, sortie, connus = int(cout.argmin()), {}, set(eu)
    for i in range(len(us) - 1, -1, -1):
        v = us[i] + (s - r) * 4
        if v in connus:
            sortie[us[i]] = v
        if not reste[i, s]:
            s = int(meilleur[i])
    return sortie


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    code = charger_code(sys.argv[1])
    eu = debuts(code)
    us, appels = lire_reference(sys.argv[2])
    lien = aligner(us, eu)

    def appelees(a):
        i = bisect.bisect_right(eu, a)
        m = code[(a - BASE) >> 2:((eu[i] if i < len(eu) else BASE + 4 * len(code)) - BASE) >> 2]
        return {int((x & 0x3FFFFFF) << 2) for x in m[(m >> 26 == 3) | (m >> 26 == 2)]}

    controles = {u: {lien.get(c) for c in s} <= appelees(lien[u]) for u, s in appels.items() if s and u in lien}
    confirmees = {x for u, ok in controles.items() if ok for x in appels[u] | {u}}
    with open(sys.argv[3], "w") as f:
        f.write("us\teu\tstatut\n")
        for u in sorted(lien):
            f.write(f"{u:08X}\t{lien[u]:08X}\t{'confirmé' if u in confirmees else 'hypothèse'}\n")
    print(f"{len(us)} fonctions américaines, {len(eu)} débuts européens, {len(lien)} associées")
    print(f"contrôle par les appels : {sum(controles.values())} appelants justes sur {len(controles)}, {len(confirmees)} fonctions confirmées")


if __name__ == "__main__":
    main()
