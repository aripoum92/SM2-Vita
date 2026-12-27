// Tests du moteur sur des données fabriquées : aucun fichier du jeu.
#include "../core/masque.hpp"
#include "../core/monde.hpp"
#include "../core/jauges.hpp"
#include "../core/refaites.hpp"
#include "../core/scenes.hpp"
#include "../core/police.hpp"
#include "../core/bruiteur.hpp"
#include "../core/combat.hpp"
#include "../core/reperes.hpp"
#include "../core/ciel.hpp"
#include "../core/composes.hpp"
#include "../core/facade.hpp"
#include "../core/partie.hpp"
#include "../core/pave.hpp"
#include "../core/modele.hpp"
#include <cstdio>
#include <random>
#include <thread>

using namespace sm2;

static int total = 0, erreurs = 0;
static void verifier(const char* nom, bool bon) {
    total++;
    if (!bon) { erreurs++; std::printf("ÉCHEC : %s\n", nom); }
}
static void mettre32(Octets& o, size_t p, uint32_t v) { if (o.size() < p + 4) o.resize(p + 4); std::memcpy(&o[p], &v, 4); }
static void mettreF(Octets& o, size_t p, float v) { uint32_t i; std::memcpy(&i, &v, 4); mettre32(o, p, i); }
static void mettreT(Octets& o, size_t p, const char* s) { size_t n = std::strlen(s) + 1; if (o.size() < p + n) o.resize(p + n); std::memcpy(&o[p], s, n); }

// TIM2 à palette de 256 couleurs, `w` x `h`, où le point i a l'indice i % 256.
static Octets tim2(int w, int h) {
    Octets o(16 + 48 + size_t(w) * h + 1024);
    std::memcpy(&o[0], "TIM2", 4);
    mettre32(o, 16, uint32_t(o.size() - 16)); mettre32(o, 20, 1024); mettre32(o, 24, uint32_t(w * h));
    o[28] = 48; o[34] = 3; o[35] = 5; o[36] = uint8_t(w); o[37] = uint8_t(w >> 8); o[38] = uint8_t(h);
    for (int i = 0; i < w * h; i++) o[64 + i] = uint8_t(i);
    for (int i = 0; i < 256; i++) { uint8_t* p = &o[64 + w * h + i * 4]; p[0] = uint8_t(i); p[1] = uint8_t(255 - i); p[2] = 7; p[3] = 128; }
    return o;
}

static void textures() {
    Image im;
    verifier("texture 8 bits lue", lire_texture(tim2(32, 16), im) == Lecture::OK && im.l == 32 && im.h == 16);
    verifier("couleur 0 en place", im.rgba[0] == 0 && im.rgba[1] == 255 && im.rgba[3] == 255);
    verifier("palette : 8 et 16 échangés", im.rgba[8 * 4] == 16 && im.rgba[16 * 4] == 8 && im.rgba[24 * 4] == 24);
    verifier("texture opaque", !im.decoupee && !im.transparente);
    Octets c = tim2(32, 16);
    for (size_t n : {size_t(0), size_t(10), size_t(64), c.size() / 2, c.size() - 1})
        verifier("texture coupée refusée", lire_texture(Vue(c.data(), n), im) == Lecture::ERREUR);
}

// Archive d'un paquet contenant une ressource.
static bool archive() {
    Octets p(0x30);                              // paquet : table à 0x30, données à 0x60
    mettre32(p, 0x18, 0x60);
    p.resize(0x60);
    mettreT(p, 0x30, "ESSAI");
    mettre32(p, 0x4C, 0x04000000); mettre32(p, 0x50, 0); mettre32(p, 0x54, 5);
    mettreT(p, 0x60, "abcd");
    Octets o(0x200);
    mettre32(o, 0x10, 0x200);
    mettreT(o, 0x30, "PAQUET");
    mettre32(o, 0x4C, 0x13000000); mettre32(o, 0x50, 0); mettre32(o, 0x54, uint32_t(p.size()));
    o.insert(o.end(), p.begin(), p.end());
    FILE* f = std::fopen("essai_archive.tmp", "wb");
    if (!f) return false;
    std::fwrite(o.data(), 1, o.size(), f);
    std::fclose(f);
    {
        Archive a;
        Paquet q;
        verifier("archive ouverte", a.ouvrir("essai_archive.tmp") && a.noms().size() == 1);
        verifier("paquet chargé", a.charger("PAQUET", q) && q.ressources.size() == 1);
        const Ressource* r = q.trouver("ESSAI", R_TEXTURE);
        verifier("ressource trouvée", r && r->taille == 5 && !std::memcmp(q.vue(*r).d, "abcd", 5));
        verifier("mauvais type refusé", !q.trouver("ESSAI", R_MODELE));
        verifier("paquet absent", !a.charger("RIEN", q));
        Archive b;
        verifier("fichier absent", !b.ouvrir("n_existe_pas.pak"));
    }
    std::remove("essai_archive.tmp");
    return true;
}

// Un modèle d'un seul triangle, programme smsimple : positions en 1/50 de mètre, par différences.
static void modele() {
    Octets o;
    const size_t NOMS = 0x300;
    mettre32(o, 0, 0x4D325350); mettre32(o, 8, 2); mettre32(o, 12, 0x20);
    mettre32(o, 0x20, 0x01000040); mettre32(o, 0x24, 0x40); mettre32(o, 0x28, NOMS);
    mettre32(o, 0x2C, 0x02000040); mettre32(o, 0x30, 0x80); mettre32(o, 0x34, NOMS + 0x20);
    mettre32(o, 0x40, NOMS); mettre32(o, 0x44, NOMS + 0x40); mettre32(o, 0x50, 5); mettre32(o, 0x58, NOMS + 0x60);
    mettre32(o, 0x80, NOMS + 0x20); mettre32(o, 0x88, 1); mettre32(o, 0x8C, 0xC0);
    mettre32(o, 0xC4, 0xD0);
    mettre32(o, 0xD0, 0x140); mettre32(o, 0xD4, 0x10); mettreF(o, 0x100, 10.f); mettre32(o, 0x104, NOMS);
    size_t p = 0x140;
    auto mot = [&](uint32_t v) { mettre32(o, p, v); p += 4; };
    mot(0x64010001); mot(1); mot(0xC0);                              // V2-32 : décalage de la zone B
    mot(0x01000103); mot(0x05000000);                                // CYCL 3, mode normal
    mot(0x7E034097); mot(0x00640000); mot(0x64640000); mot(0); mot(0);   // V4-8 en trop, sans effet utile
    p = 0x140 + 5 * 4;
    mot(0x65030097); mot(0); mot(0x00000064); mot(0x00640000);           // V2-16 : u, v
    mot(0x20000000); mot(0x3F3F3F3F); mot(0x72030099); mot(0x00009090);  // indicateurs de bande
    mot(0x20000000); mot(0); mot(0x01000101); mot(0x05000002);           // CYCL 1, par différences
    mot(0x30000000); mot(0); mot(0); mot(0); mot(0);
    mot(0x69030157);                                                    // V3-16 à 0x97 + 0xC0
    for (uint32_t v : {0u, 0u, 500u << 0, 0x0000FE0Cu, 0x000001F4u}) mot(v);
    mot(0x20000000); mot(0xFCFCFCFC); mot(0x70010096); mot(0x8003); mot(0x17000000);
    mettreT(o, NOMS + 4, "matiere"); mettreT(o, NOMS + 0x24, "objet000"); mettreT(o, NOMS + 0x44, "smsimple"); mettreT(o, NOMS + 0x64, "image");
    o.resize(NOMS + 0x80);
    Modele m;
    verifier("modèle lu", lire_modele("OBJET", o, m) && m.morceaux.size() == 1);
    if (m.morceaux.size() == 1) {
        const Morceau& q = m.morceaux[0];
        verifier("un triangle", q.indices.size() == 3 && q.sommets.size() == 3);
        verifier("matière", q.programme == "smsimple" && q.texture == "image" && q.genre == 5);
        verifier("échelle de 50 et différences", q.sommets.size() == 3 && std::fabs(q.sommets[0].p.x) < 1e-4f && std::fabs(q.sommets[1].p.y - 10) < 1e-3f);
        verifier("coordonnées de texture", q.sommets.size() == 3 && std::fabs(q.sommets[1].u - 1) < 1e-4f && std::fabs(q.sommets[2].v - 1) < 1e-4f);
    }
    for (size_t n = 0; n < o.size(); n += 7) lire_modele("COUPE", Vue(o.data(), n), m);
    verifier("modèle coupé sans plantage", true);
    verifier("mauvaise signature", !lire_modele("X", Octets(64), m));
}

