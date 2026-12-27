// Les armes des malfrats et des policiers : lues dans la fiche de chacun, données par les scripts (6.6), tenues à la main ou rangées,
// et ce qu'ils en font. Dégâts et cadence : ceux de l'arme sur le disque. Chances de toucher et longueur d'une salve : à nous.
#include "composes.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }
}  // namespace

// Fiche : l'os de la main à +0, l'étui à +20, l'objet à +40, la place à +60 ; puis portée à +84, position en main à +90 (degrés, mètres)
// et au rangement à +A8.
std::map<std::string, FicheArme> lire_armes(Vue v) {
    std::map<std::string, FicheArme> l;
    for (size_t p = 0x3000; v.contient(p, 0xD0); p++) {
        if (v.u8(p) != 'B' || v.u8(p + 1) != 'I') continue;
        const std::string main = v.texte(p, 0x1C);
        if (main != "BIP01 R HAND" && main != "BIP01 L HAND") continue;
        FicheArme f;
        f.main = main; f.etui = v.texte(p + 0x20, 0x1C); f.objet = v.texte(p + 0x40, 0x1C);
        const std::string place = v.texte(p + 0x60, 0x1C);
        f.portee = v.f32(p + 0x84);
        if (f.objet.empty() || place.empty() || f.portee < 1 || f.portee > 500) continue;
        auto lire = [&](size_t o) { return V3{v.f32(p + o), v.f32(p + o + 4), v.f32(p + o + 8)}; };
        f.angles = lire(0x90); f.ou = lire(0x9C); f.angles_etui = lire(0xA8); f.ou_etui = lire(0xB4);
        const std::string& o = f.objet;
        f.feu = o == "MP5" ? FicheArme::RAFALE : o == "ITM_SNIPER_RIFLE" || o == "THUGRIFLE" ? FicheArme::PRECISION : o.find("PISTOL") != std::string::npos ? FicheArme::COUP : FicheArme::AUCUN;
        f.baton = o == "ITM_PIPE" || o == "ITM_CROWBAR" || o == "ITM_CRESENT_WRENCH";
        l.emplace(place, f);
    }
    return l;
}

// Trois tours successifs, X puis Y puis Z : la seule convention qui met le canon des deux mains, et des deux armes, vers l'avant.
M4 pose_arme(V3 d, V3 ou) {
    auto tour = [](int axe, float a) {
        const float c = std::cos(a * 0.0174533f), s = -std::sin(a * 0.0174533f);
        const int i = (axe + 1) % 3, j = (axe + 2) % 3;
        M4 m;
        m.m[i][i] = c; m.m[i][j] = s; m.m[j][i] = -s; m.m[j][j] = c;
        return m;
    };
    M4 m = composer(composer(tour(0, d.x), tour(1, d.y)), tour(2, d.z));
    m.m[3][0] = ou.x; m.m[3][1] = ou.y; m.m[3][2] = ou.z;
    return m;
}

// ------------------------------------------------------------------ au combat

