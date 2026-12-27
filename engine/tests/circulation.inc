// Voies et foule, sur un réseau fabriqué : deux carrefours, une rue et un trottoir.
#include "../core/foule.hpp"
#include <limits>

namespace {
struct Fabrique {
    Octets o;
    size_t arrivee = 0, longueur = 0, depuis = 0, nombre = 0, x = 0;   // places des valeurs à fausser
};
Fabrique reseau() {
    Fabrique f;
    Octets& o = f.o;
    o.resize(0x3C + 2 * 4);
    mettre32(o, 0x08, 1); mettre32(o, 0x10, 1); mettre32(o, 0x2C, 2);
    for (int c = 0; c < 2; c++) {
        size_t p = o.size();
        o.resize(p + 0x54);
        mettreT(o, p + 0x3C, "RUE");
        for (int cote = 0; cote < 4; cote++) {
            p = o.size();
            o.resize(p + 0x18);
            if (cote != c * 2) continue;
            mettre32(o, p + (c ? 4 : 12), 1);
            f.arrivee = o.size();
            mettre32(o, o.size(), uint32_t(-1));
            mettre32(o, o.size(), uint32_t(-1));
        }
    }
    for (int sorte = 0; sorte < 2; sorte++) {
        o.resize(o.size() + 4);
        const size_t p = o.size();
        o.resize(p + 0x70 + 2 * 12);
        mettre32(o, p + 4, 2); mettre32(o, p + 0x5C, 1); mettreF(o, p + 0x64, 40);
        for (int i = 0; i < 2; i++) { mettreF(o, p + 0x70 + i * 12, sorte ? 8.f : 0.f); mettreF(o, p + 0x74 + i * 12, 1); mettreF(o, p + 0x78 + i * 12, 40.f * float(i)); }
        f.nombre = p + 4; f.depuis = p + 0x60; f.longueur = p + 0x64; f.x = p + 0x70;
    }
    return f;
}
bool refuse(size_t place, uint32_t valeur) {
    Octets o = reseau().o;
    mettre32(o, place, valeur);
    Voies v;
    return !v.lire(o);
}
bool refuse_reel(size_t place, float valeur) {
    uint32_t u;
    std::memcpy(&u, &valeur, 4);
    return refuse(place, u);
}
}  // namespace

static void circulation() {
    const Fabrique f = reseau();
    auto v = std::make_shared<Voies>();
    verifier("réseau de voies lu", v->lire(f.o) && v->routes.size() == 1 && v->trottoirs.size() == 1 && v->carrefours.size() == 2);
    verifier("voie, carrefour et boîte à leur place", v->routes.size() == 1 && v->carrefours.size() == 2 && v->routes[0].vers == 1 && v->routes[0].longueur == 40 &&
             v->carrefours[1].cotes[2].arrivees == std::vector<int>{-1} && v->carrefours[0].rues[0] == "RUE" && v->boite.max.x == 8 && v->boite.max.z == 40);
    bool tous = true;
    for (size_t n = 0; n < f.o.size(); n++) {                 // copie ajustée : un débordement se verrait
        const Octets court(f.o.begin(), f.o.begin() + long(n));
        Voies w;
        tous = !w.lire(court) && tous;
    }
    verifier("fichier tronqué refusé à toutes les longueurs", tous);
    Octets long_ = f.o;
    long_.push_back(0);
    Voies w;
    verifier("octet en trop refusé", !w.lire(long_));
    verifier("nombres de voies et de carrefours absurdes refusés", refuse(0x08, 0xFFFFFFFFu) && refuse(0x10, 2001) && refuse(0x2C, 0x7FFFFFFF) && refuse(0x34, 3) && refuse(f.nombre, 1) && refuse(f.nombre, 0xFFFFFFFFu));
    verifier("indices de voie et de carrefour invalides refusés", refuse(f.arrivee, 0) && refuse(f.arrivee, 2) && refuse(f.arrivee, uint32_t(-2)) && refuse(f.arrivee, 0x80000000u) && refuse(f.depuis, 2) && refuse(f.depuis, uint32_t(-1)));
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    verifier("longueur absurde refusée", refuse_reel(f.longueur, nan) && refuse_reel(f.longueur, inf) && refuse_reel(f.longueur, -1) && refuse_reel(f.longueur, 1e30f));
    verifier("point absurde refusé", refuse_reel(f.x, nan) && refuse_reel(f.x, -inf) && refuse_reel(f.x, 1e30f));

    Foule foule;
    Terrain t;
    auto vide = [&] {
        bool rien = foule.liste_passants().empty() && foule.liste_voitures().empty() && foule.ombres().empty() && t.mobiles.liste.empty();
        for (const Objet& o : foule.objets()) rien = rien && !o.lots;
        return rien && !foule.etat.passants && !foule.etat.voitures && !foule.etat.en_fuite;
    };
    foule.avancer({}, {0, 3, -5}, 0, t, 1 / 30.f);
    verifier("sans modèles sur un terrain vide : personne", vide() && foule.objets().size() == 14 + 10 * 3 && foule.octets() == 0);
    Archive archive;
    int etapes = 1;
    while (etapes < 100 && foule.etape(archive)) etapes++;
    verifier("archive absente : le chargement s'arrête", etapes < 100 && !foule.etape(archive));
    t.voies["A"] = v;
    for (float dt : {0.f, -1.f, 1e9f, inf, nan}) foule.avancer({}, {0, 3, -5}, 0, t, dt);
    verifier("pas de temps nul, négatif, énorme ou non fini", vide());
    foule.effrayer({}, 1e9f, t);
    verifier("effrayer une rue déserte", vide());
    foule.passants = 1000; foule.voitures = -5;
    foule.avancer({500, 0, 500}, {500, 3, 495}, 0, t, 0.1f);
    verifier("nombres voulus bornés", foule.passants == Foule::PASSANTS_MAX && foule.voitures == 0 && foule.objets().size() == size_t(Foule::PASSANTS_MAX) + 10 * 3);
    foule.vider(); foule.vider();
    t.retirer("A");
    foule.avancer({}, {0, 3, -5}, 0, t, 0.1f);
    verifier("vider puis retirer le quartier", vide());
}
