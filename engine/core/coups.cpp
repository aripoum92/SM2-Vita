// Les coups achetés au magasin : enchaînements de boutons, saut chargé, coup depuis la toile ou le mur, grappin, ficelage à plusieurs.
// Les suites de boutons sont celles des textes du disque ; les animations sont reconnues à leur nom (QW J KNEE : carré, rond, saut, genou).
// Les dégâts viennent de la fiche du héros quand elle les donne ; portées et élans sont à nous.
#include "combat.hpp"
#include <algorithm>

namespace sm2 {

namespace {
enum Effet { PROJETTE, LEVE, ARRIERE, CERCLE, ETOURDIT, SUSPEND, TOUS_FICELLES, PASSAGE, POURSUITE };
struct Special { uint32_t achat; const char* suite; const char* geste; float porte, duree, portee, degats; Effet effet; float approche; };   // C carré, R rond, T triangle, X croix
const Special SPECIAUX[] = {
    {Atouts::GENOU, "CRX", "SM2QWJKNEE", 0.2f, 0.8f, 2.1f, 26, LEVE, 5}, {Atouts::RETRO, "CRT", "SM2QWWTHROW", 0.3f, 0.9f, 2.4f, 22, ARRIERE, 3},
    {Atouts::SISMIQUE, "RCX", "SM2WEBKCKJMP", 0.4f, 1.0f, 5.5f, 24, CERCLE, 0}, {Atouts::ETOURDIT, "CCT", "SM2QQC2", 0.2f, 0.8f, 2.1f, 12, ETOURDIT, 3.4f},
    {Atouts::MULE, "CCTC", "SM2QQCAKCK", 0.25f, 0.9f, 2.6f, 36, PROJETTE, 4}, {Atouts::MARTEAU, "CCRR", "SM2QQWW", 0.25f, 0.7f, 2.6f, 11, PROJETTE, 3},
    {Atouts::MARTEAU, "CCRRR", "SM2QQWW", 0.25f, 0.7f, 3, 11, PROJETTE, 3}, {Atouts::MARTEAU, "CCRRRR", "SM2QQWW", 0.25f, 0.7f, 3, 11, PROJETTE, 3},
    {Atouts::MARTEAU, "CCRRRRR", "SM2QQWW", 0.25f, 0.7f, 3, 11, PROJETTE, 3}, {Atouts::MARTEAU, "CCRRRRRR", "SM2QQWW", 0.25f, 0.7f, 3.4f, 24, CERCLE, 3},
    {Atouts::INTERCEPTION, "RCRC", "SM2QQWA", 0.3f, 0.9f, 2.6f, 32, PROJETTE, 9}, {Atouts::SUSPENSION, "CCRX", "SM2WEBHANGER", 0.4f, 1.1f, 6, 0, SUSPEND, 0},
    {Atouts::SUPER_TOILE, "RCRR", "SM2WEBKCKWEB", 0.3f, 0.9f, 7, 6, TOUS_FICELLES, 0}, {Atouts::TOURBILLON, "TCC", "SM2DODGEBCKATCKATCK", 0.25f, 0.9f, 3.2f, 28, CERCLE, 3},
    {Atouts::LANCE, "TCX", "SM2DODGEBCKATCKJMP", 0.25f, 0.9f, 2.3f, 22, LEVE, 4}, {Atouts::HEROS, "", "SM2CHARGEPUN", 0.3f, 0.9f, 3, 60, PROJETTE, 4},
    {Atouts::EPAULE, "", "SM2SHOULDERSLAM", 0.25f, 0.9f, 3, 55, LEVE, 7}, {Atouts::BOULET, "", "SM2SWGKCK", 0.1f, 1.2f, 2.8f, 30, PASSAGE, 0},
    {Atouts::MISSILE, "", "SM2HUMANMISSILE", 0.1f, 1.4f, 2, 40, POURSUITE, 0}};
constexpr int NB = int(sizeof SPECIAUX / sizeof SPECIAUX[0]);
constexpr int PREMIER = 8;                 // rang du premier dans la liste des coups ; avant, ceux de départ et le troisième coup aérien
constexpr float MISSILE_PORTEE = 26, MISSILE_VITESSE = 26, GRAPPIN_PORTEE = 20;

float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }
int rang(uint32_t achat) { for (int k = 0; k < NB; k++) if (SPECIAUX[k].achat == achat) return k; return -1; }
bool finit(const std::string& s, const char* f) { const std::string x = f; return s.size() >= x.size() && !s.compare(s.size() - x.size(), x.size(), x); }
}  // namespace

