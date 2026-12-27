#!/usr/bin/env python3
"""Tests des outils sur des données fabriquées : aucun fichier du jeu.

    python3 tests/test_outils.py
"""
import contextlib
import hashlib
import io
import struct
import sys
import tarfile
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import construire
import disque
import scripts
import sons
import verifier_depot

total = erreurs = 0


def verifier(nom, obtenu, attendu):
    global total, erreurs
    total += 1
    if obtenu != attendu:
        erreurs += 1
        print(f"ÉCHEC {nom} : obtenu {obtenu!r}, attendu {attendu!r}")


def refuse(nom, fonction, extrait):
    try:
        fonction()
        verifier(nom, "accepté", extrait)
    except disque.ErreurDisque as e:
        verifier(nom, extrait in str(e), True)


def elf():
    noms = b"\0.text\0.symtab\0.shstrtab\0"
    corps = bytes(64) + noms
    table = (len(corps) + 3) // 4 * 4
    corps = corps.ljust(table, b"\0")
    s = [(0,) * 10, (1, 1, 6, 0x100000, 52, 12, 0, 0, 4, 0), (7, 2, 0, 0, 52, 48, 0, 0, 4, 16),
         (15, 3, 0, 0, 64, len(noms), 0, 0, 1, 0)]
    corps += b"".join(struct.pack("<10I", *x) for x in s)
    tete = b"\x7fELF\1\1\1".ljust(16, b"\0") + struct.pack("<HHIIIIIHHHHHH", 2, 8, 1, 0x100008, 0, table, 0, 52, 32, 0, 40, 4, 3)
    return tete + corps[52:]


def entree(nom, secteur, taille, dossier=False):
    n = 33 + len(nom)
    n += n % 2
    e = bytearray(n)
    e[0] = n
    struct.pack_into("<I", e, 2, secteur)
    struct.pack_into("<I", e, 10, taille)
    e[25] = 2 if dossier else 0
    e[32] = len(nom)
    e[33:33 + len(nom)] = nom
    return bytes(e)


