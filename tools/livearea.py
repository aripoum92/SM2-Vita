"""Habille l'application installée avec les images de TON disque : icône et fond de l'écran d'accueil de la console.

  python3 tools/livearea.py extract/disque/AMALGA.PAK pour_la_vita/sm2vita.vpk

Les images sont lues dans le fichier de ton disque et rangées dans le vpk, sur ton ordinateur : ce dépôt n'en contient aucune.
"""
import io, os, struct, sys, zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import scripts

TEXTURE = 0x4
PAQUET, FOND = "SPIDERMANLOGO", "I_LOADING_SCREEN_BKG"
# Fichier du vpk : taille voulue, puis la part de l'image du disque qu'on y montre (gauche, haut, droite, bas).
TAILLES = {"sce_sys/icon0.png": ((128, 128), (0.24, 0.17, 0.62, 0.68)), "sce_sys/livearea/contents/bg.png": ((840, 500), (0, 0, 1, 1)),
           "sce_sys/livearea/contents/startup.png": ((280, 158), (0.15, 0.15, 0.85, 0.75))}


def lire_image(b):
    """Une image du jeu à palette ou en vraies couleurs -> (largeur, hauteur, octets RGBA)."""
    if len(b) < 64:
        raise ValueError("image trop courte")
    p = 128 if b[5] == 1 else 16
    total, t_clut, t_image, t_entete = struct.unpack_from("<3IH", b, p)
    genre_clut, genre = b[p + 18], b[p + 19]
    l, h = struct.unpack_from("<2H", b, p + 20)
    if not (0 < l <= 1024 and 0 < h <= 1024) or len(b) < p + t_entete + t_image + t_clut:
        raise ValueError("image incomplète")
    pixels = b[p + t_entete:p + t_entete + t_image]

    def couleurs(v, genre, n):
        if genre == 3:
            return [tuple(v[i * 4:i * 4 + 3]) + (min(255, v[i * 4 + 3] * 2),) for i in range(n)]
        if genre == 2:
            return [tuple(v[i * 3:i * 3 + 3]) + (255,) for i in range(n)]
        if genre == 1:
            s = struct.unpack_from("<%dH" % n, v)
            return [((c & 31) << 3, (c >> 5 & 31) << 3, (c >> 10 & 31) << 3, 255 if c & 0x8000 else 0) for c in s]
        raise ValueError("couleurs de genre %d" % genre)

    if genre in (4, 5):
        n = 16 if genre == 4 else 256
        pal = couleurs(b[p + t_entete + t_image:], genre_clut & 0x3F, n)
        if genre == 5 and not genre_clut & 0x80:            # les groupes 8-15 et 16-23 de chaque bloc de 32 sont échangés
            for i in range(0, 256, 32):
                pal[i + 8:i + 16], pal[i + 16:i + 24] = pal[i + 16:i + 24], pal[i + 8:i + 16]
        idx = pixels if genre == 5 else [q for o in pixels for q in (o & 15, o >> 4)]
        rvb = [pal[i] for i in idx[:l * h]]
    else:
        rvb = couleurs(pixels, genre, l * h)
    return l, h, bytes(c for q in rvb for c in q)


def charger(archive, paquet, nom):
    from PIL import Image
    for n, b in archive.ressources(paquet, TEXTURE):
        if n.upper() == nom:
            l, h, o = lire_image(bytes(b))
            im = Image.frombytes("RGBA", (l, h), o)
            haut = max(max(x) for x in im.convert("RGB").getextrema())
            return im.point(lambda v: min(255, v * 2)) if haut <= 128 else im      # rangée à demi-lumière
    raise SystemExit("%s n'est pas dans %s : ce n'est pas le fichier attendu" % (nom, paquet))


def remplir(im, l, h, part=(0, 0, 1, 1)):
    """Couvre l'image demandée sans la déformer. Celles du disque sont faites pour un écran 4/3."""
    im = im.resize((im.height * 8 // 3, im.height * 2))
    im = im.crop((round(im.width * part[0]), round(im.height * part[1]), round(im.width * part[2]), round(im.height * part[3])))
    k = max(l / im.width, h / im.height)
    g = im.resize((max(l, round(im.width * k)), max(h, round(im.height * k))))
    x, y = (g.width - l) // 2, (g.height - h) // 2
    return g.crop((x, y, x + l, y + h))


def png(im):
    s = io.BytesIO()
    im.convert("RGB").quantize(256).save(s, "PNG")              # la console n'accepte que 256 couleurs
    return s.getvalue()


def habiller(vpk, images):
    """Remplace ces fichiers du vpk, sans toucher aux autres."""
    s = vpk + ".neuf"
    with zipfile.ZipFile(vpk) as a, zipfile.ZipFile(s, "w", zipfile.ZIP_DEFLATED) as b:
        for i in a.infolist():
            b.writestr(i.filename, images.get(i.filename, a.read(i.filename)))
    os.replace(s, vpk)


def depuis_le_disque(paquet, vpk):
    """Lit les images d'accueil dans AMALGA.PAK et les range dans ce vpk."""
    with scripts.Archive(paquet) as a:
        fond = charger(a, PAQUET, FOND)
    habiller(vpk, {n: png(remplir(fond, *t, part)) for n, (t, part) in TAILLES.items()})


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    depuis_le_disque(sys.argv[1], sys.argv[2])
    print("%s habillé avec les images de ton disque" % sys.argv[2])


if __name__ == "__main__":
    main()
