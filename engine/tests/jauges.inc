// Affichage du jeu : un panneau fabriqué avec une jauge ronde, sa lecture, sa forme ; jauge de héros, réflexes ; zones nommées ; parties portées.
static Octets panneau_rond() {
    Octets o(0x300, 0);
    auto u = [&](size_t p, uint32_t x) { std::memcpy(&o[p], &x, 4); };
    auto f = [&](size_t p, float x) { std::memcpy(&o[p], &x, 4); };
    u(0x1C, 0x01000001); u(0x24, 0x01000000);
    const size_t e = 0x30;
    u(e + 0x44, 1); u(e + 0x60, 0x01000001);
    const size_t m = e + 0x80;
    f(m + 0x90, 212); u(m + 0x94, 0xC2);
    const size_t q = m + 0xA8;
    u(q, 1);
    const float r[10] = {97, 95, 0.766f, 1, 3.1416f, 4.7124f, 60, 50, 0.234f, 0.195f};
    for (size_t i = 0; i < 10; i++) f(q + 4 + 4 * i, r[i]);
    u(q + 0x38, 10);
    std::memcpy(&o[q + 0x3C], "gauge_life", 10);
    return o;
}

namespace sm2 {
struct EssaiMonde {
    static void anneau(Monde& w, void (*verifier)(const char*, bool)) {
        const char *pizzeria = Monde::district({-256, 1, -700}), *flatiron = Monde::district({825, 0, 150});
        verifier("districts : pres de la pizzeria et du Bugle", pizzeria && flatiron && std::string(pizzeria) == "LOWER WEST SIDE" && std::string(flatiron) == "FLAT IRON" && !Monde::district({0, 0, 5000}));
        const uint32_t avant = w.prochain_++, apres = w.prochain_++;
        w.suivis_[Monde::SUIVI + avant].entite = w.suivis_[Monde::SUIVI + apres].entite = w.par_nom("ANNEAU");
        w.oublier_depuis(apres);
        verifier("fin d'un delit : le repere pose avant lui reste", w.suivis_.count(Monde::SUIVI + avant) && !w.suivis_.count(Monde::SUIVI + apres));
        w.suivis_.clear();
        const uint32_t n = w.par_nom("ANNEAU"), partie = Monde::PARTIE | (n & 0x7FFFF) << 5;
        w.mouvoir(partie, V3(), {0, 1, 0}, 1.5708f, 0);
        const V3 p = w.position(partie + 1);
        verifier("partie portee : elle suit l'anneau, sans attendre", n && std::fabs(p.z) < 0.01f && std::fabs(std::fabs(p.x) - 5) < 0.01f);
        Monde::Declencheur d;
        const Quartier::Zone& z = w.zones_["D34"][0];
        d.p = z.place; d.zone = z.boite;
        verifier("declencheur nomme : boite autour de sa place", w.dans(d, {20, 1, 0}, {20, 1, 0}) && w.dans(d, {10, 1, 0}, {30, 1, 0}) && !w.dans(d, {0, 1, 0}, {1, 1, 0}));
        verifier("declencheur nomme : trouve par quartier et par lieu", w.zone_nommee("X", "PORCHE", 34) && w.zone_nommee("D34", "PORCHE", -1) && !w.zone_nommee("X", "PORCHE", 33) && !w.zone_nommee("X", "WATER", 34));
        const V3 pivot{0, 0, 0};
        w.mouvoir(n, V3(), {0, 1, 0}, 3.14159f, 1, &pivot);      // autour d'un point du monde, en une seconde
        w.entite(n)->p = {4, 0, 0};
        w.mouvoir(n, V3(), {0, 1, 0}, 3.14159f, 1, &pivot);
        w.bouger(0.5f);
        const V3 mi = w.entite(n)->p;
        w.bouger(0.6f);
        verifier("tour autour d'un point", std::fabs(mi.x) < 0.05f && std::fabs(std::fabs(mi.z) - 4) < 0.05f && std::fabs(w.entite(n)->p.x + 4) < 0.05f);
    }
};
}  // namespace sm2
static void essai_jauges() {
    Octets o = panneau_rond();
    Panneaux p;
    const bool lu = p.lire({o.data(), o.size()});
    const Panneau* v = p.trouver("gauge_life");
    verifier("jauge ronde lue", lu && v && v->rond.oui && v->rond.x == 97 && v->rond.ry == 50 && v->fond() == 212);
    o.resize(0x118);
    verifier("jauge ronde coupee refusee", !p.lire({o.data(), o.size()}));
    Jauges j;
    EtatJauges e;
    std::vector<Jauges::Trace> l;
    j.composer(e, 960, 544, l);
    verifier("sans le disque : rien a dessiner", l.empty() && !j.pret());

    Combat c;
    Terrain t;
    Joueur h;
    c.louer(500);
    Manette m;
    m.reflexes = true;
    c.avancer(h, m, t, 0, 1 / 30.f);
    const bool lance = c.reflexes;
    for (int i = 0; i < 15; i++) c.avancer(h, m, t, 0, 1 / 30.f);      // le bouton reste tenu : un seul appui
    verifier("reflexes : un appui les lance, le monde ralentit", lance && c.reflexes && c.lenteur() < 0.5f && c.rythme_heros() > 0.75f && c.heros < 500);
    for (int i = 0; i < 60; i++) c.avancer(h, m, t, 0, 1 / 30.f);
    verifier("reflexes : la jauge vide les arrete", !c.reflexes && c.lenteur() == 1);
    c.louer(1e6f);
    verifier("jauge de heros : plafond du dernier palier", c.heros == Combat::HEROS_PLEIN && Jauges::PALIERS[2] == Combat::HEROS_PLEIN);

    Image im;
    verifier("matieres refaites d'apres le nom", refaire_texture("SD34I03_CARPET", im) && im.l == 128 && im.rgba.size() == 128 * 128 * 4 && im.rgba[3] == 255 && !refaire_texture("C_FULLMOON", im));

    // Deux parties, la seconde portée par la première : un quart de tour sans durée, puis un déclencheur nommé.
    Quartier q;
    q.nom = "D34"; q.boite.ajouter({-50, 0, -50}); q.boite.ajouter({50, 20, 50});
    auto d = std::make_shared<Decor>();
    d->objet.nom = "ANNEAU"; d->objet.classe = "RIEN"; d->objet.visible = true;
    Partie x;
    x.nom = "RING"; x.modele = "RING001"; x.visible = true; x.sorte = 3;
    Partie y = x;
    y.nom = "SHIELD"; y.porteur = 0; y.locale.m[3][2] = 5; y.pose = y.locale;
    d->objet.parties = {x, y};
    d->pieces.resize(2);
    q.decors.push_back(d);
    Quartier::Zone z;
    z.nom = "PORCHE"; z.boite.ajouter({-2, 0, -2}); z.boite.ajouter({2, 3, 2}); z.place = {20, 0, 0};
    q.zones.push_back(z);
    Monde w;
    w.terrain = &t;
    w.poser(q);
    EssaiMonde::anneau(w, verifier);
}