std::vector<std::string> avec_speciaux(std::vector<std::string> l) {
    l.insert(l.end(), {"SMAIRATTACK3", "SMAIRJMP", "SM2WEBYANKB", "SM2WEBYANKL", "SM2WEBYANKR", "SM2WEBYANKU", "SM2AIRGRAPIDL", "SM2AIRGRAPPILEDR", "SM2AIRGRAPWEBSLAM"});
    for (const Special& s : SPECIAUX) if (std::find(l.begin(), l.end(), s.geste) == l.end()) l.push_back(s.geste);
    return l;
}

void Combat::ajouter_speciaux(std::vector<Coup>& l) {
    l.push_back({"SMAIRATTACK3", 0.07f, 0.67f, 2.3f, 15, false, 0, true});
    for (const Special& s : SPECIAUX) l.push_back({s.geste, s.porte, s.duree, s.portee, s.degats, true});
    // L'ordre est celui de Combat::Suite.
    for (const char* n : {"SM2DODGEBCKATCK", "SM2DODGELEFTATCK2", "SM2DODGERIGHT2ATCK"}) l.push_back({n, 0.23f, 1, 2.1f, 35, true});
    for (const char* n : {"SM2BACKPUNCH", "SM2ATTACKL", "SM2ATTACKR"}) l.push_back({n, 0.2f, 0.8f, 1.9f, 5, false});
    for (const char* n : {"SM2HEROATTACK1", "SM2HEROATTACK2", "SM2QSQMULEKCK"}) l.push_back({n, 0.2f, 1, 2.1f, 20, false});
    for (const char* n : {"SM2AIRHEROATTACK1", "SM2AIRHEROATTACK2", "SM2AIRHEROATTACK3", "SM2AIRHEROATTACK4"}) l.push_back({n, 0.27f, 0.9f, 2.3f, 25, true, 0, true});
    l.push_back({"SM2AIRKCK2", 0.1f, 0.73f, 2.3f, 20, true, 0, true});
}

// Un passage et une poursuite durent plus longtemps que leur animation ; un coup dont le repère manque touche à mi-course.
void Combat::regler_speciaux() {
    for (int k = 0; k < NB; k++) {
        Coup& c = coups_[size_t(PREMIER + k)];
        if (SPECIAUX[k].effet >= PASSAGE) c.duree = SPECIAUX[k].duree;
        c.porte = std::min(c.porte, c.duree * 0.6f);
    }
}