// Il vise, le canon sur sa cible, puis tire. Bouger vite ou esquiver suffit à s'en sortir, comme se cacher.
void Combat::viser_et_tirer(Adversaire& a, Joueur& j, const Terrain& t, V3 u, float d, float dt) {
    static const int SALVE[] = {0, 3, 8, 1};
    const int genre = std::max(0, std::min(3, a.feu));
    const FicheTir& arme = tirs_de[genre];
    const struct { int coups; float cadence; } f = {std::min(SALVE[genre], std::max(1, arme.chargeur)), arme.cadence};
    a.vitesse = {};
    const bool police = a.en_face;
    if (police) { u = unite(a_plat(a.face - a.pieds)); d = norme(a.face - a.pieds); }
    const float c = std::cos(a.biais), s = std::sin(a.biais);
    const V3 vers{u.x * c - u.z * s, 0, u.x * s + u.z * c};
    V3 n = a.avant + (vers - a.avant) * std::min(1.f, 8 * dt);
    if (scal(a.avant, vers) < -0.95f) n = n + V3{a.avant.z, 0, -a.avant.x} * 0.3f;
    a.avant = unite(a_plat(n));
    if (!a.feu || (!police && geste_ == CHUTE) || (!police && d < 1.8f && std::fabs(j.pieds.y - a.pieds.y) < 1.5f)) { passer(a, Adversaire::APPROCHE, 0); a.attente = 0.3f; return; }
    if (a.coup < f.coups && a.depuis >= MISE_EN_JOUE + float(a.coup) * f.cadence) {
        a.coup++;
        a.porte = true;
        const V3 b = a.bouche_connue ? a.bouche : a.pieds + V3{0, 1.35f, 0} + a.avant * 0.6f;
        const float vite = norme(j.vitesse);
        const bool dans_le_mille = !police && hasard(0, 1) < (a.feu == FicheArme::PRECISION ? 0.9f : 0.6f) * (vite < 2.5f ? 1.f : vite < 8 ? 0.45f : 0.12f);
        V3 cible = (police ? a.face : j.pieds) + V3{0, 1.15f, 0};
        if (!dans_le_mille) cible = cible + V3{hasard(-1, 1), hasard(-0.3f, 0.9f), hasard(-1, 1)} * (0.5f + d * 0.05f);
        V3 e = unite(cible - b) * (norme(cible - b) + (dans_le_mille ? 0.f : 14.f));
        Impact i;
        const bool mur = t.collision.rayon(b, unite(e), norme(e) - 0.3f, i);
        if (mur) e = i.point - b;
        if (balles.size() < 12) balles.push_back({b, b + e, BALLE});
        etoile(b + unite(e) * 0.08f, 0.28f, false);
        tirs++;
        ou_tir = b; rafale = a.feu == FicheArme::RAFALE;
        if (mur) etoile(i.point, 0.16f, false);
        else if (dans_le_mille) {
            if (geste_ == ESQUIVE) { if (protege_ > 0) { esquives++; louer(120); } }
            else encaisser(j, float(arme.degats), u * -1.f);
        }
    }
    if (a.depuis >= MISE_EN_JOUE + float(f.coups - 1) * f.cadence + 0.5f) {
        passer(a, police ? Adversaire::GUETTE : Adversaire::APPROCHE, 0);
        const Tactique& t = tactique_de(a);                 // le temps entre deux salves : celui du groupe, selon la distance
        const bool loin = d > 10;
        a.attente = std::max(0.4f, (loin ? t.loin_delai : t.moyen_delai) + (loin ? hasard(-t.loin_ecart, t.loin_ecart) : hasard(-t.moyen_ecart, t.moyen_ecart)));
        if (genre == FicheArme::PRECISION) a.attente = std::max(a.attente, arme.cadence);
        if (hasard(0, 1) > (loin ? t.loin_chance : t.moyen_chance)) a.attente += 1;
    }
}

void Combat::tirer_de(V3 b, V3 cible, const Terrain& t) {
    cible = cible + V3{hasard(-1, 1), hasard(-0.4f, 0.8f), hasard(-1, 1)} * 0.8f;
    const V3 e = cible - b;
    Impact i;
    const V3 bout = t.collision.rayon(b, unite(e), norme(e) + 10, i) ? i.point : cible + unite(e) * 10;
    if (balles.size() < 12) balles.push_back({b, bout, BALLE});
    etoile(b + unite(e) * 0.08f, 0.26f, false);
    tirs++;
    ou_tir = b; rafale = false;
}

// ------------------------------------------------------------------ dans la ville

const FicheArme* Monde::fiche_arme(const Entite& e, const std::string& place) const {
    auto dans = [&](const std::map<std::string, FicheArme>& l) { const auto i = l.find(place); return i == l.end() ? nullptr : &i->second; };
    auto lue = armes_lues_.find(e.modele);
    if (lue == armes_lues_.end()) {
        auto m = e.acteur && e.acteur->modele && !e.acteur->modele->armes.empty() ? e.acteur->modele : coulisses.modele(e.modele);
        if (m && !m->armes.empty()) lue = armes_lues_.emplace(e.modele, m->armes).first;
    }
    if (lue != armes_lues_.end()) if (const FicheArme* f = dans(lue->second)) return f;
    if (combat) if (const FicheArme* f = dans(combat->armes)) return f;
    for (const auto& l : armes_lues_) if (const FicheArme* f = dans(l.second)) return f;
    return nullptr;
}