static void visite() {
    std::vector<Emprise> e = {{"A01", 0, 0, 100, 100}, {"B02", 500, 0, 600, 100}, {"C03", 5000, 0, 5100, 100}};
    {                                                    // survol : sur l'eau, on voit loin ; un intérieur demandé passe avant tout
        Visite s;
        std::vector<Emprise> l;
        for (int k = 0; k < 4; k++) { Emprise q; q.nom = "Q" + std::to_string(k); q.x0 = float(900 + k * 400); q.x1 = q.x0 + 100; q.z0 = -50; q.z1 = 50; l.push_back(q); }
        s.suivre(l, {{0, 100, 0}, {50, 100, 0}}, 0.5f);
        verifier("survol : la ligne des toits au loin", s.trajet.size() == 1 && s.trajet[0].nom == "Q0");
        std::set<std::string> v2{"D49I05"};
        Salle a; a.nom = "D49I05"; a.boite.ajouter({5000, 0, 5000}); a.boite.ajouter({5010, 5, 5010});
        s.salles.push_back(a);
        s.voulues = &v2;
        std::string nom; bool detail = false;
        verifier("salle demandée par un script", s.prochain(l, nom, detail) && nom == "D49I05");
    }
    Visite v;
    v.oeil = {50, 10, 50};
    std::string n;
    bool d = false;
    verifier("le quartier sous nos pieds d'abord, en détail", v.prochain(e, n, d) && n == "A01" && d);
    v.presents["A01"] = true;
    verifier("puis le suivant, allégé", v.prochain(e, n, d) && n == "B02" && !d);
    v.presents["B02"] = false;
    verifier("rien de plus : le troisième est trop loin", !v.prochain(e, n, d));
    v.oeil = {550, 10, 50};
    verifier("détail en approchant", v.prochain(e, n, d) && n == "B02" && d);
    v.presents["B02"] = true;
    v.oeil = {300, 10, 50};               // à 200 m des deux : ni assez près, ni assez loin pour changer
    verifier("pas d'aller-retour près de la limite", !v.prochain(e, n, d));
    v.oeil = {5050, 10, 50};
    verifier("les quartiers lointains sont retirés", v.a_retirer(e).size() == 2);
    Commandes c;
    c.monte = -1;
    for (int i = 0; i < 100; i++) v.avancer(c, 0.1f);
    verifier("on ne passe pas sous le sol", v.oeil.y >= 1.7f);
    c = {};
    c.avance = 1;
    v.oeil = {0, 50, 0}; v.cap = 0; v.pente = 0;
    v.avancer(c, 0.1f);
    verifier("avancer va vers +z", v.oeil.z > 3 && std::fabs(v.oeil.x) < 1e-3f);
}

struct Ecrivain {        // bits de poids faible d'abord, comme dans le jeu
    Octets o;
    size_t p = 0;
    void mettre(uint32_t v, int n) {
        for (int i = 0; i < n; i++, p++) { if (p / 8 >= o.size()) o.push_back(0); o[p / 8] |= uint8_t((v >> i & 1) << (p & 7)); }
    }
};

// Un squelette de deux os et une animation de trois images : une rotation, un réel.
static void animation() {
    Octets k(0x224);
    mettreT(k, 0xC, "essai");
    mettre32(k, 0x74, 2); mettre32(k, 0x7C, 2); mettre32(k, 0x80, 2); mettre32(k, 0x88, 2);
    mettre32(k, 0x90, 0x20); mettre32(k, 0x94, 16); mettre32(k, 0xAC, 12); mettre32(k, 0xB0, 4); mettre32(k, 0xC0, 8); mettre32(k, 0xC4, 4);
    mettreT(k, 0xE4, "racine"); mettre32(k, 0xE0 + 0x2C, 0xFFFFFFFF);
    mettreT(k, 0x114, "bout"); mettre32(k, 0x110 + 0x20, 1); mettre32(k, 0x110 + 0x2C, 0);
    mettre32(k, 0x140 + 0x20, 1);
    mettreT(k, 0x194, "nal_packed16entropyquaternion"); mettre32(k, 0x190 + 0x28, 1);
    k[0x1B0] = k[0x1B1] = k[0x1B2] = k[0x1B3] = 0;
    mettreT(k, 0x1C4, "nal_entropyfloat1"); mettre32(k, 0x1C0 + 0x24, 1); mettre32(k, 0x1C0 + 0x28, 1); mettre32(k, 0x1C0 + 0x2C, 16);
    mettreF(k, 0x1FC, 1);
    mettreF(k, 0x214, 2);                                       // le bout est à 2 m au-dessus de la racine
    mettreF(k, 0x21C, 0.4f); mettreF(k, 0x220, 0.01f);
    Squelette s;
    verifier("squelette lu", s.lire(k) && s.os.size() == 2 && s.groupes.size() == 2 && s.os[1].parent == 0);

    Ecrivain r, f;
    for (int c = 0; c < 3; c++) {
        if (c < 2) r.mettre(0, 1);                              // pas de longueur explicite
        r.mettre(1, 5);                                         // méthode 1
        r.mettre(0, 2); r.mettre(c == 0 ? 4 : 0, 3);            // première valeur : 2, sur 3 bits
        r.mettre(16, 5);                                        // vitesse nulle
        r.mettre(0, 1);                                         // un écart nul
    }
    f.mettre(1, 5); f.mettre(0, 1); f.mettre(32768 + 100, 16); f.mettre((3 + 8) << 1, 5); f.mettre(3, 2);
    Octets a(0x10C);
    mettreT(a, 0x14, "mouvement"); mettreT(a, 0x4C, "essai");
    mettreF(a, 0x70 + 0x38, 2 / 30.f); mettreF(a, 0x70 + 0x40, 30); mettre32(a, 0x70 + 0x44, 3);
    mettre32(a, 0x70 + 0x54, 8); mettre32(a, 0x70 + 0x58, 16); mettre32(a, 0x70 + 0x64, 1); mettre32(a, 0x70 + 0x68, 50);
    mettre32(a, 0xF0, 3); mettreF(a, 0x100, 1); mettreF(a, 0x104, 1);
    for (const Ecrivain* e : {&r, &f}) { a.push_back(uint8_t(e->o.size())); a.insert(a.end(), e->o.begin(), e->o.end()); }
    Animation x;
    verifier("animation lue", x.lire(a, s) && x.images == 3 && x.nom == "mouvement");
    verifier("tous les bits sont consommés", x.groupes_lus == 2 && x.groupes_exacts == 2 && x.octets_lus == x.octets_blocs);
    if (x.images == 3 && x.trames.size() == 24) {
        verifier("rotation reconstruite", std::fabs(x.image(0)[0] - 0.2f) < 1e-5f && std::fabs(x.image(2)[3] - std::sqrt(0.96f)) < 1e-5f);
        verifier("réel par écarts d'écarts", std::fabs(x.image(0)[4] - 1) < 1e-5f && std::fabs(x.image(1)[4] - 1.03f) < 1e-5f && std::fabs(x.image(2)[4] - 1.07f) < 1e-5f);
        std::vector<float> t(s.repos);
        x.echantillon(s, 1.5f / 30, false, t.data());
        verifier("entre deux images", std::fabs(t[4] - 1.05f) < 1e-4f);
        std::vector<M4> os;
        s.poser(x.image(0), os);
        verifier("un enfant suit son parent", std::fabs(os[1].m[3][1] - 2) < 1e-5f);
    }
    for (size_t n = 0; n < a.size(); n += 3) { Animation y; y.lire(Vue(a.data(), n), s); }
    std::mt19937 g(3);
    for (int i = 0; i < 4000; i++) { Octets b = a; for (int j = 0; j < 4; j++) b[0xF0 + g() % (b.size() - 0xF0)] = uint8_t(g()); Animation y; y.lire(b, s); }
    for (int i = 0; i < 2000; i++) { Octets b = k; for (int j = 0; j < 3; j++) b[0x60 + g() % (b.size() - 0x60)] = uint8_t(g()); Squelette y; if (y.lire(b)) { Animation z; z.lire(a, y); } }
    verifier("fichiers abîmés sans plantage", true);
}

static void bloc(Solide& s, V3 a, V3 b) {
    auto q = [&](V3 p, V3 u, V3 v) { s.ajouter(p, p + u, p + u + v); s.ajouter(p, p + u + v, p + v); };
    V3 d = b - a, x{d.x, 0, 0}, y{0, d.y, 0}, z{0, 0, d.z};
    q(a, x, y); q(a + z, x, y); q(a, z, y); q(a + x, z, y); q(a + y, x, z);
}