// Lit les boutons avant les coups ordinaires. Vrai : l'appui est pris.
bool Combat::special(Joueur& j, const Manette& m, bool frappe, bool rond, bool esquive, V3 voulu, float force) {
    const bool saut = m.saut && !saut_avant_, au_sol = j.etat == Joueur::SOL || j.etat == Joueur::COMBAT;
    saut_avant_ = m.saut;
    if (au_sol && t_air_ > 0.3f) { rebond_ = false; suite_air_ = 0; }
    if (!atouts_.coups || geste_ == ENCAISSE) { attendu_ = -1; return false; }
    using A = Atouts;
    const V3 sens = force > 0.3f ? unite(voulu) : unite(a_plat(j.avant));

    if (prise_ >= 0 && j.etat == Joueur::AIR && size_t(prise_) < groupe.size()) {        // un ennemi au bout de la toile
        if (esquive && atouts_.a(A::PILON)) {
            Joueur::Geste g;
            g.nom = "SM2AIRGRAPPILEDR"; g.duree = 1;
            j.agir(g, j.avant);
            j.vitesse = {0, -26, 0};
            pilon_ = true;
            return true;
        }
        if (rond && atouts_.a(A::TOILE_AIR)) {
            Joueur::Geste g;
            g.nom = "SM2AIRGRAPWEBSLAM"; g.duree = 0.8f;
            j.agir(g, sens);
            const int k = prise_;
            prise_ = -1;
            for (size_t i = 0; i < groupe.size(); i++) {
                Adversaire& a = groupe[i];
                const V3 e = a.pieds - j.pieds;
                if (int(i) != k && (norme(a_plat(e)) > 6 || std::fabs(e.y) > 8 || !a.debout())) continue;
                toucher(a, (int(i) == k ? 34.f : 20.f) * atouts_.force, int(i) == k ? sens : unite(a_plat(e) + sens * 0.01f), true);
                if (int(i) == k) a.vitesse = sens * 7 + V3{0, -12, 0};
            }
            return true;
        }
        return esquive || rond || frappe;
    }
    const bool cote_a_cote = m.lacher && m.esquive && (rond || esquive);
    if (cote_a_cote && atouts_.a(A::GRAPPIN) && prise_ < 0 && (au_sol || j.etat == Joueur::AIR)) {
        int k = viser(j, sens, GRAPPIN_PORTEE, 0.4f, true, 14);
        if (k < 0) k = viser(j, sens, 9, -1.1f, true, 14);
        if (k >= 0) {
            const V3 e = groupe[size_t(k)].pieds - j.pieds;
            Joueur::Geste g;
            g.nom = j.etat == Joueur::AIR ? "SM2AIRGRAPIDL" : "SM2WEBYANKB"; g.duree = 0.6f; g.libre = 0.45f;
            j.agir(g, a_plat(e));
            geste_ = TOILE; t_geste_ = 0; porte_ = true; encore_ = false; repos_toile_ = 0.5f;
            sens_ = unite(a_plat(e) + sens * 0.01f);
            prise_ = k; t_prise_ = 0; pilon_ = false;
            attendu_ = -1;
            touches_.clear();
            return true;
        }
    }
    if (frappe && j.etat == Joueur::FIL && atouts_.a(A::BOULET)) {
        j.detacher(j.vitesse);
        lancer_special(j, rang(A::BOULET), unite(a_plat(j.vitesse) + sens * 0.1f));
        return true;
    }
    if (frappe && atouts_.a(A::MISSILE) && ((j.etat == Joueur::MUR && j.allure() > 7) || (j.etat == Joueur::AIR && j.hors_du_mur < 0.8f))) {
        int k = viser(j, sens, MISSILE_PORTEE, -1.1f, true, 40);
        if (k >= 0) {
            if (j.etat == Joueur::MUR) j.detacher(j.haut * 6 + V3{0, 3, 0});
            lancer_special(j, rang(A::MISSILE), a_plat(groupe[size_t(k)].pieds - j.pieds));
            cible_ = k;
            return true;
        }
    }
    if (saut && t_air_ < 0.3f && !rebond_ && atouts_.a(A::REBOND)) {
        const int k = viser(j, sens, 3.5f, -1.1f, true);
        if (k >= 0) {
            Joueur::Geste g;
            g.nom = "SMAIRJMP"; g.duree = 0.5f;
            if (j.etat != Joueur::AIR) j.detacher(sens * 2);
            j.agir(g, sens);
            j.rebondir(10);
            toucher(groupe[size_t(k)], 12 * atouts_.force, sens, false);
            rebond_ = true;
            geste_ = RIEN;
            return true;
        }
    }
    if (frappe && au_sol && j.charge >= 0.98f) {
        const uint32_t c = j.allure() > 4 && atouts_.a(A::EPAULE) ? uint32_t(A::EPAULE) : atouts_.a(A::HEROS) ? uint32_t(A::HEROS) : 0u;
        if (c) { lancer_special(j, rang(c), sens); j.saut_pris = true; touches_.clear(); return true; }
    }

    const char c = frappe ? 'C' : rond ? 'R' : esquive ? 'T' : saut ? 'X' : 0;
    bool pris = false;
    if (c) {
        if (t_touche_ > 1.2f) touches_.clear();
        t_touche_ = 0;
        touches_ += c;
        if (touches_.size() > 12) touches_.erase(0, touches_.size() - 12);
        if (au_sol) {
            size_t l = 0;
            for (int k = 0; k < NB; k++) {
                const size_t n = std::string(SPECIAUX[k].suite).size();
                if (n > l && atouts_.a(A::Coup(SPECIAUX[k].achat)) && finit(touches_, SPECIAUX[k].suite)) { l = n; attendu_ = k; sens_attendu_ = sens; pris = true; }
            }
            if (pris && c == 'X') j.saut_pris = true;
        }
    }
    if (attendu_ >= 0) {                   // il part dès que le coup d'avant a porté
        const bool pret = j.etat == Joueur::SOL || (au_sol && porte_ && t_geste_ > (geste_ == COUP ? coups_[size_t(coup_)].porte / 1.15f + 0.1f : 0.25f));
        if (!au_sol || t_touche_ > 0.9f) attendu_ = -1;
        else if (pret) { const int k = attendu_; attendu_ = -1; lancer_special(j, k, sens_attendu_); return true; }
    }
    return pris;
}