void Monde::armer(Entite& e, const std::string& place, int nombre) {
    auto i = std::find(e.armes.begin(), e.armes.end(), place);
    if (nombre > 0 && i == e.armes.end() && e.armes.size() < 4) e.armes.push_back(place);
    if (nombre <= 0 && i != e.armes.end()) e.armes.erase(i);
}

// Ce que le combat doit savoir de ce qu'il porte ; et s'il vient d'être désarmé ou mis à terre, l'arme tombe.
void Monde::suivre_armes(Entite& e, Adversaire& a) {
    a.feu = 0; a.baton = a.gauche = a.droite = false;
    if (e.armes.empty()) { a.desarme = false; return; }
    const bool perd = a.desarme || a.etat == Adversaire::PROJETE || a.etat == Adversaire::HORS_COMBAT || e.mort;
    for (const std::string& n : e.armes) {
        const FicheArme* f = fiche_arme(e, n);
        if (!f) continue;
        if (perd) {
            const std::string os = f->main;
            const V3 p = combat->os(a, os);
            if (tombees_.size() < 8) tombees_.push_back({f->objet, p, a.desarme ? unite(pieds_ - a.pieds) * 4.f + V3{0, 3, 0} : a.vitesse * 0.5f + V3{0, 1.5f, 0}, a.avant, 0, false});
        } else {
            if (f->feu) { a.feu = std::max(a.feu, int(f->feu)); (f->main == "BIP01 L HAND" ? a.gauche : a.droite) = true; }
            a.baton = a.baton || f->baton;
        }
    }
    a.en_face = false;
    if (!perd && a.feu && norme(pieds_ - a.pieds) > 14) {
        float mieux = 35;
        for (uint32_t n : policiers_) if (const Entite* q = entite(n)) if (const float l = norme(q->p - a.pieds); l < mieux) { mieux = l; a.en_face = true; a.face = q->p - V3{0, 1, 0}; }
    }
    if (perd) {
        int genre = 0;
        uint32_t place = 0;                // le jeu tient ce compte dans ses statistiques
        if (a.desarme && magasin.variable("gv_enemies_disarmed", genre, place)) { Octets& v = machine.partage(genre); if (place + 4 <= v.size()) { float n = 0; std::memcpy(&n, &v[place], 4); n += 1; std::memcpy(&v[place], &n, 4); } }
        e.armes.clear();
        a.desarme = false;
    }
}

void Monde::poser_arme(const std::string& nom, const std::string& objet, const M4& place) {
    const auto g = gabarits_.find(objet);
    if (g == gabarits_.end()) return;
    for (size_t i = 0; i < g->second.parties.size(); i++) {
        const Morceau_& q = g->second.parties[i];
        if (q.lots.empty()) continue;
        Objet y;
        y.nom = nom + "/" + std::to_string(i);
        y.lots = &q.lots; y.images = &g->second.images; y.place = place;
        y.modele = 0x5D000000u + (unsigned(std::distance(gabarits_.begin(), g)) << 4) + unsigned(i);
        const V3 ou{place.m[3][0], place.m[3][1], place.m[3][2]}, r{1, 1, 1};
        y.boite.ajouter(ou - r); y.boite.ajouter(ou + r);
        vus_.insert(y.nom);
        acteurs_.push_back(y);
    }
}