static void collisions() {
    std::mt19937 g(5);
    auto r = [&](float a, float b) { return a + (b - a) * float(g() % 100000) / 1e5f; };
    auto s = std::make_shared<Solide>();
    std::vector<V3> t;
    for (int i = 0; i < 600; i++) {
        V3 p{r(-60, 60), r(0, 60), r(-60, 60)};
        for (int k = 0; k < 3; k++) t.push_back(p + V3{r(-15, 15), r(-15, 15), r(-15, 15)});
        s->ajouter(t[t.size() - 3], t[t.size() - 2], t[t.size() - 1]);
    }
    s->ranger();
    Collision c;
    c.poser("A", s);
    int ecarts = 0, touches = 0;
    for (int i = 0; i < 2000; i++) {
        V3 o{r(-80, 80), r(-10, 70), r(-80, 80)}, d = unite({r(-1, 1), r(-1, 1), r(-1, 1)});
        float mieux = 100;                 // référence : tous les triangles, sans grille
        for (size_t k = 0; k < t.size(); k += 3) {
            V3 u = t[k + 1] - t[k], v = t[k + 2] - t[k], p = vect(d, v), w = o - t[k];
            float det = scal(u, p);
            if (std::fabs(det) < 1e-9f) continue;
            float a = scal(w, p) / det;
            V3 q = vect(w, u);
            float b = scal(d, q) / det, l = scal(v, q) / det;
            if (a >= 0 && b >= 0 && a + b <= 1 && l >= 0 && l < mieux) mieux = l;
        }
        Impact im;
        bool h = c.rayon(o, d, 100, im);
        touches += h;
        if (std::fabs((h ? im.distance : 100) - mieux) > 0.05f) ecarts++;
    }
    verifier("la grille donne le même impact que la force brute", ecarts <= 4 && touches > 500);
    V3 p{0, 0.2f, 0}, n;
    auto sol = std::make_shared<Solide>();
    bloc(*sol, {-10, -1, -10}, {10, 0, 10});
    sol->ranger();
    c.poser("A", sol);
    verifier("une boule est repoussée du sol", c.repousser(p, 0.5f, n) && std::fabs(p.y - 0.5f) < 0.01f && n.y > 0.99f);
    c.retirer("A");
    verifier("quartier retiré", !c.repousser(p, 2, n));
}

static void balancement(const Terrain& t) {
    Joueur j;
    j.placer({0, 40, 80}, 0);
    j.facile = false;
    Manette m, r;
    m.y = 1; r.y = 1; r.toile = true;
    j.avancer(m, t, 0, 1 / 60.f);
    for (int i = 0; i < 6; i++) j.avancer(r, t, 0, 1 / 60.f);
    bool tenu = false;
    for (int i = 0; i < 40; i++) { j.avancer(m, t, 0, 1 / 60.f); tenu = tenu || j.etat == Joueur::FIL; }
    verifier("balancement normal : une pression suffit, le fil tient sans le bouton", tenu && j.etat == Joueur::FIL);
    Manette x = m;
    x.saut = true;
    for (int i = 0; i < 3; i++) j.avancer(x, t, 0, 1 / 60.f);
    verifier("et Croix le lâche", j.etat == Joueur::AIR);
}

static void joueur() {
    Terrain t;
    auto s = std::make_shared<Solide>();
    bloc(*s, {-300, -1, -300}, {300, 0, 300});
    bloc(*s, {-10, 0, 20}, {10, 30, 40});                      // immeuble de 30 m devant
    bloc(*s, {15, 0, 60}, {35, 90, 260});                      // rue bordée de tours
    bloc(*s, {-35, 0, 60}, {-15, 90, 260});
    s->ranger();
    t.collision.poser("A", s);
    const float DT = 1 / 60.f;
    auto jouer = [&](Joueur& j, Manette m, float duree) { for (int i = 0; i < int(duree * 60); i++) j.avancer(m, t, 0, DT); };
    balancement(t);
    Joueur j;
    j.placer({0, 1, 0}, 0);
    jouer(j, {}, 1);
    verifier("il retombe sur le sol", j.etat == Joueur::SOL && std::fabs(j.pieds.y) < 0.02f);
    Manette av;
    av.y = 1;
    jouer(j, av, 1.5f);
    verifier("il court à la vitesse mesurée", std::fabs(j.vitesse.z - Joueur::COURSE) < 0.05f);
    Manette sa = av;
    sa.saut = true;
    j.placer({0, 0, 0}, 0);
    jouer(j, {}, 0.1f);
    sa.y = 0;
    jouer(j, sa, 0.05f);
    float haut = 0;
    for (int i = 0; i < 60; i++) { j.avancer({}, t, 0, DT); haut = std::max(haut, j.pieds.y); }
    verifier("petit saut entre 1,5 et 3 m", haut > 1.5f && haut < 3);
    jouer(j, {}, 1);
    jouer(j, sa, 1);
    haut = 0;
    for (int i = 0; i < 240; i++) { j.avancer({}, t, 0, DT); haut = std::max(haut, j.pieds.y); }
    verifier("saut chargé au-dessus de 15 m", haut > 15 && j.etat == Joueur::SOL);

    j.placer({0, 0, 0}, 0);
    jouer(j, av, 5);
    verifier("contre un mur, sans le bouton, il reste au sol", j.etat == Joueur::SOL);
    av.esquive = true;
    jouer(j, av, 1);
    verifier("bouton tenu contre un mur, il grimpe", j.etat == Joueur::MUR && std::fabs(j.haut.z + 1) < 0.01f && std::fabs(j.pieds.z - 20) < 0.05f);
    jouer(j, av, 9);
    verifier("il passe l'arête et se retrouve sur le toit", j.etat == Joueur::SOL && std::fabs(j.pieds.y - 30) < 0.05f && j.pieds.z > 20);
    jouer(j, av, 5);
    verifier("au bout du toit, il tombe", j.pieds.y < 25);
    j.placer({0, 0, 0}, 0);
    jouer(j, av, 6);
    Manette lache;
    lache.lacher = true;
    jouer(j, lache, 0.1f);
    verifier("rond le détache du mur", j.etat == Joueur::AIR);

    j.placer({0, 0, 50}, 0);
    jouer(j, av, 0.5f);
    Manette toile = av;
    toile.toile = true;
    bool fil = false, bas = false;
    float plus_vite = 0;
    for (int i = 0; i < 60 * 8; i++) {
        j.avancer(toile, t, 0, DT);
        fil |= j.etat == Joueur::FIL;
        bas |= j.pieds.y < -0.1f;
        if (j.etat == Joueur::FIL) {
            V3 e = j.centre() - j.pivot;
            if (std::sqrt(scal(e, e)) > j.longueur + 0.3f) bas = true;
        }
        plus_vite = std::max(plus_vite, std::sqrt(scal(j.vitesse, j.vitesse)));
    }
    verifier("la toile accroche et l'emporte", fil && j.pieds.z > 120 && plus_vite > 15);
    verifier("la toile reste tendue sans traverser le sol", !bas);
    t.immeubles["A"] = {{{0, 0, 30}, 20, 20, 30, 0}};
    j.placer({0, 0, 0}, 0);
    jouer(j, {}, 1);
    j.pieds = {0, 0, 30};                                      // mis de force dans l'immeuble
    jouer(j, {}, 1);
    verifier("enfermé dans un immeuble, il en ressort", !t.dans_un_immeuble(j.centre()) && j.pieds.z < 20 && j.repeches == 1);
    t.immeubles.clear();
    std::mt19937 g(9);
    bool sain = true;
    for (int i = 0; i < 60 * 120; i++) {
        static Manette m;
        if (i % 20 == 0) {
            auto b = [&](int n) { return int(g() % 100) < n; };
            m = {float(int(g() % 201) - 100) / 100, float(int(g() % 201) - 60) / 100, 0, 0, b(30), b(50), b(40), b(5)};
        }
        j.avancer(m, t, float(i) * 0.001f, DT);
        sain = sain && std::isfinite(j.pieds.x + j.pieds.y + j.pieds.z) && j.pieds.y > -3;
    }
    verifier("deux minutes de commandes au hasard", sain);
}