void Combat::lancer_special(Joueur& j, int k, V3 sens) {
    const Special& s = SPECIAUX[k];
    const bool encore = s.achat == Atouts::MARTEAU && coup_ >= PREMIER && coup_ < PREMIER + NB && SPECIAUX[coup_ - PREMIER].achat == s.achat && t_geste_ < 1.5f && cible_ >= 0 && size_t(cible_) < groupe.size();
    const int tenu = cible_;
    coup_ = PREMIER + k;
    const Coup& c = coups_[size_t(coup_)];
    const bool vol = s.effet >= PASSAGE;
    cible_ = encore ? tenu : viser(j, sens, std::max(5.f, s.approche + 2.5f), 0.3f, vol);
    if (cible_ < 0) cible_ = viser(j, sens, 3, -1.1f, vol);
    V3 cap = sens;
    float d = 1.2f + s.approche * 0.4f;
    if (cible_ >= 0) {
        const V3 e = a_plat(groupe[size_t(cible_)].pieds - j.pieds);
        d = norme(e);
        if (d > 0.1f) cap = e * (1 / d);
    }
    const float r = 1.15f, quand = c.porte / r;
    Joueur::Geste g;
    g.nom = c.nom; g.duree = c.duree / r; g.rythme = r;
    g.libre = quand + 0.1f; g.elan_fin = quand;
    g.elan = cap * std::min(18.f, borner(d - 1.2f, 0, s.approche) / std::max(0.08f, quand));
    j.agir(g, cap);
    geste_ = vol ? COUP_AIR : COUP;
    sens_ = cap;
    t_geste_ = 0;
    porte_ = encore_ = false;
    suite_ = 0;
}