def dossier(entrees):
    """Assemble un dossier en respectant la règle : pas d'entrée à cheval sur deux secteurs."""
    d = b""
    for e in entrees:
        if len(d) % 2048 + len(e) > 2048:
            d = d.ljust((len(d) // 2048 + 1) * 2048, b"\0")
        d += e
    return d.ljust((len(d) + 2047) // 2048 * 2048, b"\0")


def image(cnf, gros, nombre):
    """Racine (2 secteurs au moins), sous-dossier IRX et fichiers."""
    contenus = [(b"SYSTEM.CNF;1", cnf), (b"SLES_524.93;1", elf()), (b"AMALGA.PAK;1", gros)]
    contenus += [(f"VIDE{i:03}.DAT;1".encode(), bytes([i])) for i in range(nombre)]
    points = [entree(b"\0", 20, 0, True), entree(b"\1", 20, 0, True)]
    taille_racine = len(dossier(points + [entree(n, 0, 0) for n, _ in contenus] + [entree(b"IRX", 0, 0, True)]))
    s = 20 + taille_racine // 2048
    secteur_irx, s = s, s + 1
    blocs, racine = {}, list(points)
    for nom, c in contenus:
        racine.append(entree(nom, s, len(c)))
        blocs[s] = c
        s += (len(c) + 2047) // 2048
    racine.append(entree(b"IRX", secteur_irx, 2048, True))
    blocs[20] = dossier(racine)
    blocs[secteur_irx] = dossier(points + [entree(b"PADMAN.IRX;1", s, 5)])
    blocs[s] = b"irx!!"
    s += 1
    pvd = bytearray(2048)
    pvd[0:6] = b"\1CD001"
    struct.pack_into("<I", pvd, 80, s)
    pvd[156:190] = entree(b"\0", 20, taille_racine, True)
    blocs[16] = bytes(pvd)
    iso = bytearray(s * 2048)
    for k, c in blocs.items():
        iso[k * 2048:k * 2048 + len(c)] = c
    return bytes(iso)


def paquet_de_sons():
    """Réduit un SOUNDS.PAK fabriqué, puis relit le résultat avec le même lecteur."""
    faux = {"CITY": [("SM_A", 1, 32), ("SM_B", 1, 64)], "STREAMS_MUSIC": [("MX_SWING_X", 2, 8192), ("MX_AUTRE", 1, 32)], "STREAMS_MISC_FR": [("AUTRE_B", 1, 16), ("NAHNT001", 1, 16)], "STREAMS_VOICE_FR": [("SMJMP001A", 1, 48)]}
    with tempfile.TemporaryDirectory() as d:
        source, reduit = Path(d) / "a.pak", Path(d) / "b.pak"
        base, position, corps = 0x2800, 0, b""
        tete = bytearray(base)
        for i, (banque, liste) in enumerate(faux.items()):
            l = [{"nom": n, "genre": "ESSAI", "codec": 4, "drapeaux": 0, "canaux": c, "octets": o, "echantillons": o // c // 16 * 28, "taux": 24000}
                 for n, c, o in liste]
            e, departs, taille = sons.banque_reduite(banque, l)
            b = bytearray(taille)
            b[:len(e)] = e
            for s, p in zip(l, departs):
                b[p:p + s["octets"]] = bytes([len(s["nom"])]) * s["octets"]
            q = sons.REPERTOIRE + i * sons.ENTREE
            tete[q:q + len(banque)] = banque.encode()
            struct.pack_into("<3I", tete, q + 0x1C, 0, position, taille)
            position, corps = position + taille, corps + bytes(b)
        source.write_bytes(bytes(tete) + corps)
        with contextlib.redirect_stdout(io.StringIO()):
            r = [sons.main(["preparer", str(source), str(reduit), l]) for l in ("XX", "FR")]
        verifier("langue absente refusée, paquet de sons réduit", r, [1, 0])
        with sons.Paquet(reduit) as p:
            verifier("sons gardés", [s["nom"] for b in p.banques for s in p.sons(b)], ["SM_A", "SM_B", "MX_SWING_X", "MX_AUTRE", "AUTRE_B", "NAHNT001", "SMJMP001A"])
            s = next(p.sons("STREAMS_MUSIC"))
            verifier("données intactes", (p.lire(s["position"], s["octets"]), s["canaux"], s["taux"]), (bytes([10]) * 8192, 2, 24000))
    pistes = sons.decoder(bytes([4, 0] + [0x11] * 14) * 128 + bytes([4, 0] + [0x22] * 14) * 128, 2)
    verifier("ADPCM stéréo", (len(pistes[0]), set(pistes[0]), set(pistes[1])), (3584, {256}, {512}))


def script():
    """Un script fabriqué : objet global et un second objet, deux fonctions qui s'appellent, un texte."""
    def m(op, genre, taille=4):
        return op << 9 | genre << 4 | taille
    zebre = [m(29, 1), 0x3F80, 0, m(29, 3), 1, 0, m(4, 10), 6, 147, m(5, 9), 1, 1, m(30, 4), 0]      # 1, "bonjour", native 6.147, appel de _essai::aide
    essai, aide = [m(30, 4), 0], [m(2, 5), 0xFFFC, m(30, 4), 4]
    code = b"".join(struct.pack(f"<{len(f)}H", *f) for f in (zebre, essai, aide))

    def chaine(t):
        n = len(t) + 1
        return struct.pack("<I", n) + t.encode() + b"\0" + b"\xe3" * (-n % 4)

    def objet(nom, fonctions):
        r = nom.encode().ljust(0x3C, b"\0") + bytes(0x18)
        for signature, parametres, debut, mots in fonctions:
            r += struct.pack("<8I", 0, 0, parametres, debut, mots, 0, 0, 5) + chaine(signature)
        return r
    d = len(zebre) * 2
    b = bytearray(scripts.CODE)
    b[0x10:0x15] = b"ESSAI"
    for p, v in ((0x34, len(code)), (0x40, 2), (0x4C, 2)):
        struct.pack_into("<I", b, p, v)
    b += code + bytes(-len(code) % 4)
    b += objet("_essai", [("_essai(num)", 4, d, 2), ("aide(num)", 4, d + 4, 4)]) + objet("zebre", [("zebre()", 0, 0, len(zebre))])
    b += struct.pack("<2I", 1, 0)                             # place dans le fichier des objets numéro 0 et 1
    b += b"ESSAI".ljust(0x1C, b"\0") + struct.pack("<I", 0x0C000000) + bytes(8)
    b += chaine("rien") + chaine("bonjour")
    x = scripts.Script(bytes(b))
    verifier("script découpé", ([len(o) for o in x.objets], x.textes, sum(2 * f.mots for f in x.fonctions) == x.octets), ([1, 2], ["rien", "bonjour"], True))
    z = next(f for f in x.fonctions if f.objet == "zebre")
    verifier("instructions d'un script", [x.montrer(i) for i in x.instructions(z)],
             ["pousse 1", "pousse 'bonjour'", "native 6.147", "appel _essai::aide(num)", "retour taille 0"])
    a = next(f for f in x.fonctions if f.signature == "aide(num)")
    verifier("saut relatif", next(x.montrer(i) for i in x.instructions(a)), f"si_faux vers {a.debut:X}")
    verifier("script coupé", [i.valeur for i in x.instructions(a._replace(mots=1))], [None])


def image_accueil():
    """Une image à palette de 256 couleurs, puis son dépôt dans un vpk sans toucher au reste."""
    import livearea
    import struct as st
    import tempfile
    import zipfile
    pal = bytes(c for i in range(256) for c in (i, 0, 0, 128))
    image = bytes([0, 8, 16, 24])
    tete = bytearray(48)
    st.pack_into("<3IH", tete, 0, 48 + 4 + len(pal), len(pal), 4, 48)
    tete[18], tete[19] = 3, 5
    st.pack_into("<2H", tete, 20, 2, 2)
    l, h, o = livearea.lire_image(bytes(16) + bytes(tete) + image + pal)
    verifier("image d'accueil", (l, h, [o[i] for i in (0, 4, 8, 12)], o[3]), (2, 2, [0, 16, 8, 24], 255))
    with tempfile.TemporaryDirectory() as d:
        v = d + "/a.vpk"
        with zipfile.ZipFile(v, "w") as z:
            z.writestr("eboot.bin", b"programme")
            z.writestr("sce_sys/icon0.png", b"avant")
        livearea.habiller(v, {"sce_sys/icon0.png": b"apres"})
        with zipfile.ZipFile(v) as z:
            verifier("vpk habillé", (z.read("eboot.bin"), z.read("sce_sys/icon0.png"), len(z.namelist())), (b"programme", b"apres", 2))


def depot():
    """Le contrôle avant publication reconnaît ce qui vient du jeu, et laisse passer le reste."""
    connue = b"\x89PNG\0 neutre"
    connues = {hashlib.sha256(connue).hexdigest()}
    motif = verifier_depot.motif
    verifier("sources admises", motif("engine/core/ville.cpp", 9, b"int main;", connues), "")
    verifier("paquet du jeu refusé", motif("notes/AMALGA.PAK", 9, b"x", connues), "genre de fichier interdit")
    verifier("binaire inconnu refusé", motif("notes/essai.txt", 9, b"a\0b", connues), "fichier binaire inconnu")
    verifier("image neutre admise", motif("engine/plateformes/vita/sce_sys/icon0.png", 9, connue, connues), "")
    verifier("programme tout fait refusé", [motif(n, 9, b"x", connues) for n in ("sm2vita.vpk", "build2/eboot.bin", "a/sm2vita.velf")], ["genre de fichier interdit"] * 3)
    verifier("aucun vpk suivi", [n for n in verifier_depot.git("ls-files").split() if n.lower().endswith((".vpk", ".pak", ".iso", ".cdr"))], [])


def fabrication():
    """construire.py lit ses réglages dans le CMakeLists, refuse ce qui n'est pas prévu, et ne touche à rien hors de ses dossiers."""
    r = construire.recette()
    racine = construire.RACINE
    verifier("sources du programme", ([s for s in r["sources"] if not (racine / s).is_file()], len(set(r["sources"])) == len(r["sources"]) > 30), ([], True))
    verifier("fichiers optimisés à part", [s for s in r["vite"] if s not in r["sources"]], [])
    verifier("réglages du processeur", {"-mcpu=cortex-a9", "-mfpu=neon", "-O2"} <= set(r["options"]) and "-Wl,--gc-sections" in r["lien"], True)
    verifier("bibliothèques liées", {b["nom"] for b in construire.BIBLIOTHEQUES} <= {b[2:] for b in r["bibliotheques"]}, True)
    verifier("images et description de l'accueil", [c for s, c in r["fichiers"] if not (construire.VITA / s).is_file()] + [len(r["fichiers"]), r["titre"]], [4, "SMDV00001"])
    verifier("même version partout", f'"{r["version"]}"' in (construire.VITA / "main.cpp").read_text(encoding="utf-8"), True)
    for faux in (["--inconnue"], ["--langue", "XX"], ["a.iso", "b.iso"]):
        try:
            construire.lire_options(faux)
            verifier("option refusée " + faux[0], "acceptée", "refusée")
        except construire.Arret:
            verifier("option refusée " + faux[0], "refusée", "refusée")
    o = construire.lire_options(["--langue", "en", "--sans-films", "mon disque.iso", "--francais"])
    verifier("options lues", (o["langue"], o["sans_films"], o["image"], o["programme"]), ("EN", True, "mon disque.iso", False))
    with contextlib.redirect_stdout(io.StringIO()):
        verifier("voix de remplacement", construire.choisir_langues("IT", None, ["DE", "ES", "FR"]), ("IT", "FR"))
        verifier("voix du disque", construire.choisir_langues("DE", None, ["DE", "ES", "FR"]), ("DE", "DE"))
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        mauvaise = d / "mauvaise.tar.gz"
        with tarfile.open(mauvaise, "w:gz") as a:
            a.addfile(tarfile.TarInfo("../dehors.txt"))
        (d / "ici").mkdir()
        try:
            construire.deballer(mauvaise, d / "ici")
            verifier("archive piégée", "acceptée", "refusée")
        except construire.Arret:
            verifier("archive piégée", (d / "dehors.txt").exists(), False)
        for nom, octets in (("a.c", b"1"), ("b.c", b"2")):
            (d / nom).write_bytes(octets)
        avant = construire.empreinte_sources(d, [d / "a.c", d / "b.c"])
        (d / "b.c").write_bytes(b"3")
        verifier("sources modifiées reconnues", construire.empreinte_sources(d, [d / "b.c", d / "a.c"]) == avant, False)


def main():
    cnf = b"BOOT2 = cdrom0:\\SLES_524.93;1\r\nVER = 1.00\r\nVMODE = PAL\r\n"
    gros = bytes(i * 7 & 255 for i in range(1_100_003))       # plus d'un bloc de lecture, pas un multiple de 2048
    iso = image(cnf, gros, 60)
    with tempfile.TemporaryDirectory() as t:
        t = Path(t)
        (t / "a.iso").write_bytes(iso)
        brut = b"".join(bytes(24) + iso[i:i + 2048] + bytes(280) for i in range(0, len(iso), 2048))
        (t / "a.bin").write_bytes(brut)
        for nom, pas in (("a.iso", 2048), ("a.bin", 2352)):
            with disque.Disque(t / nom) as d:
                f = d.fichiers()
                verifier(nom + " pas", d.pas, pas)
                verifier(nom + " complet", d.manquant, 0)
                verifier(nom + " nombre de fichiers", len(f), 64)
                verifier(nom + " racine sur plusieurs secteurs", "VIDE059.DAT" in [x[0] for x in f], True)
                verifier(nom + " sous-dossier", d.lire("irx/padman.irx"), b"irx!!")
                verifier(nom + " exécutable", d.executable(), "SLES_524.93")
                verifier(nom + " gros fichier", hashlib.sha1(d.lire("AMALGA.PAK")).digest(), hashlib.sha1(gros).digest())
        verifier("numéro", disque.numero("SLUS_207.76"), "SLUS-20776")

        i = disque.infos_elf(elf())
        verifier("elf entrée", i["entree"], 0x100008)
        verifier("elf sections", [s[0] for s in i["sections"]], ["", ".text", ".symtab", ".shstrtab"])
        verifier("elf symboles", i["symboles"], 3)

        (t / "coupe.iso").write_bytes(iso[:len(iso) // 2])
        with disque.Disque(t / "coupe.iso") as d:
            verifier("image coupée détectée", d.manquant, len(iso) - len(iso) // 2)
            refuse("fichier coupé", lambda: d.lire("AMALGA.PAK"), "incomplète")
        (t / "x.7z").write_bytes(b"7z\xbc\xaf\x27\x1c" + bytes(50000))
        refuse("archive 7z", lambda: disque.Disque(t / "x.7z"), "7z")
        (t / "vide.iso").write_bytes(bytes(100))
        refuse("fichier vide", lambda: disque.Disque(t / "vide.iso"), "ISO 9660")
        with disque.Disque(t / "a.iso") as d:
            refuse("fichier absent", lambda: d.trouver("RIEN.DAT"), "RIEN.DAT")

        muet = io.StringIO()
        with contextlib.redirect_stdout(muet):
            r = [disque.main(["resume", str(t / "a.iso")]), disque.main(["extraire", str(t / "a.iso"), "AMALGA.PAK", str(t / "s")]),
                 disque.main(["extraire", str(t / "a.iso"), "AMALGA.PAK", str(t / "s")]), disque.main([])]
        verifier("codes de retour", r, [0, 0, 1, 2])
        verifier("extraction", (t / "s/AMALGA.PAK").read_bytes() == gros, True)
        verifier("version reconnue", "SLES-52493, Europe" in muet.getvalue(), True)
        verifier("exécutable différent signalé", "exécutable différent" in muet.getvalue(), True)
    paquet_de_sons()
    script()
    image_accueil()
    depot()
    fabrication()
    print(f"{total} vérifications, {erreurs} erreur{'s' if erreurs > 1 else ''}")
    return bool(erreurs)


if __name__ == "__main__":
    sys.exit(main())