// Paquet de sons fabriqué : deux banques, l'une avec ses données à la suite de l'entête, l'autre « à la demande ».
struct SonFabrique { const char* nom; uint8_t drapeaux; int canaux; uint32_t blocs; uint8_t valeur; };
static Octets banque(const std::vector<SonFabrique>& sons) {
    Octets t(0x800), d;
    std::memcpy(&t[0], "WAVEBK11", 8);
    size_t noms = 0x400;
    mettre32(t, 0x10, 0x800); mettre32(t, 0x40, uint32_t(sons.size())); mettre32(t, 0x44, 0x80); mettre32(t, 0x64, uint32_t(noms));
    size_t n = 0;
    for (size_t i = 0; i < sons.size(); i++) {
        const SonFabrique& s = sons[i];
        const size_t q = 0x80 + i * 0x28;
        mettre32(t, q, uint32_t(n));
        mettreT(t, noms + n, s.nom);
        n += std::strlen(s.nom) + 1;
        t[q + 4] = 4; t[q + 5] = s.drapeaux; t[q + 6] = s.canaux == 2 ? 3 : 0;
        const uint32_t octets = s.blocs * 16 * uint32_t(s.canaux);
        mettre32(t, q + 8, octets); mettre32(t, q + 12, s.blocs * 28);
        mettre32(t, q + 0x1C, uint32_t(d.size()) + (s.drapeaux & 2 ? 0x800 : 0));
        mettre32(t, q + 0x20, 48000);
        for (uint32_t b = 0; b < octets / 16; b++) {     // filtre 0, décalage 4 : chaque demi-octet vaut 256 fois sa valeur
            const bool droite = s.canaux == 2 && (b / 128) & 1;
            d.push_back(4); d.push_back(0);
            for (int k = 0; k < 14; k++) d.push_back(uint8_t((droite ? s.valeur + 1 : s.valeur) * 0x11));
        }
    }
    t.insert(t.end(), d.begin(), d.end());
    while (t.size() % 0x800) t.push_back(0);
    return t;
}
static void sons() {
    Adpcm d;
    int16_t s[28];
    const uint8_t rampe[16] = {0x10 | 12, 0, 0x01};      // une impulsion de 1, filtre 60/64
    d.bloc(rampe, s);
    verifier("ADPCM : impulsion et filtre", s[0] == 1 && s[1] == 1);
    const uint8_t fort[16] = {0, 0, 0x87};
    d = Adpcm();
    d.bloc(fort, s);
    verifier("ADPCM : signes et saturation", s[0] == 28672 && s[1] == -32768 && s[2] == 0);

    Octets p(0x800);
    const Octets b1 = banque({{"PAS_1", 0, 1, 40, 2}, {"PAS_2", 0, 1, 40, 2}, {"BOUCLE", 8, 1, 10, 3}});
    const Octets b2 = banque({{"INTRO", 2, 2, 256, 1}, {"SUITE", 10, 2, 256, 3}, {"COURT", 2, 1, 200, 2}});
    mettreT(p, 0x258, "CITY"); mettre32(p, 0x258 + 0x20, 0); mettre32(p, 0x258 + 0x24, uint32_t(b1.size()));
    mettreT(p, 0x280, "FLUX"); mettre32(p, 0x280 + 0x20, uint32_t(b1.size())); mettre32(p, 0x280 + 0x24, uint32_t(b2.size()));
    p.insert(p.end(), b1.begin(), b1.end()); p.insert(p.end(), b2.begin(), b2.end());
    FILE* f = std::fopen("essai_sons.tmp", "wb");
    if (!f) return;
    std::fwrite(p.data(), 1, p.size(), f);
    std::fclose(f);
    {
        PaquetSons q;
        verifier("banques de sons lues", q.ouvrir("essai_sons.tmp") && q.nombre() == 6 && q.noms("PAS_").size() == 2);
        verifier("bruitages gardés en mémoire", q.retenir("CITY") == 90 * 16 && q.trouver("PAS_1")->donnees);
        Melangeur m(q);
        std::vector<int16_t> t(2 * 4800);
        const int n = m.jouer("PAS_1", 1);
        m.melanger(t.data(), 512);
        verifier("bruitage au milieu", n >= 0 && std::abs(t[200] - 362) < 3 && t[200] == t[201]);      // 2 x 256 x 0,707
        m.melanger(t.data(), 1024);
        verifier("bruitage terminé, voix rendue", t[2 * 1000] == 0 && m.voix_actives() == 0);
        const int g = m.jouer("PAS_2", 1, -1);
        m.melanger(t.data(), 256);
        verifier("bruitage à gauche", t[200] > 500 && t[201] == 0);
        m.couper(n);
        verifier("un vieux numéro ne coupe rien", m.voix_actives() == 1);
        m.couper(g);
        m.melanger(t.data(), 512);
        verifier("bruitage coupé", m.voix_actives() == 0);
        verifier("son absent sans effet", m.jouer("RIEN") < 0 && m.jouer("INTRO") < 0);
        for (int i = 0; i < 40; i++) m.jouer("BOUCLE", 0.1f, 0, 1, true);
        verifier("toutes les voix prises, sans débordement", m.voix_actives() == Melangeur::VOIX);
        {                                                // un écran de chargement : tout s'arrête sans rien perdre, les bruits du menu s'entendent
            Melangeur h(q);
            h.jouer("PAS_1", 1);
            h.melanger(t.data(), 256);
            h.gel = true;
            h.melanger(t.data(), 256);                   // le temps de se taire sans claquer
            h.melanger(t.data(), 4800);
            verifier("son gelé : silence, voix gardée", t[200] == 0 && t[9000] == 0 && h.voix_actives() == 1);
            h.jouer("PAS_2", 1, -1);
            h.melanger(t.data(), 256);
            verifier("son gelé : un bruit de menu passe", t[200] > 500);
            h.gel = false;
            h.melanger(t.data(), 1024);
            verifier("son repris jusqu'au bout", h.voix_actives() == 0);
        }

        Melangeur k(q);
        k.lancer(Melangeur::MUSIQUE, "INTRO", 1, 0.001f, "SUITE");
        k.alimenter();
        k.melanger(t.data(), 16);                        // la carte son vide d'abord l'ancienne réserve
        while (k.alimenter()) {}
        k.melanger(t.data(), 4800);
        verifier("musique : canaux gauche et droit", t[2 * 1000] == 256 && t[2 * 1000 + 1] == 512);
        k.melanger(t.data(), 4800);                      // l'intro dure 7 168 échantillons
        verifier("musique : la suite s'enchaîne sans blanc", t[2 * 2366] == 256 && t[2 * 2369] == 768 && t[2 * 2369 + 1] == 1024);
        k.lancer(Melangeur::PAROLE, "COURT", 1, 0.001f);
        for (int i = 0; i < 4; i++) { while (k.alimenter()) {} k.melanger(t.data(), 4800); }
        verifier("parole finie, musique en boucle", !k.en_cours(Melangeur::PAROLE) && k.en_cours(Melangeur::MUSIQUE) && t[1000] == 768);
        k.arreter(Melangeur::MUSIQUE, 0.05f);
        k.melanger(t.data(), 4800);
        verifier("musique arrêtée", !k.en_cours(Melangeur::MUSIQUE) && k.manques == 0);

        // Les trois fils ensemble : rien ne se perd, la dernière demande gagne toujours.
        std::atomic<bool> fin{false};
        std::thread lecteur([&] { while (!fin) if (!k.alimenter()) std::this_thread::yield(); });
        std::thread carte([&] { std::vector<int16_t> z(512); while (!fin) k.melanger(z.data(), 256); });
        std::mt19937 h(4);
        for (int i = 0; i < 20000; i++) {
            const auto piste = Melangeur::Piste(h() % 4);
            switch (h() % 5) {
            case 0: k.lancer(piste, h() % 2 ? "INTRO" : "COURT", 0.3f, 0.01f, h() % 2 ? "SUITE" : ""); break;
            case 1: k.arreter(piste, 0.01f); break;
            case 2: k.couper(k.jouer("BOUCLE", 0.2f, 0.5f, 2, true)); break;
            default: k.jouer(h() % 2 ? "PAS_1" : "PAS_2", 0.2f); break;
            }
        }
        for (int i = 0; i < 4; i++) k.lancer(Melangeur::Piste(i), "SUITE", 0.1f, 0.01f);
        for (int i = 0; i < 400; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        bool toutes = true;
        for (int i = 0; i < 4; i++) toutes = toutes && k.en_cours(Melangeur::Piste(i));
        fin = true;
        lecteur.join(); carte.join();
        verifier("la dernière demande tourne toujours", toutes);
        for (size_t c = 0; c < p.size(); c += 977) {     // paquet coupé n'importe où : refus ou lecture, jamais de débordement
            FILE* o = std::fopen("essai_sons2.tmp", "wb");
            if (!o) break;
            std::fwrite(p.data(), 1, c, o);
            std::fclose(o);
            PaquetSons r;
            if (r.ouvrir("essai_sons2.tmp")) { r.retenir("CITY"); Melangeur l(r); l.lancer(Melangeur::MUSIQUE, "INTRO", 1, 0.01f, "SUITE"); for (int i = 0; i < 9; i++) l.alimenter(); l.melanger(t.data(), 4800); }
        }
        std::remove("essai_sons2.tmp");
    }
    std::remove("essai_sons.tmp");
    verifier("endroits : parc, eau, sud", endroit({{"F56", -10, -10, 0, 0}, {"A01", 2000, 0, 2010, 10}}, {-5, 0, -5}) == Endroit::PARC &&
             endroit({}, {0, 0, 0}) == Endroit::EAU && endroit({{"A01", 2000, 0, 2010, 10}}, {2005, 0, 5}) == Endroit::SUD);
}

// Repères de temps : même animation fabriquée que plus haut, avec un canal de signal en plus.
static void reperes() {
    Squelette s;
    s.canaux = 2;
    s.groupes = {{Squelette::QUATERNION, 0, 1, 0}, {Squelette::SIGNAL, 1, 1, 4}};
    Octets a(0x120);
    mettreF(a, 0x70 + 0x38, 1); mettre32(a, 0x70 + 0x44, 31); mettre32(a, 0x70 + 0x54, 16); mettre32(a, 0x70 + 0x58, 16);
    mettre32(a, 0xF0, 3);                                        // les deux canaux sont présents
    mettreF(a, 0x100, 1); mettre32(a, 0x104, 2); mettreF(a, 0x108, 0.2f); mettreF(a, 0x10C, 0.6f);
    Reperes r;
    verifier("repères lus", lire_reperes(a, s, r) && r.temps.size() == 1 && r.temps[0].size() == 2 && std::fabs(r.premier(0) - 0.2f) < 1e-6f);
    verifier("canal vide : valeur de secours", r.premier(3, 0.5f) == 0.5f);
    mettreF(a, 0x10C, 7);
    verifier("un instant après la fin est refusé", !lire_reperes(a, s, r) && r.temps.empty());
    mettre32(a, 0x104, 0xFFFFFFFF);
    verifier("nombre fou refusé", !lire_reperes(a, s, r));
    for (size_t n = 0; n < a.size(); n += 3) lire_reperes(Vue(a.data(), n), s, r);
}

static void combat() {
    using A = Adversaire;
    Terrain t;
    auto s = std::make_shared<Solide>();
    bloc(*s, {-150, -1, -150}, {150, 0, 150});
    bloc(*s, {12, 0, -20}, {14, 12, 20});                       // un mur d'un côté de la rue
    s->ranger();
    t.collision.poser("A", s);
    const float DT = 1 / 60.f;
    Combat c;
    Joueur j;
    auto debut = [&](int n, float distance) {
        c = Combat();
        c.rencontres = false;
        j.placer({0, 0, 0}, 0);
        for (int i = 0; i < 10; i++) { c.avancer(j, {}, t, 0, DT); j.avancer({}, t, 0, DT); }
        c.placer_groupe({0, 0, distance}, n, t);
    };
    auto pas = [&](const Manette& m) { c.avancer(j, m, t, 0, DT); j.avancer(m, t, 0, DT); };
    Manette coup, esq, rien;
    coup.frappe = true;
    esq.esquive = true;

    // Un coup porte de près, après une courte glissade, et pas de loin.
    for (float d : {1.4f, 3.5f, 9.f}) {
        debut(1, 0);
        A& a = c.groupe[0];
        a.pieds = {0, 0, d};
        pas(coup);
        for (int i = 0; i < 20; i++) { a.attente = 9; pas(rien); }
        verifier(d < 5 ? "le coup porte à la bonne distance" : "il ne porte pas de loin", (a.sante < 100) == (d < 5));
    }
    debut(1, 0);
    c.groupe[0].pieds = {0, 0, 1.4f};
    pas(coup);
    verifier("le geste occupe le joueur", j.etat == Joueur::COMBAT && c.groupe[0].sante == 100);
    for (int i = 0; i < 90; i++) pas(rien);
    verifier("puis le rend", j.etat == Joueur::SOL);

    // Quatre appuis : l'enchaînement va jusqu'au coup qui projette.
    debut(1, 0);
    c.groupe[0].pieds = {0, 0, 1.4f};
    bool projete = false;
    for (int i = 0; i < 150; i++) { pas(i % 8 < 4 ? coup : rien); projete |= c.groupe[0].etat == A::PROJETE; }
    verifier("l'enchaînement finit par projeter", projete && std::fabs(c.groupe[0].sante - 65) < 1);      // 5, 10 et 20 points sur 100
    float haut = 0;
    debut(1, 0);
    c.groupe[0].pieds = {0, 0, 1.4f};
    pas(coup);
    Manette saut;
    saut.saut = true;
    for (int i = 0; i < 24; i++) pas(saut);
    for (int i = 0; i < 20; i++) { pas(rien); haut = std::max(haut, j.pieds.y); }
    verifier("un saut interrompt après le coup porté", haut > 0.8f && c.groupe[0].sante < 100);

    // Un adversaire frappe : sans rien faire on est touché, en s'écartant à temps on ne l'est pas.
    for (bool ecart : {false, true}) {
        debut(1, 0);
        c.groupe[0].pieds = {0, 0, 1.5f};
        int appui = 0;
        for (int i = 0; i < 60 * 5 && !c.coups_recus && !c.esquives; i++) {
            const A& a = c.groupe[0];
            Manette m;
            if (ecart && a.menace() && a.depuis > a.duree * 0.28f && !appui) appui = 3;
            if (appui > 0) { m.esquive = true; if (--appui == 0) appui = -60; }
            if (appui < 0) appui++;
            if (ecart && a.etat == A::FRAPPE && a.porte) break;
            pas(m);
        }
        if (ecart) verifier("l'esquive protège", c.coups_recus == 0 && c.sante == Combat::SANTE);
        else verifier("sans esquive, il est touché", c.coups_recus == 1 && c.sante < Combat::SANTE);
    }

    // Cinq adversaires pendant une minute : jamais plus de deux à la fois, et personne ne passe le mur.
    debut(5, 6);
    int plus = 0;
    bool dedans = true, separes = true;
    for (int i = 0; i < 60 * 60; i++) {
        pas(rien);
        plus = std::max(plus, c.frappeurs());
        int f = 0;
        for (const A& a : c.groupe) { f += a.etat == A::FRAPPE; dedans &= a.pieds.x < 11.9f && a.pieds.y > -0.05f; }
        separes &= f <= 2;
    }
    verifier("deux frappeurs au plus", plus == 2 && separes);
    verifier("ils restent dans la rue", dedans);
    verifier("sans se défendre, il tombe puis repart en bonne santé", c.defaites > 0 && j.repeches > 0 && std::isfinite(j.pieds.x));

    // Un adversaire plus solide perd une plus petite part de sa vie, et la tactique du groupe limite ceux qui viennent.
    debut(1, 0);
    c.groupe[0].vie = 200;
    c.blesser(c.groupe[0], 20, {0, 0, 1}, false);
    verifier("les dégâts sont des points de vie", std::fabs(c.groupe[0].sante - 90) < 0.01f);
    {
        Tactique t;
        verifier("réglage de tactique", t.regler("ENGAGE_MAX", 1) && t.ensemble == 1 && !t.regler("INCONNU", 3));
        c.tactiques["GLOBAL_SYSTEM_DEFAULT_5"] = t;
        verifier("tactique commune", c.tactique_de(c.groupe[0]).ensemble == 2);
        c.tactique = "GLOBAL_SYSTEM_DEFAULT_5";
        verifier("tactique choisie par le script", c.tactique_de(c.groupe[0]).ensemble == 1);
        c.tactique = "GLOBAL_SYSTEM_DEFAULT_0";
    }

    // En se battant, tout le groupe finit hors de combat.
    debut(4, 4);
    int secondes = 0;
    for (int i = 0; i < 60 * 120 && c.restants(); i++) { pas(i % 8 < 4 ? coup : rien); secondes = i / 60; }
    verifier("tout le monde finit hors de combat", c.restants() == 0 && c.victoires == 1 && secondes < 110);
    bool couches = true;
    for (const A& a : c.groupe) couches &= a.etat == A::HORS_COMBAT && std::fabs(a.pieds.y) < 0.05f;
    verifier("et au sol", couches);
    c.sante = 40;
    for (int i = 0; i < 60 * 16; i++) pas(rien);
    verifier("la santé ne remonte pas toute seule", c.sante == 40);

    // La toile : une boule aveugle, deux ligotent.
    debut(1, 0);
    c.groupe[0].pieds = {0, 0, 8};
    Manette toile;
    toile.lacher = true;
    bool aveugle = false, ligote = false;
    for (int i = 0; i < 100; i++) { c.groupe[0].attente = 9; pas(i % 50 < 4 ? toile : rien); aveugle |= c.groupe[0].etat == A::ENGLUE && !c.groupe[0].ligote; ligote |= c.groupe[0].ligote; }
    verifier("la toile aveugle puis ligote", aveugle && ligote);
    for (int i = 0; i < 60 * 7; i++) { c.groupe[0].attente = 9; pas(rien); }
    verifier("il finit par se dégager", !c.groupe[0].ligote && c.groupe[0].etat != A::ENGLUE);

    // Rencontres : une place dégagée, à bonne distance, et une autre après la victoire.
    c = Combat();
    j.placer({0, 0, 0}, 0);
    for (int i = 0; i < 60 * 10 && c.groupe.empty(); i++) pas(rien);
    const V3 e = c.centre() - j.pieds;
    const float d = std::sqrt(scal(e, e));
    verifier("un groupe apparaît entre 80 et 120 m", c.groupe.size() >= 3 && c.groupe.size() <= 5 && d > 75 && d < 125);
    for (A& a : c.groupe) { a.sante = 0; a.etat = A::PROJETE; a.vitesse = {0, 3, 0}; }
    for (int i = 0; i < 60 * 58; i++) pas(rien);
    const bool vide = c.restants() == 0;
    for (int i = 0; i < 60 * 10; i++) pas(rien);
    verifier("un nouveau groupe une minute après la victoire", vide && c.victoires == 1 && c.restants() >= 3);

    // Dix minutes de commandes au hasard, le joueur remis au milieu du groupe de temps en temps.
    std::mt19937 g(11);
    bool sain = true, sol = true, deux = true;
    c = Combat();
    c.attend = 0;
    j.placer({0, 0, 0}, 0);
    Manette m;
    for (int i = 0; i < 60 * 600; i++) {
        if (i % 12 == 0) {
            auto b = [&](int n) { return int(g() % 100) < n; };
            m = Manette();
            m.x = float(int(g() % 201) - 100) / 100; m.y = float(int(g() % 201) - 100) / 100;
            m.saut = b(12); m.toile = b(6); m.course = b(20); m.lacher = b(12); m.frappe = b(45); m.esquive = b(15);
        }
        if (i % 900 == 0 && c.restants()) j.placer(c.centre() + V3{0, 1, 0}, 0);
        c.avancer(j, m, t, float(i) * 0.002f, DT);
        j.avancer(m, t, float(i) * 0.002f, DT);
        sain &= bool(std::isfinite(j.pieds.x + j.pieds.y + j.pieds.z + c.sante));
        deux &= c.frappeurs() <= 2;
        for (const A& a : c.groupe) { sain &= bool(std::isfinite(a.pieds.x + a.pieds.y + a.pieds.z + a.sante + a.avant.x)); sol &= a.pieds.y > -0.05f; }
    }
    verifier("dix minutes au hasard : aucune valeur folle", sain);
    verifier("dix minutes au hasard : personne sous le sol", sol);
    verifier("dix minutes au hasard : deux frappeurs au plus, des coups des deux côtés", deux && c.coups_portes > 20 && c.coups_recus > 5);
}

// Tables du ciel : mêmes dispositions que le jeu, valeurs inventées.
static void ciel() {
    const size_t E = 0x40;                                     // l'entité, après un peu de vide
    Octets o(E + 0x200);
    mettre32(o, E, 0x7ACE5BAD); mettreT(o, E + 0x10, "S_SKYDOMEA");
    mettre32(o, E + 0xD0, 2); mettre32(o, E + 0xE4, 2 * 3 * 4);      // deux heures, trois points
    const size_t t = E + 0x19C + 28;
    mettreT(o, E + 0x19C, "s_skydomea000");
    for (uint32_t i = 0; i < 6; i++) mettre32(o, t + i * 4, 0xFF000000 | (10 + i) << 16 | (20 + i) << 8 | (30 + i));
    for (uint32_t i = 0; i < 9; i++) mettreF(o, t + 24 + i * 4, float(i));
    Ciel::Dome d;
    verifier("dôme lu", Ciel::lire_dome(o, d) && d.heures == 2 && d.points == 3 && d.places.size() == 3 && d.places[2].z == 8);
    verifier("couleurs remises en rouge, vert, bleu", d.couleurs.size() == 18 && d.couleurs[0] == 10 && d.couleurs[1] == 20 && d.couleurs[17] == 35);
    Octets faux = o;
    mettre32(faux, E + 0xE4, 0x7FFFFFF0);
    verifier("dôme de taille folle refusé", !Ciel::lire_dome(faux, d));
    for (size_t n = 0; n < o.size(); n += 5) Ciel::lire_dome(Vue(o.data(), n), d);

    Octets l(0x40 + 48 * 16 * 8);
    mettreF(l, 0x1C, 2); mettreF(l, 0x24, 1); mettreF(l, 0x28, 1);
    for (int k = 0; k < 4; k++)
        for (int h = 0; h < 48; h++) { mettreF(l, size_t(0x40 + (k * 48 + h) * 16 + 4), k % 2 ? -1.f : 1.f); mettreF(l, size_t(0x40 + ((k + 4) * 48 + h) * 16), 0.25f * float(k)); }
    Ciel::Lumieres q;
    verifier("lumières lues avec leur gain", Ciel::lire_lumieres(l, q) && q.sens[1][5].y == -1 && std::fabs(q.couleur[2][47].x - 1) < 1e-5f);
    mettreF(l, 0x44, 3);
    verifier("direction qui n'en est pas une", !Ciel::lire_lumieres(l, q));

    Octets g(0x30 + 24 * 13 * 16);
    mettre32(g, 0x18, 24);
    mettreF(g, 0x30 + (5 * 13 + 11) * 16 + 8, 0.7f);
    Ciel::Degrade r;
    verifier("dégradé lu", Ciel::lire_degrade(g, r) && std::fabs(r.couleur[11][5].z - 0.7f) < 1e-6f);
    verifier("dégradé coupé refusé", !Ciel::lire_degrade(Vue(g.data(), g.size() - 1), r));

    Lumiere lum;
    lum.astre = {0, 1, 0}; lum.appoint = {1, 0, 0};
    lum.face = {1, 0, 0}; lum.dos = {0, 1, 0}; lum.appoint_face = {0, 0, 1};
    lum.rue[0] = {2, 0, 0}; lum.rue[2] = {0, 4, 0};
    const V3 haut = lum.eclat({0, 1, 0}), bas = lum.eclat({0, -1, 0});
    verifier("chaque axe éclaire de face et de dos", haut.x == 1 && haut.y == 0 && bas.x == 0 && bas.y == 1);
    verifier("lueur des rues selon la hauteur", std::fabs(lum.lueur(10, false).x - 1) < 1e-5f && std::fabs(lum.lueur(30, false).y - 2) < 1e-5f && lum.lueur(500, false).y == 4);

    Ciel c;
    Ville v;
    verifier("sans données, l'ancien ciel reste", !c.charger(v) && v.eau && !v.lumiere.origine);
    const V3 b = c.brume(1);
    verifier("brume par défaut", b.x > 0.5f && b.z < 1);
    c.regler(-1);
    verifier("les heures font le tour du cadran", std::fabs(c.heure() - 23) < 1e-4f);

    Visite vi;                                                 // changement d'heure : tout est repris, sans perdre le détail
    vi.oeil = {5, 100, 5};
    vi.presents["A01"] = true;
    vi.a_refaire = vi.presents;
    std::string n;
    bool fin = false;
    const std::vector<Emprise> e = {{"A01", 0, 0, 10, 10}};
    verifier("quartier à refaire", vi.prochain(e, n, fin) && n == "A01" && fin);
    vi.a_refaire.erase("A01");
    verifier("puis plus rien", !vi.prochain(e, n, fin));
}

// Un objet composé de deux parties (une porte, un déclencheur), puis sa copie, qui ne répète pas les modèles.
static void mettreM(Octets& o, size_t p, V3 t, bool demi_tour = false) {
    const float d = demi_tour ? -1.f : 1.f;
    const float m[16] = {d, 0, 0, 0, 0, 1, 0, 0, 0, 0, d, 0, t.x, t.y, t.z, 1};
    for (size_t i = 0; i < 16; i++) mettreF(o, p + i * 4, m[i]);
}
static void etiquette(Octets& o, size_t p, uint32_t drapeaux, uint32_t genre, const char* nom) {
    mettre32(o, p, 0x7ACE5BAD); mettre32(o, p + 4, drapeaux); mettre32(o, p + 8, genre); mettreT(o, p + 16, nom);
}
static void composes() {
    Octets o(0xB00);
    auto objet = [&](size_t p, const char* nom, uint32_t copie, V3 place, bool demi_tour) {
        etiquette(o, p, 0x2C6, 0x82000040 | copie, nom);
        mettre32(o, p + 0xD4, 0x01000002);
        for (size_t i = 0; i < 3; i++) mettreM(o, p + 0x130 + i * 64, {});
        mettreM(o, p + 0x1F0, {-5, -3.5f, 0.2f}, true);
        mettreM(o, p + 0x230, {-4, -3, 0});
        etiquette(o, p + 0x280, 0xC3F2, 0xD2000040, "DOOR");
        etiquette(o, p + 0x360, 0x8400, 0xD0000040, "TRIG_ENTER");
        mettreM(o, p + 0x3C0, place, demi_tour);
    };
    objet(0x20, "Z01_I01FRONT", 0, {100, 5, 40}, false);
    mettre32(o, 0x43C, 3); mettre32(o, 0x440, 0xC3F2); mettre32(o, 0x444, 0x52000040);
    mettreT(o, 0x468, "SIMPLE"); mettre32(o, 0x484, 0x02000000);
    mettreT(o, 0x488, "Z01_I01FRONT000"); mettre32(o, 0x4A4, 0x12000000);
    mettre32(o, 0x4A8, 0x61626364); mettreT(o, 0x4AC, "z01_i01front001");
    mettre32(o, 0x4E4, 0x8400); mettre32(o, 0x4E8, 0x50000040);
    objet(0x620, "Z01_I01FRONT02", 0x10000000, {-20, 5, 0}, true);
    const std::vector<Etiquette> e = lire_etiquettes(o);
    Compose a, b, c;
    verifier("étiquettes trouvées", e.size() == 6 && e[1].partie() && !e[0].partie() && e[0].visible() && !e[2].visible());
    verifier("objet composé lu", lire_compose(o, e, 0, nullptr, a) && a.parties.size() == 2 && a.nom == "Z01_I01FRONT" && a.pose.m[3][0] == 100);
    verifier("le sous-modèle affiché, pas celui de la collision", a.parties.size() == 2 && a.parties[0].modele == "Z01_I01FRONT001" && a.parties[1].modele.empty());
    const V3 q = a.parties.empty() ? V3{} : a.parties[0].pose.point({1, 0, 0});
    verifier("porte à sa place dans la ville", std::fabs(q.x - 94) < 1e-4f && std::fabs(q.y - 1.5f) < 1e-4f && std::fabs(q.z - 40.2f) < 1e-4f);
    verifier("copie sans original refusée", !lire_compose(o, e, 3, nullptr, b));
    verifier("copie : modèles de l'original, autre place", lire_compose(o, e, 3, &a, b) && b.parties[0].modele == "Z01_I01FRONT001" && std::fabs(b.parties[0].pose.m[3][0] + 15) < 1e-4f && std::fabs(b.parties[0].pose.m[0][0] - 1) < 1e-4f);
    verifier("une partie seule n'est pas un objet", !lire_compose(o, e, 1, &a, c));
    for (size_t n = 0; n < o.size(); n += 37) {              // fichier coupé : jamais de lecture hors limites
        const Vue v(o.data(), n);
        const std::vector<Etiquette> f = lire_etiquettes(v);
        for (size_t i = 0; i < f.size(); i++) lire_compose(v, f, i, &a, c);
    }
}

static void quad(Solide& s, V3 a, V3 b, V3 c, V3 d) { s.ajouter(a, b, c); s.ajouter(c, b, d); }
static void bas_ouverts() {
    std::vector<Immeuble> im(1);
    im[0].base = {0, 5, 0}; im[0].cote = 20; im[0].profondeur = 20; im[0].hauteur = 30; im[0].ouvert = 5;
    auto mur = [](Solide& s, int face, float d) {
        const float k = face < 2 ? d : -d;
        if (face & 1) quad(s, {k, 0, -10}, {k, 0, 10}, {k, 5, -10}, {k, 5, 10});
        else quad(s, {-10, 0, k}, {10, 0, k}, {-10, 5, k}, {10, 5, k});
    };
    Solide vide, trois, retrait;
    verifier("bas ouvert entièrement muré", boucher_bas(vide, im, 0) == 64);
    for (int f = 0; f < 3; f++) mur(trois, f, 10.2f);
    verifier("seul le côté sans devanture est muré", boucher_bas(trois, im, 0) == 16);
    mur(retrait, 0, 6);
    for (int f = 1; f < 4; f++) mur(retrait, f, 10);
    verifier("une entrée en retrait reste ouverte", boucher_bas(retrait, im, 0) == 0);
    Solide socle;
    im.push_back({{0, 0, 0}, 40, 40, 10, 0});
    verifier("une tour posée sur un socle n'a rien à murer", boucher_bas(socle, im, 0) == 0);
    // Le joueur peut se tenir dans l'entrée en retrait, mais pas derrière la devanture.
    im.pop_back();
    Terrain t;
    auto s = std::make_shared<Solide>();
    mur(*s, 0, 6);
    for (int f = 1; f < 4; f++) mur(*s, f, 10);
    quad(*s, {-10, 35, -10}, {10, 35, -10}, {-10, 35, 10}, {10, 35, 10});
    s->ranger();
    t.collision.poser("A", s);
    t.immeubles["A"] = im;
    verifier("entrée en retrait : libre devant, enfermé derrière", !t.dans_un_immeuble({0, 1, 8}) && t.dans_un_immeuble({0, 1, 0}));
}

#include "circulation.inc"
#include "hud.inc"
#include "ecrans.inc"
#include "delits.inc"
#include "monde.inc"
#include "histoire.inc"
#include "magasin.inc"
#include "masque.inc"
#include "scenes.inc"
#include "decor.inc"
#include "jauges.inc"

static void peinture() {
    Lumiere l;
    l.origine = true;
    l.face = {0.8f, 0.7f, 0.6f};
    l.astre = {0, 1, 0};
    l.sol = {0.5f, 0.5f, 0.5f};
    Morceau rue;
    rue.programme = "smstreet";
    const uint8_t c[3] = {100, 120, 140};
    std::vector<Teinte> t(1, Lumiere::teinte(rue, Lumiere::nature(rue, true, false), {0, 1, 0}, 3));
    std::vector<Brut> b(3, Brut{{c[0], c[1], c[2], 77}, 0});
    uint8_t un[4], tous[12];
    l.peindre({b[1]}, t, un, 4);
    l.peindre(b, t, tous, 4);
    verifier("repeindre par paquet ou un par un donne la même couleur", !std::memcmp(un, tous + 4, 4) && un[3] == 77);
    t[0].nature = Teinte::FIXE;                           // une lampe : éteinte de jour, sa pleine couleur la nuit
    l.soir = 0;
    l.peindre({b[0]}, t, un, 4);
    const bool eteinte = !un[0] && !un[1] && !un[2];
    l.soir = 1;
    l.peindre({b[0]}, t, un, 4);
    verifier("une lampe monte avec le soir", eteinte && !std::memcmp(un, c, 3));
    Archive vide;
    verifier("un paquet absent ne se partage pas", !vide.partage("RIEN"));
}

// Une fiche de personnage fabriquée : une action, deux gestes, la vie, et un geste qui lance en l'air.
static void fiches() {
    Octets b(0x600);
    auto mot = [&](size_t p, uint32_t v) { std::memcpy(&b[p], &v, 4); };
    auto nombre = [&](size_t p, float v) { std::memcpy(&b[p], &v, 4); };
    auto nom = [&](size_t p, const char* t) { std::memcpy(&b[p], t, std::strlen(t)); };
    auto geste = [&](size_t p, const char* t, uint32_t degats, uint32_t drapeaux) { nom(p, t); mot(p + 0x1C, 0x01000000); nombre(p + 0x20, 20); mot(p + 0x24, degats); mot(p + 0x28, drapeaux); mot(p + 0x34, 0xB4B4); };
    nom(0x80, "BANDIT"); mot(0x9C, 0x02000000);
    nom(0xD0, "PUNCH"); mot(0xEC, 0x01000000); mot(0xF4, 2);
    nom(0xF8, "UN_NOM_DE_TRENTE_CARACTERES_AA"); b[0xF8 + 0x1F] = 1; mot(0xF8 + 0x24, 1);
    mot(0x120 + 4, 0x80); geste(0x130, "COUP_A", 15, 0); geste(0x170, "COUP_B", 15, 0x10);
    mot(0x1B0 + 4, 0x40); geste(0x1C0, "COUP_B", 25, 0x10);
    nom(0x220, "SHOOT_THRU"); mot(0x220 + 0x68, 140); mot(0x220 + 0x70, 140);
    geste(0x300, "MONTANT", 15, 0x50); nombre(0x390, 1); nombre(0x3C8, 20);
    const FicheCombat f = lire_combat(b);
    verifier("vie lue dans la fiche", f.vie == 140);
    const auto p = f.actions.find("PUNCH"), q = f.actions.find("UN_NOM_DE_TRENTE_CARACTERES_AA");
    verifier("gestes d'une action", p != f.actions.end() && p->second.size() == 2 && p->second[0].second.degats == 15 && !p->second[0].second.renverse() && p->second[1].second.renverse());
    verifier("dégâts propres à chaque action", q != f.actions.end() && q->second.size() == 1 && q->second[0].second.degats == 25);
    verifier("geste qui lance", f.coups.count("MONTANT") && f.coups.at("MONTANT").lance == 20 && f.coups.at("COUP_A").lance == 0);
    verifier("fiche vide", lire_combat(Octets(16)).vie == 0 && !lire_tir(Octets(16)).degats);
    Octets a(0x200);
    auto m = [&](size_t o, uint32_t v) { std::memcpy(&a[o], &v, 4); };
    const float cadence = 0.75f;
    m(0x13C, 15); m(0x140, 7); m(0x144, 7); std::memcpy(&a[0x154], &cadence, 4);
    verifier("fiche d'une arme", lire_tir(a).degats == 15 && lire_tir(a).chargeur == 7 && lire_tir(a).cadence == 0.75f);
}

// Un effet inventé : deux trajectoires, un émetteur sans fin et un qui s'arrête.
static void particules() {
    auto mot = [](Octets& b, size_t p, uint32_t v) { std::memcpy(&b[p], &v, 4); };
    auto demi = [](Octets& b, size_t p, uint16_t v) { std::memcpy(&b[p], &v, 2); };
    Octets t(0x80);
    mot(t, 0, 0x52544650); mot(t, 0x14, 16u | 16u << 11 | 16u << 21); mot(t, 0x18, 0); mot(t, 0x1C, 2); mot(t, 0x20, 0x30);
    for (uint32_t k = 0; k < 2; k++) { const size_t e = 0x30 + k * 12; demi(t, e, uint16_t(100 * k)); demi(t, e + 2, uint16_t(100 * k + 60)); mot(t, e + 4, 2); mot(t, e + 8, 0x50 + 8 * k); }
    mot(t, 0x54, 0x7FF); mot(t, 0x58, 0x3FFu << 11); mot(t, 0x5C, 0x7FFu << 21);
    auto tr = std::make_shared<Trajectoires>();
    verifier("trajectoires lues", tr->lire(t) && tr->trajets.size() == 2 && tr->trajets[0].vie == 60 && std::fabs(tr->haut.x - 2) < 1e-4f);
    verifier("un grain suit ses clés", std::fabs(tr->place(tr->trajets[0], 0.5f).x - 1) < 1e-3f && std::fabs(tr->place(tr->trajets[1], 0).y - 2) < 1e-3f && std::fabs(tr->place(tr->trajets[1], 1).z - 2) < 1e-3f);
    Octets b(0x500);
    mot(b, 0, 0x4C504650); mot(b, 0x24, 2); mot(b, 0x28, 0x30); mot(b, 0x30, 0x40); mot(b, 0x34, 0x240);
    std::memcpy(&b[0x450], "fumee", 5); std::memcpy(&b[0x460], "pt_essai", 8);
    for (size_t p : {size_t(0x40), size_t(0x240)}) {
        mot(b, p, 0x59444550);
        for (size_t k = 0; k < 32; k++) mot(b, p + 0xC + k * 4, 0x80808080);
        for (size_t k = 0; k < 32; k++) demi(b, p + 0xCC + k * 2, 0x80);
        for (size_t o : {0x14C, 0x150, 0x154}) { demi(b, p + o, 0x80); demi(b, p + o + 2, 0x80); }
        for (size_t o : {0x190, 0x1A4}) demi(b, p + o, 0x80);
        demi(b, p + 0x198, 10); demi(b, p + 0x19C, 160); mot(b, p + 0x158, 0x450); mot(b, p + 0x1D8, 0x460);
    }
    b[0x240 + 0x171] = 1; demi(b, 0x240 + 0x1D0, 0x40);
    auto s = std::make_shared<Systeme>();
    verifier("effet lu", s->lire(b) && s->emetteurs.size() == 2 && s->emetteurs[0].texture == "FUMEE" && s->emetteurs[0].additif && !s->emetteurs[1].additif && s->emetteurs[1].pendant == 0.5f && s->sans_fin());
    for (size_t n = 0; n < b.size(); n += 37) { Systeme x; x.lire(Vue(b.data(), n)); Trajectoires y; y.lire(Vue(t.data(), std::min(n, t.size()))); }
    verifier("effet coupé sans dommage", true);
    s->trajectoires["PT_ESSAI"] = tr;
    Particules p;
    M4 ici; ici.m[3][2] = 10;
    size_t n = 0; int plus = 0;
    for (int i = 0; i < 60; i++) { p.montrer(7, s, ici); p.avancer(1 / 30.f); n = p.dessiner({}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}); plus = std::max(plus, p.grains); }
    verifier("un effet attaché vit", n >= 1 && p.grains >= 8 && plus <= 20 && p.vivants() == 1 && p.planche(0).lot.indices.size() == p.planche(0).lot.sommets.size() / 4 * 6);
    p.dessiner({}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0});
    verifier("il s'éteint quand on cesse de le montrer", p.vivants() == 0 && p.grains == 0);
    p.lancer(s, ici);
    for (int i = 0; i < 150; i++) { p.avancer(1 / 30.f); p.dessiner({}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}); }
    verifier("un effet lancé finit seul", p.vivants() == 0);
    ici.m[3][2] = 0.9f;
    for (int i = 0; i < 90; i++) { for (uint64_t k = 0; k < 60; k++) p.montrer(k, s, ici); p.avancer(1 / 30.f); p.dessiner({}, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}); }
    verifier("la surface couverte reste bornée", p.grains <= Particules::GRAINS && p.couverture < Particules::ECRANS * 4);
}