void Combat::porter_special(Joueur& j) {
    const Special& s = SPECIAUX[coup_ - PREMIER];
    const Coup& c = coups_[size_t(coup_)];
    const float degats = c.degats * atouts_.force;
    if (s.effet >= PASSAGE) return;        // ceux-là touchent en route : suivre_special
    const bool rond = s.effet == CERCLE || s.effet == TOUS_FICELLES;
    const size_t n = groupe.size();
    for (size_t k = 0; k < n; k++) {
        Adversaire& a = groupe[k];
        const V3 e = a.pieds - j.pieds;
        const float d = norme(a_plat(e));
        const bool marteau = s.achat == Atouts::MARTEAU && int(k) == cible_;      // il tient encore la toile, même à terre
        if (!(a.debout() || (marteau && a.etat != Adversaire::HORS_COMBAT)) || d > c.portee * (marteau ? 2 : 1) || std::fabs(e.y) > (marteau ? 4 : 1.8f)) continue;
        const V3 u = d > 0.1f ? a_plat(e) * (1 / d) : sens_;
        if (!rond && int(k) != cible_ && d > 0.5f && scal(u, sens_) < 0.6f) continue;
        switch (s.effet) {
        case LEVE: toucher(a, degats, u, true); if (a.etat == Adversaire::PROJETE) a.vitesse = u * 1.5f + V3{0, 8.5f, 0}; break;
        case ARRIERE:                      // il passe par-dessus et fauche ceux de derrière
            if (int(k) != cible_) break;
            a.pieds = j.pieds - sens_ * 1.1f;
            toucher(a, degats, sens_ * -1.f, true);
            if (a.etat == Adversaire::PROJETE) a.vitesse = sens_ * -8.f + V3{0, 3.5f, 0};
            for (size_t i = 0; i < n; i++) {
                Adversaire& b = groupe[i];
                const V3 q = b.pieds - j.pieds;
                if (i != k && b.debout() && norme(a_plat(q)) < 6 && std::fabs(q.y) < 1.8f && scal(unite(a_plat(q)), sens_) < -0.7f) toucher(b, degats * 0.7f, sens_ * -1.f, true);
            }
            break;
        case ETOURDIT: toucher(a, degats, u, false); if (a.etat == Adversaire::TOUCHE) passer(a, Adversaire::ENGLUE, 4); break;
        case SUSPEND: if (int(k) == cible_ || cible_ < 0) { a.ligote = true; a.elu = false; a.vitesse = {}; coups_portes++; a.sante = 0; passer(a, Adversaire::HORS_COMBAT, 0); a.ligote = true; } break;
        case TOUS_FICELLES:
            toucher(a, degats, u, false);
            if (a.etat == Adversaire::TOUCHE || a.etat == Adversaire::ENGLUE) { a.vitesse = {}; passer(a, Adversaire::ENGLUE, 7); a.ligote = true; }
            if (fils.size() < 8) fils.push_back({j.centre() + V3{0, 0.4f, 0}, a.pieds + V3{0, 1.2f, 0}, 0.25f});
            break;
        default: toucher(a, degats, u, true); if (marteau && a.etat == Adversaire::PROJETE) a.vitesse = {0, 3.5f, 0}; if (a.etat == Adversaire::PROJETE && (s.achat == Atouts::MULE || s.achat == Atouts::HEROS)) a.vitesse = u * 10 + V3{0, 5, 0}; break;
        }
    }
}

