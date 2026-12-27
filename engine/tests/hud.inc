// Mini-carte et police du jeu, sur des données fabriquées.
static void hud() {
    const std::string texte = "; essai\r\nversion 0x102\r\ncellheight 16 ascent 13\r\nfirstglyph 65 numglyphs 2\r\n"
                              " 65 x 1 y 2 w 9 gx -1 gy 3 gw 10 gh 12\r\n 66 x 12 y 2 w 0 gx 0 gy 3 gw 3 gh 3\r\n";
    const Octets f(texte.begin(), texte.end());
    Police p;
    verifier("police lue", p.lire(f) && p.montee == 13 && p.glyphes.size() == 2);
    verifier("glyphe et caractère absent", p.glyphe('A') && p.glyphe('A')->gx == -1 && p.glyphe('A')->h == 12 && !p.glyphe('B') && !p.glyphe('z'));
    bool refus = true;
    for (size_t n = 0; n < f.size(); n++) {
        const Octets c(f.begin(), f.begin() + long(n));       // copie juste à la taille, pour que tout débordement se voie
        refus = refus && !p.lire(c) && p.glyphes.empty();
    }
    verifier("police coupée refusée à toutes les longueurs", refus);
    size_t i = 0;
    const std::string mot = "\xC3\xA9\xC9\xC3";
    const uint32_t a = caractere(mot, i), b = caractere(mot, i), c = caractere(mot, i);
    verifier("UTF-8, Latin-1 et octet final isolé", a == 0xE9 && b == 0xC9 && c == 0xC3 && i == mot.size());
    verifier("majuscules et lettres nues", majuscule_latine(0xE9) == 0xC9 && sans_accent(0xCA) == 'E' && sans_accent(0xC7) == 'C' && majuscule_latine(0xF7) == 0xF7);

    Modele m;
    m.morceaux.resize(1);
    Morceau& q = m.morceaux[0];
    auto sommet = [&](float x, float y, float z, uint8_t gris) { Sommet s; s.p = {x, y, z}; s.c[0] = s.c[1] = s.c[2] = gris; q.sommets.push_back(s); };
    sommet(-100, 20, -100, 64); sommet(300, 20, -100, 64); sommet(-100, 20, 300, 64);      // haut, donné en premier
    sommet(-100, 0, -100, 0); sommet(300, 0, -100, 0); sommet(-100, 0, 300, 0);
    q.indices = {0, 1, 2, 3, 4, 5, 0, 1, 99};
    Carte carte;
    TuileCarte t;
    verifier("quartier rangé une fois, indice faux écarté", fabriquer_tuile("A01", m, t) && t.indices.size() == 6 && carte.ajouter("A01", m) && carte.ajouter("A01", m) && carte.nombre() == 1);
    verifier("dessin du bas vers le haut, noir rendu en eau", t.indices[0] == 3 && t.sommets[3].c[2] > t.sommets[3].c[0] && t.sommets[0].c[0] > 128);
    std::vector<SommetCarte> s;
    carte.decouper(0, 0, 50, 0.3f, s);
    bool rond = !s.empty() && s.size() % 3 == 0;
    float aire = 0;
    for (const SommetCarte& v : s) rond = rond && std::hypot(v.x, v.z) <= 50.01f;
    for (size_t k = 0; k + 2 < s.size(); k += 3)
        aire += std::fabs((s[k + 1].x - s[k].x) * (s[k + 2].z - s[k].z) - (s[k + 2].x - s[k].x) * (s[k + 1].z - s[k].z)) / 2;
    const float disque = 12 * 50 * 50 * std::sin(6.2831853f / 24);      // aire du polygone à 24 côtés
    verifier("découpe ronde : deux couches pleines", rond && std::fabs(aire - 2 * disque) < 2);
    s.clear();
    carte.decouper(1000, 1000, 50, 0, s);
    verifier("rien loin de la carte", s.empty());
}