// En main quand il se bat ou que son script l'a fait dégainer (3.6), sinon à la ceinture.
void Monde::montrer_armes(Entite& e, V3 oeil) {
    Adversaire* a = e.engage && combat ? combat->trouver(e.numero) : nullptr;
    if (a) { a->bouche_connue = false; if (!a->visible) return; }
    else if (!e.acteur || !e.acteur->pose) return;
    if (norme((a ? a->pieds : e.acteur->pieds) - oeil) > 45) return;
    int rang = 0;
    for (const std::string& n : e.armes) {
        const FicheArme* f = fiche_arme(e, n);
        if (!f) continue;
        const bool en_main = f->etui.empty() || e.degaine || (a && !a->passif && a->etat != Adversaire::GUETTE);
        M4 os;
        if (!repere_de(e.numero, en_main ? f->main : f->etui, os)) continue;
        const M4 place = composer(en_main ? pose_arme(f->angles, f->ou) : pose_arme(f->angles_etui, f->ou_etui), os);
        poser_arme("ARME" + std::to_string(e.numero & 0xFFFFF) + "." + std::to_string(rang++), f->objet, place);
        if (a && f->feu && en_main && (!a->bouche_connue || (combat->tirs & 1))) {        // deux armes : elles tirent à tour de rôle
            const V3 z{place.m[2][0], place.m[2][1], place.m[2][2]};
            a->bouche = V3{place.m[3][0], place.m[3][1], place.m[3][2]} + z * 0.24f;
            a->bouche_connue = true;
            const V3 q = a_plat(z);
            if (a->etat == Adversaire::VISE && a->depuis > 0.35f && norme(q) > 0.3f) {        // le bras ne pointe pas tout à fait devant lui : le corps compense
                const V3 dr{a->avant.z, 0, -a->avant.x};
                a->biais += (std::atan2(scal(q, dr), scal(q, a->avant)) - a->biais) * 0.2f;
            }
        }
    }
}

void Monde::avancer_armes(float dt) {
    // Les policiers armés répondent aux malfrats qui leur font face.
    policiers_.clear();
    for (auto& i : entites_) {
        Entite& e = i.second;
        if (e.armes.empty() || e.modele != "COP" || e.mort || !e.visible || !e.acteur || !e.acteur->pose) continue;
        policiers_.push_back(i.first);
        if ((e.tir -= dt) > 0 || !combat || !terrain) continue;
        e.tir = 0.7f + 0.13f * float((combat->tirs * 7 + int(i.first)) % 11);
        const Adversaire* vise = nullptr;
        for (const Adversaire& a : combat->groupe) if (a.en_face && a.debout() && (!vise || norme(a.pieds - e.p) < norme(vise->pieds - e.p))) vise = &a;
        M4 main;
        if (vise && repere_de(i.first, "BIP01 L HAND", main)) combat->tirer_de({main.m[3][0], main.m[3][1] + 0.05f, main.m[3][2]}, vise->pieds + V3{0, 1.2f, 0}, *terrain);
    }
    for (Tombee& t : tombees_) {
        t.age += dt;
        if (t.posee) continue;
        t.v.y -= 14 * dt;
        t.p = t.p + t.v * dt;
        t.tour += 9 * dt;
        Impact i;
        if (terrain && t.v.y < 0 && terrain->sol(t.p + V3{0, 0.6f, 0}, 0.75f, i) && t.p.y <= i.point.y + 0.06f) { t.p.y = i.point.y + 0.04f; t.posee = true; }
        if (t.age > 4) t.posee = true;
    }
    tombees_.erase(std::remove_if(tombees_.begin(), tombees_.end(), [](const Tombee& t) { return t.age > 12; }), tombees_.end());
}

void Monde::montrer_tombees(V3 oeil) {
    int rang = 0;
    for (const Tombee& t : tombees_) {
        const std::string nom = "TOMBEE" + std::to_string(rang++);
        if (norme(t.p - oeil) > 45) continue;
        // Au sol, l'arme est couchée sur le flanc ; en l'air, elle tourne sur elle-même.
        const float k = t.posee ? 0 : t.tour;
        const V3 z = unite(t.avant * std::cos(k) + V3{0, std::sin(k), 0}), x{0, t.posee ? 1.f : 0.f, 0}, cote = t.posee ? x : unite(vect(V3{0, 1, 0}, t.avant)), y = vect(z, cote);
        poser_arme(nom, t.objet, M4{{{cote.x, cote.y, cote.z, 0}, {y.x, y.y, y.z, 0}, {z.x, z.y, z.z, 0}, {t.p.x, t.p.y, t.p.z, 1}}});
    }
}

}  // namespace sm2