// Ce qui dure : le grappin qui ramène, le coup qui traverse, la poursuite, et le fil d'un lancer de toile.
void Combat::suivre_special(Joueur& j, float dt) {
    t_touche_ += dt;
    t_air_ = geste_ == COUP_AIR && porte_ ? 0 : t_air_ + dt;
    const V3 poing = main(j);
    if (tenue_ >= 0 && size_t(tenue_) < groupe.size()) {                       // tendu de la main à la poitrine ; il y arrive en un éclair
        const V3 b = os(groupe[size_t(tenue_)], "bip01 spine1");
        fils.push_back({poing, poing + (b - poing) * std::min(1.f, tenue_depuis_ / 0.08f), 0.001f});
    } else if (tiree_reste_ > 0 && size_t(tiree_) < groupe.size()) fils.push_back({poing, os(groupe[size_t(tiree_)], "bip01 spine1"), 0.001f});
    if (j.tire()) fils.push_back({poing, j.attache, 0.001f});
    if (prise_ >= 0) {
        t_prise_ += dt;
        if (size_t(prise_) >= groupe.size() || geste_ == ENCAISSE || geste_ == CHUTE || groupe[size_t(prise_)].etat == Adversaire::HORS_COMBAT) { prise_ = -1; pilon_ = false; return; }
        Adversaire& a = groupe[size_t(prise_)];
        const bool vol = j.etat == Joueur::AIR;
        if (pilon_ && !vol) {              // le marteau-pilon arrive au sol
            pilon_ = false;
            const int k = prise_;
            prise_ = -1;
            for (size_t i = 0; i < groupe.size(); i++) {
                const V3 e = groupe[i].pieds - j.pieds;
                if (int(i) == k) toucher(groupe[i], 45 * atouts_.force, j.avant, true);
                else if (groupe[i].debout() && norme(a_plat(e)) < 4 && std::fabs(e.y) < 2) toucher(groupe[i], 18 * atouts_.force, unite(a_plat(e) + j.avant * 0.01f), true);
            }
            return;
        }
        if (a.etat != Adversaire::TOUCHE) passer(a, Adversaire::TOUCHE, 2);
        a.depuis = std::min(a.depuis, 0.3f);
        a.vitesse = {};
        const V3 but = j.pieds + a_plat(j.avant) * 1.1f;
        a.pieds = a.pieds + (but - a.pieds) * std::min(1.f, dt * 10);
        a.avant = unite(a_plat(j.avant)) * -1.f;
        fils.push_back({poing, os(a, "bip01 spine1"), 0.001f});
        if (vol && !pilon_) j.vitesse.y = std::max(j.vitesse.y, -3.f);
        if (vol ? t_prise_ > 1.6f && !pilon_ : t_prise_ > 0.4f) {
            prise_ = -1;
            if (vol) { a.vitesse = a_plat(j.avant) * 2; passer(a, Adversaire::PROJETE, 0); } else passer(a, Adversaire::TOUCHE, 1.3f);
        }
    }
    if (geste_ != COUP_AIR || coup_ < PREMIER || coup_ >= PREMIER + NB) return;
    const Special& s = SPECIAUX[coup_ - PREMIER];
    const float degats = coups_[size_t(coup_)].degats * atouts_.force;
    if (s.effet == PASSAGE) {
        for (Adversaire& a : groupe) {
            const V3 e = a.pieds - j.pieds;
            if (a.debout() && norme(a_plat(e)) < 2.8f && std::fabs(e.y) < 3.6f) toucher(a, degats, unite(a_plat(j.vitesse) + sens_ * 0.1f), true);
        }
    } else if (cible_ >= 0 && size_t(cible_) < groupe.size()) {
        Adversaire& a = groupe[size_t(cible_)];
        const V3 e = a.pieds + V3{0, 0.5f, 0} - j.pieds;
        const float d = norme(e);
        if (d < 1.9f) {
            toucher(a, degats, unite(a_plat(e) + sens_ * 0.01f), true);
            j.vitesse = a_plat(j.vitesse) * 0.15f + V3{0, 6, 0};
            geste_ = RIEN;
        } else j.vitesse = e * (MISSILE_VITESSE / d);
    }
}

// Ficelage à plusieurs : les plus proches de celui qu'on ligote partagent sa toile.
void Combat::ficeler_voisins(size_t k, V3 main) {
    for (int n = 1; n < atouts_.toiles; n++) {
        int choix = -1;
        float mieux = 9;
        for (size_t i = 0; i < groupe.size(); i++) {
            const Adversaire& a = groupe[i];
            const float d = norme(a.pieds - groupe[k].pieds);
            if (i != k && a.debout() && !a.ligote && d < mieux) { mieux = d; choix = int(i); }
        }
        if (choix < 0) return;
        Adversaire& a = groupe[size_t(choix)];
        a.elu = false;
        a.vitesse = {};
        passer(a, Adversaire::ENGLUE, 6);
        a.ligote = true;
        if (fils.size() < 8) fils.push_back({main, a.pieds + V3{0, 1.2f, 0}, 0.22f});
    }
}

}  // namespace sm2