int main() {
    fiches();
    particules();
    {                                                    // trajets de machines : boucle du métro, ligne de l'hélicoptère
        auto norme = [](V3 u) { return std::sqrt(scal(u, u)); };
        Chemin b, l;
        for (V3 p : {V3{0, 0, 0}, V3{100, 0, 0}, V3{100, 0, 50}, V3{0, 0, 50}, V3{0, 0, 10}}) b.noeuds.push_back({p});
        l.noeuds = {{V3{0, 0, 0}}, {V3{100, 0, 0}}, {V3{100, 0, 60}}};
        V3 v;
        verifier("une boucle se referme", b.boucle() && !l.boucle() && std::fabs(b.longueur() - 300) < 0.1f && std::fabs(l.longueur() - 160) < 0.1f);
        verifier("derrière le départ, la fin du tour", norme(b.a(-20, &v) - V3{0, 0, 20}) < 0.1f && v.z < -0.9f && norme(b.a(320) - V3{20, 0, 0}) < 0.1f);
        verifier("au bout de la ligne, on s'arrête", norme(l.a(500) - V3{100, 0, 60}) < 0.1f && std::fabs(l.pres({104, 3, 30}) - 130) < 0.1f);
    }
    {                                                    // pavé arrière : double appui bref, doigts posés ignorés
        Pave p;
        double t = 1;
        int vus[3] = {};
        auto tenir = [&](std::vector<Pave::Doigt> d, int images) { for (int k = 0; k < images; k++) { t += 1 / 30.; const int c = p.lire(d.data(), int(d.size()), t); vus[c + 1]++; } };
        const Pave::Doigt tient{3, 0.8f, 0.5f}, g{4, 0.2f, 0.4f}, dr{5, 0.9f, 0.4f};
        tenir({tient}, 60); tenir({tient, g}, 3); tenir({tient}, 4); tenir({tient, g}, 3); tenir({tient}, 4);
        verifier("double appui à gauche, un doigt restant posé à droite", vus[1] == 1 && vus[2] == 0);
        tenir({}, 30); tenir({dr}, 3); tenir({}, 30); tenir({dr}, 3); tenir({}, 30); tenir({dr}, 40); tenir({}, 3); tenir({dr}, 40); tenir({}, 9);
        verifier("ni deux appuis éloignés, ni deux appuis longs", vus[2] == 0);
        tenir({dr}, 3); tenir({}, 4); tenir({dr}, 3); tenir({}, 4);
        verifier("double appui à droite", vus[1] == 1 && vus[2] == 1);
    }
    {                                                    // chaque partie a son emplacement
        Sauvegardes g("essai_");
        for (int k = 0; k < Sauvegardes::NOMBRE; k++) g.effacer(k);
        Octets c(16);
        mettre32(c, 0, 0); 
        EntetePartie e;
        e.nom = "UNE";
        verifier("premier emplacement libre", g.libre() == 1 && g.derniere() == -1);
        const bool ok = g.garder(1, e, c);
        e.nom = "DEUX";
        verifier("deux parties côte à côte", ok && g.libre() == 2 && g.garder(2, e, c) && g.libre() == 3 && g.derniere() == 2 && g.entete(1).nom == "UNE" && g.entete(2).nom == "DEUX");
        verifier("partie effacée, l'autre reste", g.effacer(1) && g.libre() == 1 && g.entete(2).nom == "DEUX");
        for (int k = 0; k < Sauvegardes::NOMBRE; k++) g.effacer(k);
    }
    {                                                    // habillage : les sommets tirés de la même façon partagent leur matrice
        Morceau m;
        m.attaches.resize(4);
        m.attaches[0].os[0] = 1; m.attaches[0].poids[0] = 248;
        m.attaches[1].os[0] = 1; m.attaches[1].poids[0] = 200; m.attaches[1].os[1] = 2; m.attaches[1].poids[1] = 48;
        m.attaches[2] = m.attaches[0]; m.attaches[2].os[3] = 9;      // un os sans poids ne compte pas
        m.ranger_facons();
        verifier("façons d'être tiré", m.facons.size() == 2 && m.facon[0] == m.facon[2] && m.facon[1] == 1 && m.facon[3] == 0xFFFF);
    }
    textures();
    composes();
    bas_ouverts();
    archive();
    modele();
    ciel();
    visite();
    animation();
    collisions();
    joueur();
    sons();
    reperes();
    combat();
    circulation();
    hud();
    ecrans();
    delits();
    histoire();
    masque();
    scenes();
    essai_decor();
    essai_jauges();
    scripts();
    missions();
    monde();
    magasin();
    peinture();
    std::printf("%d vérifications, %d erreur%s\n", total, erreurs, erreurs > 1 ? "s" : "");
    return erreurs != 0;
}
