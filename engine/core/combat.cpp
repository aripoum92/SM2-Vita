#include "combat.hpp"
#include "reperes.hpp"
#include <algorithm>

namespace sm2 {

namespace {
float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }
V3 cap_vers(float a) { return {std::sin(a), 0, std::cos(a)}; }
constexpr float RYTHME = 1.15f;            // nos coups vont un peu plus vite que les animations
constexpr float LANCER = 0.7f;              // de la vitesse de la fiche à la nôtre : la pesanteur n'est pas la même
constexpr float CONTACT = 1.2f;            // distance gardée au moment du coup
}  // namespace

const std::vector<std::string>& animations_de_combat() {
    static const std::vector<std::string> L = avec_speciaux({"SM2PHOOKR", "SM2QQCROSS", "SM2QQQRHOOK", "SM2UPPERCUT", "SMAIRATTACK1", "SMAIRATTACK2", "SMAIRATTACK4",
        "SM2DODGEBCKATCK", "SM2DODGELEFTATCK2", "SM2DODGERIGHT2ATCK", "SM2BACKPUNCH", "SM2ATTACKL", "SM2ATTACKR", "SM2HEROATTACK1", "SM2HEROATTACK2",
        "SM2QSQMULEKCK", "SM2AIRHEROATTACK1", "SM2AIRHEROATTACK2", "SM2AIRHEROATTACK3", "SM2AIRHEROATTACK4", "SM2AIRKCK2",
        "SM2DODGELEFT2", "SM2DODGERIGHT2", "SM2DODGEBCK2", "SMIMPACTWEB", "SM2HITHIGH", "SM2HITBK", "SM2HITHIGHHRD", "SM2DEATH"});
    return L;
}

// Ordre des coups : celui des enchaînements de sa fiche. Dégâts en points de vie, et valeurs de secours seulement : la fiche les donne.
std::vector<Combat::Coup> Combat::coups_de_base() {
    std::vector<Coup> l = {{"SM2PHOOKR", 0.17f, 0.87f, 1.9f, 5, false}, {"SM2QQCROSS", 0.07f, 0.67f, 1.9f, 10, false},
            {"SM2QQQRHOOK", 0.20f, 0.83f, 1.9f, 20, true}, {"SM2UPPERCUT", 0.13f, 0.87f, 1.9f, 15, true, 20},
            {"SMAIRATTACK1", 0.17f, 0.67f, 2.3f, 10, false, 0, true}, {"SMAIRATTACK2", 0.17f, 0.67f, 2.3f, 10, false, 0, true}, {"SMAIRATTACK4", 0.17f, 0.67f, 2.3f, 25, true, 0, true}};
    ajouter_speciaux(l);
    return l;
}

std::vector<Combat::Fiche> Combat::fiches_de_base() {
    std::vector<Fiche> f(3);
    f[0].garde = "TG2IDLRLX1"; f[0].marche = "TG2WALK"; f[0].course = "TG2RUN"; f[0].gauche = "TG2JCKYL"; f[0].droite = "TG2JCKYR"; f[0].devant = "TG2JCKYF"; f[0].derriere = "TG2JCKYB";
    f[0].touche[0] = "TG2HITL"; f[0].touche[1] = "TG2HITR"; f[0].touche[2] = "TG2HITF2"; f[0].chute = "TG2DEATH"; f[0].releve = "TG2GETUPB";
    f[0].aveugle = "TG2WEBFACEHITLOOP"; f[0].ligote = "TG2WEBTIED"; f[0].arrache = "TG2WEBBREAKOUT";
    f[0].coups = {{"TG2JABL", 0.53f, 1.03f, 1.8f, 15, false}, {"TG2PUNLTHOOK", 0.5f, 1.13f, 1.8f, 15, false}, {"TG2HRDPUNR", 0.63f, 1.1f, 1.8f, 20, true},
                  {"TG2OVERHEADWPNSWG", 0.7f, 1.47f, 2.2f, 20, false}};
    f[0].desarme = "TG2DISARM"; f[0].vise = "TG2GUNAIM";
    f[1].garde = "TG3IDL"; f[1].marche = "TG3WALK"; f[1].course = "TG3RUN"; f[1].gauche = "TG3STRAFEL"; f[1].droite = "TG3STRAFER"; f[1].devant = "TG3STRAFEF"; f[1].derriere = "TG3STRAFEB";
    f[1].touche[0] = "TG3HITHIGH"; f[1].touche[1] = "TG3HITHIGHWEAK2"; f[1].touche[2] = "TG3HITLOW"; f[1].chute = "TG3DEATH2"; f[1].releve = "TG3GETUPF";
    f[1].aveugle = "TG3WEBFACELOOP"; f[1].ligote = "TG3WEBTIED"; f[1].arrache = "TG3WEBBREAKOUT";
    f[1].coups = {{"TG3JABR", 0.33f, 0.73f, 1.8f, 10, false}, {"TG3HOOKL", 0.43f, 1.0f, 1.8f, 10, false}, {"TG3KICK", 0.6f, 1.33f, 2.0f, 15, true},
                  {"TG3WPNSWGHIGH", 0.4f, 0.87f, 2.2f, 15, false}};
    f[1].desarme = "TG3DISARM"; f[1].vise = "TG3GUNAIM";
    f[2].garde = "TG1IDL"; f[2].marche = "TG1WALK"; f[2].course = "TG1RUN"; f[2].gauche = "TG1JCKYL"; f[2].droite = "TG1JCKYR"; f[2].devant = "TG1JCKYF"; f[2].derriere = "TG1JCKYB";
    f[2].touche[0] = "TG1HITHIGH1"; f[2].touche[1] = "TG1HITHIGH2"; f[2].touche[2] = "TG1HITMID1"; f[2].chute = "TG1DEATH2"; f[2].releve = "TG1GETUB";
    f[2].aveugle = "TG1WEBFACELOOP"; f[2].ligote = "TG1WEBTIED"; f[2].arrache = "TG1WEBBREAKOUT";
    f[2].coups = {{"TG1PUNRHOOK", 0.67f, 1.27f, 1.9f, 20, false}, {"TG1PUNLHOOK", 0.63f, 1.37f, 1.9f, 20, false}, {"TG1PUNRUPPER", 0.77f, 1.37f, 1.9f, 25, true},
                  {"TG1WEPSWGUPPER", 0.65f, 1.37f, 2.2f, 30, false}};
    f[2].desarme = "TG1DISARMED"; f[2].vise = "TG1GUNAIM";
    for (Fiche& x : f) x.lourds = 2, x.armes = 3;
    return f;
}

float Combat::hasard(float a, float b) {
    graine_ ^= graine_ << 13; graine_ ^= graine_ >> 17; graine_ ^= graine_ << 5;
    return a + (b - a) * float(graine_ & 0xFFFF) / 65535.f;
}

bool Tactique::regler(const std::string& nom, float v) {
    const std::pair<const char*, float*> l[] = {{"ENGAGE_MAX", &ensemble}, {"HEAVY_ATTACK_CHANCE", &lourd_chance}, {"HEAVY_ATTACK_RELOAD", &lourd_delai},
        {"HEAVY_ATTACK_RELOAD_VAR", &lourd_ecart}, {"MED_RANGE_ATTACK_CHANCE", &moyen_chance}, {"MED_RANGE_ATTACK_RELOAD", &moyen_delai},
        {"MED_RANGE_ATTACK_RELOAD_VAR", &moyen_ecart}, {"LONG_RANGE_ATTACK_CHANCE", &loin_chance}, {"LONG_RANGE_ATTACK_RELOAD", &loin_delai},
        {"LONG_RANGE_ATTACK_RELOAD_VAR", &loin_ecart}};
    for (const auto& x : l) if (nom == x.first) { *x.second = v; return true; }
    return false;
}

const Tactique& Combat::tactique_de(const Adversaire& a) const {
    static const Tactique DEFAUT;
    auto t = a.groupe.empty() ? tactiques.end() : tactiques.find(a.groupe);
    if (t == tactiques.end()) t = tactiques.find(tactique);
    return t == tactiques.end() ? DEFAUT : t->second;
}

// Un objet en main une fois sur cinq seulement laisse place au poing. Le coup qui renverse a son propre rythme, commun au groupe.
int Combat::choisir_coup(const Adversaire& a) {
    const Fiche& f = fiche(a);
    const int n = int(f.coups.size());
    auto un = [&](int de, int a) { return std::min(a - 1, de + int(hasard(0, float(a - de)))); };
    if (a.baton && f.armes < n && hasard(0, 1) < 0.8f) return un(f.armes, n);
    if (lourd_attente_ <= 0 && f.lourds < f.armes) {
        const Tactique& t = tactique_de(a);
        lourd_attente_ = std::max(0.3f, t.lourd_delai + hasard(-t.lourd_ecart, t.lourd_ecart));
        if (hasard(0, 1) < t.lourd_chance) return un(f.lourds, f.armes);
    }
    return un(0, std::max(1, f.lourds));
}

void Combat::prendre_degats(Coup& c, const FicheCombat& f) {
    const auto x = f.coups.find(c.nom);
    if (x == f.coups.end()) return;
    c.degats = float(x->second.degats);
    c.projette = x->second.renverse();
    c.lance = x->second.lance;
}

// ------------------------------------------------------------------ chargement

bool Combat::preparer(Archive& a, Personnage& heros) {
    heros.prendre_animations(a, "CITY", animations_de_combat());
    // Durée et instant du coup : ceux de l'animation quand elle les donne, sinon les valeurs de secours.
    auto mesurer = [](const Paquet& p, const Personnage& q, Coup& c) {
        const Animation* x = q.animation(c.nom);
        const Ressource* r = p.trouver(c.nom, R_ANIMATION);
        Reperes k;
        if (!x || !r) return;
        c.duree = x->duree;
        if (lire_reperes(p.vue(*r), q.squelette, k)) c.porte = k.premier(0, c.porte);   // canal 0 : « attack »
    };
    {
        if (const auto tenu = a.partage("CITY")) {
            const Paquet& p = *tenu;
            for (Coup& c : coups_) mesurer(p, heros, c);
            regler_speciaux();
            for (const auto& x : {std::pair<const char*, int>{"PISTOL", FicheArme::COUP}, {"MP5", FicheArme::RAFALE}})
                if (const Ressource* e = p.trouver(x.first, R_ENTITE)) { const FicheTir t = lire_tir(p.vue(*e)); if (t.degats) tirs_de[x.second] = t; }
            if (const Ressource* e = p.trouver("SPIDERMAN", R_ENTITE)) {
                const FicheCombat f = lire_combat(p.vue(*e));
                for (Coup& c : coups_) prendre_degats(c, f);
            }
            Reperes k;
            const Ressource* r = p.trouver("SMIMPACTWEB", R_ANIMATION);
            if (const Animation* x = heros.animation("SMIMPACTWEB")) toile_duree_ = x->duree;
            if (r && lire_reperes(p.vue(*r), heros.squelette, k)) toile_part_ = k.premier(1, toile_part_);   // canal 1 : « anim_action »
        }
    }
    // Trois modèles, deux individus de chacun ; l'ordre suit celui des fiches.
    static const char* const MODELES[3][2] = {{"THUG_JACK", "thug_2"}, {"THUG_SLICK", "thug_3"}, {"THUG_DMITRI", "thug_1"}};
    modeles_.clear();
    reserve_.clear();
    for (int g = 0; g < 3; g++) {
        Fiche& f = fiches_[size_t(g)];
        auto q = std::make_unique<Personnage>();
        if (!q->charger(a, MODELES[g][0], MODELES[g][0], MODELES[g][1])) continue;
        std::vector<std::string> noms = {f.garde, f.marche, f.course, f.gauche, f.droite, f.devant, f.derriere, f.touche[0], f.touche[1], f.touche[2],
                                         f.chute, f.releve, f.aveugle, f.ligote, f.arrache, f.desarme, f.vise + "L", f.vise + "R"};
        Paquet p;
        if (a.charger(MODELES[g][0], p)) {
            if (const Ressource* e = p.trouver(MODELES[g][0], R_ENTITE)) {
                voix[MODELES[g][0]] = lire_voix(p.vue(*e));
                for (const auto& x : lire_armes(p.vue(*e))) armes.insert(x);
                const FicheCombat c = lire_combat(p.vue(*e));
                if (c.vie) vies[MODELES[g][0]] = float(c.vie);
                std::vector<Coup> l;
                int rangs[4] = {0, 0, 0, 0}, k = 0;
                for (const char* action : {"PUNCH", "HEAVY_MELEE_ATTACK", "USE_ITM_PIPE_R"}) {        // ses gestes et leurs dégâts
                    const auto x = c.actions.find(action);
                    if (x != c.actions.end()) for (const auto& n : x->second)
                        if (p.trouver(n.first, R_ANIMATION)) l.push_back({n.first, 0.5f, 1.1f, k == 2 ? 2.2f : 1.9f, float(n.second.degats), n.second.renverse()});
                    rangs[++k] = int(l.size());
                }
                if (rangs[1]) { f.coups = l; f.lourds = rangs[1]; f.armes = rangs[2]; }
            }
            for (const Coup& c : f.coups) noms.push_back(c.nom);
            q->prendre_animations(a, MODELES[g][0], noms);
            for (Coup& c : f.coups) mesurer(p, *q, c);
        }
        auto duree = [&](const std::string& n, float& d) { if (const Animation* x = q->animation(n)) d = x->duree; };
        auto vitesse = [&](const std::string& n, float& v) {
            const Animation* x = q->animation(n);
            const int d = q->squelette.trajectoire;
            if (!x || d < 0 || x->images < 2 || x->duree <= 0) return;
            const float *u = x->image(0), *w = x->image(x->images - 1);
            const float l = std::hypot(w[d + 4] - u[d + 4], w[d + 6] - u[d + 6]) / x->duree;
            if (l > 0.3f) v = l;
        };
        for (int k = 0; k < 3; k++) duree(f.touche[k], f.d_touche[k]);
        duree(f.chute, f.d_chute); duree(f.releve, f.d_releve); duree(f.arrache, f.d_arrache);
        vitesse(f.marche, f.v_marche); vitesse(f.course, f.v_course); vitesse(f.gauche, f.v_pas);
        for (int v = 0; v < 2; v++) reserve_.push_back({q.get(), q->nouveau_corps(0, v), g, nullptr});
        modeles_.push_back(std::move(q));
    }
    return !reserve_.empty();
}

// ------------------------------------------------------------------ groupe

int Combat::placer_groupe(V3 centre, int nombre, const Terrain& t) {
    groupe.clear();
    fils.clear();
    const int depart = int(hasard(0, 5.99f)), n = std::min(nombre, RESERVE);
    for (int k = 0; k < n; k++) {
        for (int essai = 0; essai < 12; essai++) {
            const float angle = float(k) / float(n) * 6.2832f + float(essai) * 0.7f;
            const V3 p = centre + cap_vers(angle) * (essai < 6 ? 2.2f : 1.3f);
            Impact i;
            V3 c = p + V3{0, 0.75f, 0}, x;
            if (!t.sol(p + V3{0, 1.2f, 0}, 2.5f, i) || i.normale.y < 0.7f || t.collision.repousser(c, 0.45f, x)) continue;
            bool pris = false;
            for (const Adversaire& b : groupe) pris |= norme(b.pieds - i.point) < 1;
            if (pris) continue;
            Adversaire a;
            if (!reserve_.empty()) {
                // La réserve range deux individus par modèle : on passe d'un modèle à l'autre.
                const int m = std::min(RESERVE, int(reserve_.size())), r = (k * 2 + depart) % m;
                a.corps = m == RESERVE ? (r + k / 3) % m : k % m;
                for (int e = 0; e < m; e++) {
                    bool libre = true;
                    for (const Adversaire& b : groupe) libre &= b.corps != a.corps;
                    if (libre) break;
                    a.corps = (a.corps + 1) % m;
                }
                a.genre = reserve_[size_t(a.corps)].genre;
                a.anim.preparer(*reserve_[size_t(a.corps)].p);
            } else a.genre = k % 3;
            a.pieds = a.sur = i.point;
            a.avant = cap_vers(angle + 3.1416f);
            a.place = angle;
            a.attente = hasard(0.6f, 1.6f) + 0.5f * float(k);
            a.depuis = hasard(0, 1);
            groupe.push_back(std::move(a));
            break;
        }
    }
    return int(groupe.size());
}

void Combat::faire_place() {
    while (groupe.size() >= size_t(MONTRES) - 6) {
        const auto i = std::find_if(groupe.begin(), groupe.end(), [](const Adversaire& a) { return a.etat == Adversaire::HORS_COMBAT && (a.mene || a.depuis > 1.5f); });
        if (i == groupe.end()) return;
        groupe.erase(i);
    }
}

// Des places du jeu tombent au ras d'une façade, parfois 3 cm derrière : le malfrat y resterait enfermé dans l'immeuble. On l'écarte des murs,
// du côté où le ciel est ouvert s'il n'y en a qu'un.
static V3 hors_du_mur(V3 p, const Terrain& t) {
    constexpr float RAYON = 0.5f;
    auto couvert = [&](V3 q) { Impact i; return t.collision.rayon(q + V3{0, 1.6f, 0}, {0, 1, 0}, 150, i); };
    for (int tour = 0; tour < 2; tour++)
        for (int k = 0; k < 8; k++) {
            const float g = float(k) * 0.7853982f;
            const V3 d{std::sin(g), 0, std::cos(g)};
            Impact i;
            if (!t.collision.rayon(p + V3{0, 1, 0}, d, RAYON, i) || std::fabs(i.normale.y) > 0.5f) continue;
            const V3 n = unite(V3{i.normale.x, 0, i.normale.z}), ici = p + n * (RAYON - norme(i.point - p - V3{0, 1, 0}) * std::fabs(scal(n, d)) + 0.02f);      // la normale regarde vers nous
            const V3 dela = i.point - V3{0, 1, 0} - n * (RAYON + 0.02f);
            Impact s;
            const bool sortir = couvert(p) && !couvert(dela) && t.sol(dela + V3{0, 1, 0}, 2.5f, s);
            const V3 q = sortir ? s.point : ici;
            if (t.sol(q + V3{0, 1, 0}, 2.5f, s)) p = s.point;
        }
    return p;
}

bool Combat::engager(uint32_t id, const std::string& modele, V3 ou, const Terrain& t) {
    Impact i;
    if (trouver(id)) return false;
    faire_place();
    if (complet() || trouver(id) || !t.sol(ou + V3{0, 1.5f, 0}, 9, i)) return false;       // sur les toits, les lieux du jeu flottent de 3 à 5 m
    Adversaire a;
    a.id = id;
    // Trois modèles tiennent en mémoire ; les autres noms prennent le plus proche en rang.
    const int voulu = modele == "THUG_JACK" ? 0 : modele == "THUG_SLICK" ? 1 : modele == "THUG_DMITRI" ? 2 : int(modele.size() + groupe.size()) % 3;
    auto prise = [&](int c) { return std::any_of(groupe.begin(), groupe.end(), [&](const Adversaire& b) { return b.corps == c; }); };
    const auto habit = tenues_.find(modele);
    if (habit != tenues_.end()) {
        for (int c = RESERVE; c < int(reserve_.size()) && a.corps < 0; c++) if (reserve_[size_t(c)].p == habit->second.first.get() && !prise(c)) a.corps = c;
        if (a.corps < 0 && reserve_.size() >= size_t(RESERVE)) { reserve_.push_back({habit->second.first.get(), habit->second.first->nouveau_corps(0, int(id % 7)), habit->second.second, habit->second.first}); a.corps = int(reserve_.size()) - 1; }
    }
    for (int tour = 0; tour < 2 && a.corps < 0; tour++)
        for (int c = 0; c < int(reserve_.size()) && a.corps < 0; c++) {
            const bool pris = std::any_of(groupe.begin(), groupe.end(), [&](const Adversaire& b) { return b.corps == c; });
            if (!pris && (tour || reserve_[size_t(c)].genre == voulu)) a.corps = c;
        }
    if (a.corps >= 0) { a.genre = reserve_[size_t(a.corps)].genre; a.anim.preparer(*reserve_[size_t(a.corps)].p); }
    else a.genre = voulu;
    a.pieds = a.sur = hors_du_mur(i.point, t);
    a.avant = cap_vers(hasard(0, 6.28f));
    a.cote = int(groupe.size());
    a.place = float(groupe.size()) * 1.05f;
    a.attente = hasard(0.5f, 2);
    groupe.push_back(a);
    return true;
}

Adversaire& Combat::mener(uint32_t id) {
    if (Adversaire* a = trouver(id)) return *a;
    faire_place();
    Adversaire a;
    a.id = id;
    a.mene = true;
    groupe.push_back(a);
    return groupe.back();
}

Adversaire* Combat::trouver(uint32_t id) {
    for (Adversaire& a : groupe) if (id && a.id == id) return &a;
    return nullptr;
}

void Combat::tenue(const std::string& modele, std::shared_ptr<const Personnage> p) {
    if (!p || tenues_.count(modele)) return;
    for (size_t g = 0; g < modeles_.size(); g++) {
        if (modeles_[g]->squelette.nom != p->squelette.nom) continue;
        auto q = std::make_shared<Personnage>(*p);
        q->apprendre(modeles_[g]->toutes());
        tenues_[modele] = {q, reserve_[std::min(reserve_.size() - 1, g * 2)].genre};
        return;
    }
}

void Combat::apprendre(const std::map<std::string, std::map<std::string, Animation>>& l) {
    for (auto& m : modeles_) { auto i = l.find(m->squelette.nom); if (i != l.end()) m->apprendre(i->second); }
}

V3 Combat::os(const Adversaire& a, const std::string& nom) const {
    std::string n = nom;
    for (char& c : n) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    const Corps* c = corps(a);
    const int i = c ? personnage(a)->squelette.trouver(n) : -1;
    if (i < 0 || size_t(i) >= c->os.size()) return a.pieds + V3{0, 1.2f, 0};
    const M4& m = c->os[size_t(i)];
    return a.repere.point({m.m[3][0], m.m[3][1], m.m[3][2]});
}

void Combat::retirer(uint32_t id) { groupe.erase(std::remove_if(groupe.begin(), groupe.end(), [&](const Adversaire& a) { return id && a.id == id; }), groupe.end()); }

void Combat::oublier() {
    groupe.clear();
    if (reserve_.size() > size_t(RESERVE)) reserve_.resize(RESERVE);
    tenues_.clear();
    fils.clear();
    attend = 3;
    fete = 0;
    sante = SANTE;
    geste_ = RIEN;
    prise_ = attendu_ = -1;
    protege_ = 0;
    repli_connu_ = false;
}

int Combat::restants() const {
    int n = 0;
    for (const Adversaire& a : groupe) n += a.etat != Adversaire::HORS_COMBAT && !a.gele;
    return n;
}

int Combat::frappeurs() const {
    int n = 0;
    for (const Adversaire& a : groupe) n += a.elu || a.etat == Adversaire::VISE;
    return n;
}

V3 Combat::centre() const {
    V3 c;
    for (const Adversaire& a : groupe) c = c + a.pieds;
    return groupe.empty() ? c : c * (1 / float(groupe.size()));
}

// Cherche une place dégagée au niveau de la rue ; un seul essai par image, pour ne jamais coûter cher.
void Combat::rencontrer(const Joueur& j, const Terrain& t, float dt) {
    fete = std::max(0.f, fete - dt);
    if (scripte) return;
    if (!groupe.empty()) {
        const float d = norme(a_plat(centre() - j.pieds));
        if (!restants() ? (d > 60 || attend < PAUSE - 20) : d > 260) {
            if (restants()) attend = 2;
            groupe.clear();
            fils.clear();
        }
        if (!restants()) attend = std::max(0.f, attend - dt);
        return;
    }
    attend = std::max(0.f, attend - dt);
    if (attend > 0 || !rencontres || geste_ == CHUTE) return;
    if (!lieux.empty()) {
        // Un des emplacements du jeu, ni sous les yeux du joueur, ni trop loin.
        attend = 0.25f;                                  // si celui-ci ne convient pas, un autre dans un instant
        const Lieu& l = lieux[size_t(hasard(0, float(lieux.size()) - 0.01f))];
        const float loin = norme(a_plat(l.ou - j.pieds));
        Impact s;
        if (loin < 60 || loin > 170 || !t.sol(l.ou + V3{0, 1.5f, 0}, 4, s) || s.normale.y < 0.8f) return;
        if (placer_groupe(s.point, 3 + int(hasard(0, 2.99f)), t) < 3) groupe.clear();
        else sorte = l.sorte;
        return;
    }
    const float a = hasard(0, 6.2832f), d = hasard(LOIN - 20, LOIN + 20);
    const V3 p = j.pieds + cap_vers(a) * d;
    Impact i;
    if (!t.collision.rayon({p.x, 500, p.z}, {0, -1, 0}, 510, i)) return;
    if (i.normale.y < 0.9f || i.point.y > 3 || i.point.y < -0.3f || t.dans_un_immeuble(i.point + V3{0, 1, 0})) return;
    for (int k = 0; k < 8; k++) {
        const V3 u = cap_vers(float(k) * 0.7854f);
        Impact b;
        if (t.collision.rayon(i.point + V3{0, 1, 0}, u, 3.5f, b)) return;
        if (!t.sol(i.point + u * 3 + V3{0, 1.2f, 0}, 1.7f, b) || b.normale.y < 0.8f) return;
    }
    sorte = -1;
    if (placer_groupe(i.point, 3 + int(hasard(0, 2.99f)), t) < 3) groupe.clear();
}

// ------------------------------------------------------------------ le joueur

int Combat::viser(const Joueur& j, V3 sens, float portee, float ouverture, bool vol, float hauteur) const {
    int choix = -1;
    float mieux = 1e9f;
    for (size_t k = 0; k < groupe.size(); k++) {
        const Adversaire& a = groupe[k];
        if (a.gele || (!a.debout() && !(vol && a.etat == Adversaire::PROJETE))) continue;
        const V3 e = a.pieds - j.pieds;
        const float d = norme(a_plat(e));
        if (d > portee || std::fabs(e.y) > (vol ? hauteur : 1.6f)) continue;
        const float c = d > 0.1f ? scal(a_plat(e) * (1 / d), sens) : 1;
        if (c < ouverture) continue;
        const float s = d * (1.8f - c) + (a.ligote ? 3.f : 0.f);
        if (s < mieux) mieux = s, choix = int(k);
    }
    return choix;
}

void Combat::frapper(Joueur& j, V3 voulu, float force) {
    const bool vol = j.etat == Joueur::AIR;
    const V3 sens = force > 0.3f ? unite(voulu) : unite(a_plat(j.avant));
    // Visée douce : dans la direction du manche, ou n'importe où tout près si le manche est au repos.
    cible_ = viser(j, sens, vol ? 6.f : 4.6f, force > 0.3f ? 0.25f : 0.5f, vol);
    if (cible_ < 0 && force <= 0.3f) cible_ = viser(j, sens, 3, -1.1f, vol);
    V3 cap = sens;
    float d = CONTACT + 0.5f;
    if (cible_ >= 0) {
        const V3 e = a_plat(groupe[size_t(cible_)].pieds - j.pieds);
        d = norme(e);
        if (d > 0.1f) cap = e * (1 / d);
    }
    if (vol) {
        static const int EN_L_AIR[4] = {4, 5, 7, 6};   // le troisième et le quatrième s'achètent
        const int rang = suite_air_++ % std::max(2, std::min(4, atouts_.coups_en_l_air));
        const bool plonge = cible_ >= 0 && groupe[size_t(cible_)].etat != Adversaire::PROJETE && groupe[size_t(cible_)].pieds.y < j.pieds.y - 0.6f;
        coup_ = reflexes ? suite(HEROIQUE_AIR + rang) : plonge && !rang ? suite(PIED_AIR) : EN_L_AIR[rang];        // d'un saut sur quelqu'un au sol : le coup de pied
        const Coup& c = coups_[size_t(coup_)];
        Joueur::Geste g;
        g.nom = c.nom; g.duree = c.duree; g.rythme = 1;
        j.agir(g, cap);
        if (cible_ >= 0) {                 // on glisse vers la cible au lieu de tomber
            const V3 e = groupe[size_t(cible_)].pieds + V3{0, 0.4f, 0} - j.pieds;
            const V3 v = a_plat(e) * (std::max(0.f, d - CONTACT) / std::max(d, 0.1f) / std::max(0.1f, c.porte));
            j.vitesse = norme(v) > 14 ? unite(v) * 14 : v;
            j.vitesse.y = borner(e.y / std::max(0.1f, c.porte), -12, 3);
        } else j.vitesse.y = std::max(j.vitesse.y, -2.f);
        geste_ = COUP_AIR;
    } else {
        const bool enchaine = depuis_coup_ < 0.7f;
        if (geste_ == ESQUIVE && esquive_reussie_ >= 0) { coup_ = suite(RIPOSTE + esquive_reussie_); suite_ = 0; }      // la riposte, du côté où il a esquivé
        else if (!enchaine && elance_ && cible_ >= 0) { coup_ = 3; suite_ = 1; }                                        // lancé en pleine course : l'uppercut
        else {
            const int rang = enchaine ? suite_ : 0;
            const V3 av = unite(a_plat(j.avant)), dr{av.z, 0, -av.x};
            const float devant = scal(cap, av), droite = scal(cap, dr);
            // Le premier coup part du côté où se tient l'autre. Sous réflexes, un enchaînement plus fort.
            coup_ = reflexes ? suite(HEROIQUE + rang) : rang || devant > 0.6f ? rang : suite(DE_COTE + (devant < -0.6f ? 0 : droite < 0 ? 1 : 2));
            suite_ = (rang + 1) % 3;
        }
        esquive_reussie_ = -1;
        const Coup& c = coups_[size_t(coup_)];
        const float quand = c.porte / RYTHME;
        Joueur::Geste g;
        g.nom = c.nom; g.duree = c.duree / RYTHME; g.rythme = RYTHME;
        g.libre = quand + 0.03f; g.elan_fin = quand;
        g.elan = cap * std::min(14.f, borner(d - CONTACT, 0, 3.4f) / quand);
        j.agir(g, cap);
        geste_ = COUP;
    }
    sens_ = cap;
    t_geste_ = 0;
    porte_ = encore_ = false;
    coups_partis++;
}

void Combat::toucher(Adversaire& a, float degats, V3 sens, bool projette) {
    if (a.etat == Adversaire::HORS_COMBAT) return;
    etoile(a.pieds + V3{0, 1.25f, 0} - a_plat(sens) * 0.3f, projette ? 1.5f : 0.95f, projette || a.sante * a.vie <= degats * 100);
    if (a.mene) { louer(120 + 40 * float(suite_)); a.recu += degats; a.recu_sens = sens; a.recu_fort = a.recu_fort || projette; coups_portes++; calme_ = 0; return; }
    const float perte = degats * 100 / std::max(1.f, a.vie);
    a.sante = std::max(0.f, a.sante - perte);
    a.elu = false;
    coups_portes++;
    louer(100 + 40 * float(suite_) + (a.sante <= perte ? 200.f : 0.f));
    calme_ = 0;
    if (a.ligote && a.sante > 0) return;   // il reste pris dans la toile
    a.ligote = false;
    a.avant = unite(a_plat(sens) * -1.f);
    if (projette || a.sante <= 0 || a.etat == Adversaire::PROJETE) {
        a.vitesse = a_plat(sens) * 5.5f + V3{0, 5.5f, 0};
        passer(a, Adversaire::PROJETE, 0);
    } else {
        a.cote = (a.cote + 1) % 3;
        a.vitesse = a_plat(sens) * 2.4f;
        passer(a, Adversaire::TOUCHE, fiche(a).d_touche[a.cote]);
    }
}

void Combat::porter(Joueur& j) {
    coups_lances++;
    if (coup_ >= 8 && coup_ < suite(0)) { porter_special(j); return; }
    const Coup& c = coups_[size_t(coup_)];
    const bool vol = c.air;
    for (size_t k = 0; k < groupe.size(); k++) {
        Adversaire& a = groupe[k];
        if (a.gele || (!a.debout() && !(vol && a.etat == Adversaire::PROJETE))) continue;
        const V3 e = a.pieds - j.pieds;
        const float d = norme(a_plat(e));
        if (d > c.portee || std::fabs(e.y) > (vol ? 2.2f : 1.4f)) continue;
        const V3 u = d > 0.1f ? a_plat(e) * (1 / d) : sens_;
        if (d > 0.5f && scal(u, sens_) < (int(k) == cible_ ? 0.2f : 0.65f)) continue;
        toucher(a, c.degats * atouts_.force, u, c.projette);
        if (c.lance > 5 && a.etat == Adversaire::PROJETE) a.vitesse = u * 1.5f + V3{0, std::min(14.f, c.lance * LANCER), 0};      // envoyé en l'air, à suivre d'un saut
    }
}

V3 Combat::main(const Joueur& j) const {
    const V3 m = j.centre() + V3{0, 0.4f, 0} + a_plat(j.avant) * 0.6f;
    return norme(main_tire - m) < 2 ? main_tire : m;
}

// Triangle. Un appui bref aveugle ; un second, ou le bouton gardé, ficelle. Avec L, la boule de toile ficelle d'un coup, sans fil.
void Combat::coller(Joueur& j, const Terrain& t) {
    const V3 main = this->main(j);
    V3 bout = main + sens_ * 18;
    const int k = viser(j, sens_, 22, 0.55f, true);
    bool pris = false;
    if (k >= 0) {
        Adversaire& a = groupe[size_t(k)];
        const V3 vise = a.pieds + V3{0, 1.3f, 0}, e = vise - main;
        Impact i;
        if (!t.collision.rayon(main, e, std::max(0.1f, norme(e) - 0.3f), i)) {
            bout = vise;
            calme_ = 0;
            a.elu = false;
            if (a.mene) {
                a.recu_toile = true;
                if (a.prenable && !boule_) { passer(a, Adversaire::ENGLUE, 6); tenue_ = k; tenue_depuis_ = 0; neutre_ = false; pris = true; }
            }
            else if ((a.feu || a.baton) && !boule_ && a.etat != Adversaire::PROJETE && a.etat != Adversaire::HORS_COMBAT) {       // d'abord son arme : le fil la lui arrache
                a.desarme = true;
                a.feu = 0; a.baton = false;
                a.cote = 3;
                a.vitesse = {};
                passer(a, Adversaire::TOUCHE, 0.6f);
                louer(200);
            }
            else if (a.etat != Adversaire::PROJETE) {
                const bool deux = a.etat == Adversaire::ENGLUE, fin = deux && a.sante <= 35;
                a.ligote = a.ligote || deux || boule_;
                a.vitesse = {};
                if (fin) passer(a, Adversaire::HORS_COMBAT, 0);
                else passer(a, Adversaire::ENGLUE, a.ligote ? 6.f : 2.4f);
                if (a.ligote) ficeler_voisins(size_t(k), main);
                if (!fin && !boule_) { tenue_ = k; tenue_depuis_ = 0; neutre_ = false; pris = true; }
            }
        } else bout = i.point;
    } else {
        Impact i;
        if (t.collision.rayon(main, sens_, 18, i)) bout = i.point;
    }
    if (!pris && !boule_ && fils.size() < 8) fils.push_back({main, bout, 0.3f});
}

// Le bras se baisse ; le fil tombe.
void Combat::lacher(Joueur& j) {
    if (tient_ && j.etat == Joueur::COMBAT) {
        Joueur::Geste g;
        g.nom = "SM2WEBSHOTRBCK"; g.duree = 0.3f; g.libre = 0.05f; g.rythme = 1.3f;
        j.agir(g, j.avant);
        t_geste_ = toile_duree_ / 1.3f - 0.25f;
    }
    tenue_ = -1;
    tient_ = false;
}

// « Maintiens Triangle enfoncé, puis oriente le manche » : celui qu'on tient s'envole de ce côté. Force et dégâts à nous.
void Combat::lancer(Joueur& j, int k, V3 vers) {
    Adversaire& a = groupe[size_t(k)];
    const V3 e = unite(a_plat(a.pieds - j.pieds)), droite{e.z, 0, -e.x};
    Joueur::Geste g;
    g.nom = scal(vers, e) < -0.5f ? "SM2WEBYANKB" : scal(vers, e) > 0.7f ? "SM2WEBYANKU" : scal(vers, droite) < 0 ? "SM2WEBYANKL" : "SM2WEBYANKR";
    g.duree = 0.7f; g.libre = 0.45f;
    j.agir(g, e);
    geste_ = TOILE; t_geste_ = 0; porte_ = true; encore_ = false; repos_toile_ = 0.5f;
    a.sante = std::max(5.f, a.sante - 1000 / std::max(1.f, a.vie));        // dix points de vie : à nous
    a.ligote = false;
    const float ecart = norme(a_plat(a.pieds - j.pieds));
    if (scal(vers, e) < -0.5f) a.vitesse = e * (-std::max(0.f, ecart - 1.3f) / 0.75f) + V3{0, 7.5f, 0};      // il atterrit pile aux pieds du héros
    else if (scal(vers, e) > 0.7f) a.vitesse = e * -1.2f + V3{0, 11.5f, 0};                                  // tiré vers le haut : en l'air, à portée des coups
    else a.vitesse = vers * 13 + V3{0, 6.5f, 0};
    tiree_ = k; tiree_reste_ = 0.6f;
    tient_ = false;
    a.avant = vers * -1.f;
    calme_ = 0;
    tenue_ = -1;
    passer(a, Adversaire::PROJETE, 0);
}

void Combat::encaisser(Joueur& j, float degats, V3 sens) {
    if (protege_ > 0 || geste_ == CHUTE) return;
    sante = std::max(0.f, sante - degats * 100 / VIE_HEROS);
    coups_recus++;
    calme_ = 0;
    protege_ = 0.7f;
    const bool dos = scal(sens, a_plat(j.avant)) > 0.3f, fort = degats >= 20;
    Joueur::Geste g;
    t_geste_ = 0;
    porte_ = true;
    encore_ = false;
    sens_ = sens;
    if (sante <= 0) {
        g.nom = "SM2DEATH"; g.duree = g.libre = 9; g.rythme = 1.5f;
        geste_ = CHUTE;
        defaites++;
        for (Adversaire& a : groupe) a.elu = false;
    } else {
        g.nom = dos ? "SM2HITBK" : fort ? "SM2HITHIGHHRD" : "SM2HITHIGH";
        g.duree = 0.5f; g.libre = 0.25f;
        g.elan = sens * (fort ? 2.6f : 1.6f); g.elan_fin = 0.25f;
        geste_ = ENCAISSE;
    }
    if (j.etat == Joueur::SOL || j.etat == Joueur::COMBAT || j.etat == Joueur::AIR) j.agir(g, dos ? sens : sens * -1.f);
}

void Combat::repartir(Joueur& j) {
    const int n = j.repeches + 1;
    const V3 a = a_plat(centre() - repli_);
    j.placer(repli_ + V3{0, 0.1f, 0}, norme(a) > 0.1f ? std::atan2(a.x, a.z) : 0);
    j.repeches = n;                        // la caméra se replace comme après une chute dans l'eau
    sante = SANTE;
    geste_ = RIEN;
    protege_ = 1.5f;
    for (Adversaire& a : groupe)
        if (a.mene) continue;
        else if (a.etat == Adversaire::APPROCHE || a.etat == Adversaire::FRAPPE) passer(a, Adversaire::GUETTE, 0);
}

void Combat::commander(Joueur& j, const Manette& m, const Terrain& t, float cap) {
    const bool frappe = m.frappe && !frappe_avant_, esquive = m.esquive && !esquive_avant_ && !j.contre_mur, rond = m.lacher && !rond_avant_;
    frappe_avant_ = m.frappe; esquive_avant_ = m.esquive; rond_avant_ = m.lacher;
    const V3 voulu = cap_vers(cap) * m.y + V3{std::cos(cap), 0, -std::sin(cap)} * m.x;
    const float force = std::min(1.f, norme(voulu));

    // Le geste est fini, ou le joueur en est sorti (saut, toile, atterrissage).
    const bool au_sol = j.etat == Joueur::COMBAT, libre = j.etat == Joueur::SOL || j.etat == Joueur::AIR;
    if (geste_ == COUP_AIR ? j.etat != Joueur::AIR || t_geste_ > coups_[size_t(coup_)].duree
        : geste_ == TOILE  ? !(au_sol || j.etat == Joueur::AIR) || (!tient_ && t_geste_ > toile_duree_ / 1.3f)
                           : geste_ != RIEN && geste_ != CHUTE && !au_sol) {
        if (geste_ == COUP) depuis_coup_ = 0;
        geste_ = RIEN;
    }
    if (!au_sol) tient_ = false;
    if (geste_ == CHUTE || geste_ == ENCAISSE) { tenue_ = -1; tient_ = false; if (geste_ == CHUTE) return; }
    if (tenue_ >= 0) {
        Adversaire* a = size_t(tenue_) < groupe.size() ? &groupe[size_t(tenue_)] : nullptr;
        if (!m.lacher || !a || a->etat != Adversaire::ENGLUE || norme(a->pieds - j.pieds) > 26) lacher(j);
        else {
            a->duree = std::max(a->duree, a->depuis + 0.5f);
            if (!a->ligote && tenue_depuis_ > 0.3f) { a->ligote = true; passer(*a, Adversaire::ENGLUE, 6); ficeler_voisins(size_t(tenue_), main(j)); }
            if (au_sol && !tient_ && geste_ == TOILE && t_geste_ > 0.42f) {           // il garde le bras tendu tant que le bouton est tenu
                Joueur::Geste g;
                g.nom = "SM2WEBSHOTRLOOP"; g.duree = 30; g.boucle = true;
                j.agir(g, a->pieds - j.pieds);
                tient_ = true;
            }
            if (au_sol && tient_) j.avant = unite(a_plat(a->pieds - j.pieds) + j.avant * 0.01f);
            if (force < 0.3f) neutre_ = true;
            if (force > 0.6f && tenue_depuis_ > 0.12f && (neutre_ || scal(unite(voulu), sens_) < 0.5f)) { lancer(j, tenue_, unite(voulu)); return; }
        }
    }
    if (special(j, m, frappe, rond, esquive, voulu, force)) return;

    if (esquive && j.etat != Joueur::AIR && (libre || (au_sol && geste_ != ENCAISSE)) && repos_esquive_ <= 0) {
        const V3 av = unite(a_plat(j.avant)), dr{av.z, 0, -av.x};
        const V3 d = force > 0.3f ? unite(voulu) : av * -1.f;
        const float devant = scal(d, av), droite = scal(d, dr);
        Joueur::Geste g;
        g.nom = devant < -0.6f ? "SM2DODGEBCK2" : droite < 0 ? "SM2DODGELEFT2" : "SM2DODGERIGHT2";
        esquive_cote_ = devant < -0.6f ? 0 : droite < 0 ? 1 : 2;
        esquive_reussie_ = -1;
        g.duree = 0.52f; g.libre = 0.34f; g.rythme = 1.4f; g.elan_fin = 0.36f;
        g.elan = d * 7.5f;
        j.agir(g, av);
        geste_ = ESQUIVE;
        t_geste_ = 0;
        porte_ = true;
        encore_ = false;
        protege_ = std::max(protege_, 0.42f);
        repos_esquive_ = 0.62f;
        depuis_coup_ = 9;
        return;
    }
    if (rond && repos_toile_ <= 0 && (libre || (au_sol && (geste_ == COUP || geste_ == ESQUIVE) && porte_))) {
        sens_ = force > 0.3f ? unite(voulu) : unite(a_plat(j.avant));
        int k = force <= 0.3f ? viser(j, sens_, 5, -0.3f, true) : -1;          // sans direction : d'abord celui qui est tout près
        if (k < 0) k = viser(j, sens_, 22, 0.55f, true);
        if (k < 0 && force <= 0.3f) k = viser(j, sens_, 8, -1.1f, true);
        if (k >= 0) sens_ = unite(a_plat(groupe[size_t(k)].pieds - j.pieds));
        Joueur::Geste g;
        boule_ = m.course && atouts_.coups;
        g.nom = boule_ || j.etat == Joueur::AIR ? "SMIMPACTWEB" : "SM2WEBSHOTROUT"; g.rythme = 1.3f; g.duree = toile_duree_ / 1.3f; g.libre = toile_part_ / 1.3f + 0.05f;
        j.agir(g, sens_);
        geste_ = TOILE;
        t_geste_ = 0;
        porte_ = encore_ = false;
        repos_toile_ = 0.55f;
        return;
    }
    if (frappe) {
        if (libre) frapper(j, voulu, force);
        else if (geste_ == COUP) encore_ = true;                         // la suite partira après le coup porté
        else if (au_sol && geste_ == ESQUIVE && t_geste_ > (esquive_reussie_ >= 0 ? 0.12f : 0.3f)) frapper(j, voulu, force);
    } else if (encore_ && geste_ == COUP && porte_ && t_geste_ > coups_[size_t(coup_)].porte / RYTHME + 0.14f) {
        depuis_coup_ = 0;
        frapper(j, voulu, force);
    }

    if (geste_ == COUP && !porte_ && t_geste_ >= coups_[size_t(coup_)].porte / RYTHME) { porte_ = true; porter(j); }
    if (geste_ == COUP_AIR && !porte_ && t_geste_ >= coups_[size_t(coup_)].porte) { porte_ = true; porter(j); }
    if (geste_ == TOILE && !porte_ && t_geste_ >= (boule_ ? toile_part_ / 1.3f : 0.16f)) { porte_ = true; coller(j, t); }
}

// ------------------------------------------------------------------ adversaires

void Combat::passer(Adversaire& a, Adversaire::Etat e, float duree) {
    a.etat = e;
    a.depuis = 0;
    a.duree = duree;
    a.entre = true;
    a.porte = false;
    if (e != Adversaire::APPROCHE && e != Adversaire::FRAPPE) a.elu = false;
    if (e != Adversaire::ENGLUE && e != Adversaire::HORS_COMBAT) a.ligote = false;
}

// Un pas au sol. Il n'entre pas dans un mur, ne descend pas plus d'une marche et ne va pas où le sol manque.
bool Combat::marcher(Adversaire& a, V3 v, const Terrain& t, float dt) {
    v.y = 0;
    a.vitesse = v;
    if (norme(v) < 0.02f) return true;
    V3 p = a.pieds + v * dt;
    for (const Collision* c : {&t.mobilier, &t.collision}) {
        V3 b = p + V3{0, 0.75f, 0}, n;
        if (c->repousser(b, 0.36f, n)) { p.x = b.x; p.z = b.z; }
    }
    Impact i;
    // Un mur fin entre l'ancienne place et la nouvelle : on ne bouge pas.
    const V3 e = a_plat(p - a.pieds);
    const float l = norme(e);
    if (l > 0.001f && t.collision.rayon(a.pieds + V3{0, 0.75f, 0}, e, l + 0.1f, i) && std::fabs(i.normale.y) < 0.5f) return false;
    if (!t.sol(p + V3{0, 1, 0}, 1.7f, i) || i.normale.y < 0.6f) return false;
    p.y = i.point.y > a.pieds.y ? i.point.y : std::max(i.point.y, a.pieds.y - 6 * dt);
    a.pieds = p;
    a.sur = i.point;
    return true;
}

void Combat::voler(Adversaire& a, const Terrain& t, float dt) {
    const int pas = std::max(1, std::min(8, int(std::ceil(norme(a.vitesse) * dt / 0.25f))));
    const float h = dt / float(pas);
    for (int k = 0; k < pas; k++) {
        a.vitesse.y -= 20 * h;
        V3 p = a.pieds + a.vitesse * h, b = p + V3{0, 0.75f, 0}, n;
        if (t.collision.repousser(b, 0.36f, n) && std::fabs(n.y) < 0.6f) {
            p.x = b.x; p.z = b.z;
            const float vn = scal(a.vitesse, n);
            if (vn < 0) a.vitesse = a.vitesse - n * vn;
        }
        Impact i;
        if (a.vitesse.y <= 0 && t.sol(p + V3{0, 1, 0}, 1.02f, i) && i.normale.y > 0.5f) {
            a.pieds = a.sur = i.point;
            a.vitesse = {};
            // La fin de l'animation de chute l'amène couché ; ensuite il attend, ou ne se relève plus.
            passer(a, a.sante > 0 ? Adversaire::A_TERRE : Adversaire::HORS_COMBAT, 1.3f);
            return;
        }
        a.pieds = p;
    }
    if (a.depuis > 4 || a.pieds.y < a.sur.y - (scripte ? 14 : 4)) {     // eau, trou, quartier retiré : retour au dernier sol
        a.pieds = a.sur;
        a.vitesse = {};
        passer(a, a.sante > 0 ? Adversaire::A_TERRE : Adversaire::HORS_COMBAT, 1.3f);
    }
}

void Combat::decaler(Adversaire& a) {
    if (!a.cale) return;
    a.cale = false;
    const Corps* c = corps(a);
    const int b = c ? personnage(a)->squelette.trouver("bip01 pelvis") : -1;
    if (b < 0 || size_t(b) >= c->os.size()) return;
    const V3 o{c->os[size_t(b)].m[3][0], 0, c->os[size_t(b)].m[3][2]}, d{a.avant.z, 0, -a.avant.x};
    if (norme(o) > 4) return;
    a.pieds = a.pieds + d * o.x + a.avant * o.z;
    if (o.z > 0.8f) a.avant = a.avant * -1.f;
}

// Debout, sous les ordres d'un script.
void Combat::obeir(Adversaire& a, const Joueur& j, const Terrain& t, float dt) {
    const Fiche& f = fiche(a);
    a.elu = false;
    const float au_piquet = a.erre ? norme(a_plat(a.pieds - a.piquet)) : 0;
    if (a.erre) {                          // entré par un coin que des cloisons ferment : hors de vue, on l'amène au bord de son enclos
        a.dehors = au_piquet > a.laisse * 1.25f ? a.dehors + dt : 0;
        if (a.dehors > 5 && norme(a.pieds - j.pieds) > 14) {
            const V3 d = unite(a_plat(a.pieds - a.piquet));
            for (int k = 0; k < 9 && a.dehors > 0; k++) {                   // là où il y a un plancher : l'enclos peut avoir des fosses
                const float b = float((k + 1) / 2) * (k & 1 ? 0.35f : -0.35f), c = std::cos(b), s = std::sin(b);
                Impact i;
                if (t.sol(a.piquet + V3{d.x * c + d.z * s, 0, d.z * c - d.x * s} * (a.laisse * 0.85f) + V3{0, 3, 0}, 7, i)) { a.pieds = a.sur = i.point; a.vitesse = {}; a.dehors = 0; }
            }
        }
    }
    if (a.fuit || a.erre) {                // vers le côté le plus dégagé qui éloigne du joueur, revu deux fois par seconde
        a.attente -= dt;
        const V3 e = a_plat(a.pieds - j.pieds);
        const V3 loin = a.erre && au_piquet > a.laisse * 0.8f ? unite(a_plat(a.piquet - a.pieds)) * 1.5f : a.erre && norme(e) > 9 ? cap_vers(hasard(0, 6.28f)) * 0.7f :
                        norme(e) > 0.05f ? unite(e) : a.avant;
        if (norme(e) > 60 && !a.erre) { a.vitesse = {}; return; }
        if (a.attente <= 0) {
            float mieux = -1e9f;
            for (int k = 0; k < 12; k++) {
                const V3 d = cap_vers(float(k) * 0.5236f);
                Impact i;
                const float libre = t.collision.rayon(a.pieds + V3{0, 0.8f, 0}, d, 10, i) ? i.distance : 10;
                const float note = std::min(libre, 10.f) * 0.12f + scal(d, loin) + 0.35f * scal(d, a.avant);
                if (note > mieux) { mieux = note; a.but = d; }
            }
            a.attente = a.erre ? hasard(0.6f, 1.8f) : 0.5f;
        }
        a.avant = unite(a_plat(a.avant + (a.but - a.avant) * std::min(1.f, 8 * dt) + V3{a.avant.z, 0, -a.avant.x} * 0.01f));
        if (!marcher(a, a.avant * std::max(4.5f, f.v_course), t, dt)) a.attente = 0;
        return;
    }
    const V3 e = a_plat(a.but - a.pieds);
    if (a.va && norme(e) < 0.6f) a.va = false;
    if (!a.va) { a.vitesse = {}; return; }
    a.avant = unite(a_plat(a.avant + (unite(e) - a.avant) * std::min(1.f, 8 * dt) + V3{a.avant.z, 0, -a.avant.x} * 0.01f));
    if (!marcher(a, a.avant * (a.court ? std::max(4.f, f.v_course) : f.v_marche), t, dt)) a.va = false;
}

void Combat::vivre(Adversaire& a, Joueur& j, const Terrain& t, float dt) {
    using A = Adversaire;
    a.depuis += dt;
    const V3 e = j.pieds - a.pieds;
    const float d = norme(a_plat(e)), dy = std::fabs(e.y);
    const V3 u = d > 0.05f ? a_plat(e) * (1 / d) : a.avant;
    const Fiche& f = fiche(a);
    auto regarder = [&](V3 vers, float vite) {
        V3 n = a.avant + (vers - a.avant) * std::min(1.f, vite * dt);
        if (scal(a.avant, vers) < -0.95f) n = n + V3{a.avant.z, 0, -a.avant.x} * 0.3f;
        a.avant = unite(a_plat(n));
    };
    const bool joignable = geste_ != CHUTE && dy < 2.5f && j.etat != Joueur::MUR;
    if (a.cale && (!a.passif || a.fuit || a.erre || a.va || (a.etat != A::GUETTE && a.etat != A::APPROCHE))) decaler(a);
    if (a.en_face && a.feu && !a.va && !a.fuit && !a.erre && (a.etat == A::GUETTE || a.etat == A::APPROCHE) && (a.attente -= dt) <= 0) { a.coup = 0; passer(a, A::VISE, 9); return; }      // fusillade avec la police
    if ((a.passif || a.fuit || a.erre) && (a.etat == A::GUETTE || a.etat == A::APPROCHE)) { obeir(a, j, t, dt); return; }
    switch (a.etat) {
    case A::GUETTE:
        a.vitesse = {};
        if (a.rival) {                     // il a déjà quelqu'un en face
            Adversaire* o = nullptr;
            float mieux = 30;
            for (Adversaire& b : groupe) if (b.camp != a.camp && b.debout() && norme(b.pieds - a.pieds) < mieux) { mieux = norme(b.pieds - a.pieds); o = &b; }
            if (!o) break;
            const V3 vers = unite(a_plat(o->pieds - a.pieds));
            regarder(vers, 6);
            a.attente -= dt;
            if (mieux > 1.7f) marcher(a, vers * std::min(f.v_marche * 1.6f, (mieux - 1.5f) / std::max(dt, 0.001f)), t, dt);
            else if (a.attente <= 0) {
                a.coup = choisir_coup(a);
                passer(a, A::FRAPPE, f.coups[size_t(a.coup)].duree);
                a.attente = hasard(0.6f, 2.4f);
            }
            break;
        }
        if (d < 22) regarder(u, 3);
        if (((d < 16 && dy < 7) || (a.feu && d < (a.feu == FicheArme::PRECISION ? 60 : 26) && dy < 25)) && geste_ != CHUTE && a.depuis > 0.4f) passer(a, A::APPROCHE, 0);
        break;
    case A::APPROCHE: {
        if (d > (a.feu == FicheArme::PRECISION ? 70 : 45) || geste_ == CHUTE) { passer(a, A::GUETTE, 0); break; }
        a.attente -= dt;
        // Qui a une arme à feu garde ses distances et tire dès que rien ne le sépare du joueur, même sur un mur ou en l'air.
        if (a.feu && !a.elu && a.attente <= 0 && d > 2.2f && d < (a.feu == FicheArme::PRECISION ? 65 : 26) && frappeurs() < int(tactique_de(a).ensemble)) {
            const V3 b = a.pieds + V3{0, 1.4f, 0}, v = j.pieds + V3{0, 1.1f, 0} - b;
            Impact i;
            if (!t.collision.rayon(b, unite(v), norme(v) - 0.6f, i)) { a.coup = 0; passer(a, A::VISE, 9); break; }
            a.attente = 0.5f;
        }
        if (!a.elu && (!a.feu || d < 2.4f) && a.attente <= 0 && joignable && d < 9 && protege_ <= 0 && frappeurs() < int(tactique_de(a).ensemble)) { a.elu = true; a.duree = a.depuis; }
        if (a.elu && (!joignable || a.depuis - a.duree > 4)) { a.elu = false; a.attente = hasard(0.8f, 2); }
        if (a.elu && d < 1.75f) {
            a.coup = choisir_coup(a);
            passer(a, A::FRAPPE, f.coups[size_t(a.coup)].duree);
            a.elu = true;
            break;
        }
        // L'élu va droit au but, les autres tiennent leur place sur un cercle et tournent lentement.
        a.place += (a.cote & 1 ? 0.22f : -0.22f) * dt;
        // Le tireur, lui, reste où il est tant qu'il a une bonne vue : il ne fuit pas quand on vient à lui.
        const V3 but = a.elu ? j.pieds - u * 1.4f : a.feu ? (d > 13 && a.feu != FicheArme::PRECISION ? j.pieds - u * 9 : a.pieds) : j.pieds + cap_vers(a.place) * (joignable ? 3.6f : 5.f);
        const V3 r = a_plat(but - a.pieds);
        const float l = norme(r);
        float v = l > 6 ? f.v_course : l > 1.6f || a.elu ? std::max(2.4f, f.v_marche * 1.5f) : l > 0.25f ? f.v_pas : 0;
        v = std::min(v, l / std::max(dt, 0.001f));
        const V3 dir = l > 0.01f ? r * (1 / l) : V3{};
        regarder(v > 1.9f && !a.elu && l > 2.5f ? dir : u, 7);
        if (!marcher(a, dir * v, t, dt)) { a.vitesse = {}; a.place += 0.9f; }
        break;
    }
    case A::FRAPPE: {
        const Coup& c = f.coups[size_t(a.coup)];
        if (a.rival) {
            a.vitesse = {};
            if (!a.porte && a.depuis >= c.porte) {
                a.porte = true;
                for (Adversaire& b : groupe)
                    if (b.camp != a.camp && b.etat == A::GUETTE && norme(b.pieds - a.pieds) < 2) { b.cote = int(hasard(0, 2.99f)); passer(b, A::TOUCHE, fiche(b).d_touche[b.cote]); break; }
            }
            if (a.depuis >= a.duree) passer(a, A::GUETTE, 0);
            break;
        }
        // Il suit sa cible jusqu'à un sixième de seconde avant de toucher : s'écarter à temps suffit.
        const bool suit = a.depuis < c.porte - 0.16f;
        if (suit) regarder(u, 6);
        marcher(a, suit && d > 1.3f ? u * std::min(2.4f, (d - 1.3f) / 0.12f) : V3{}, t, dt);
        if (!a.porte && a.depuis >= c.porte) {
            a.porte = true;
            const bool touche = d < c.portee && dy < 1.3f && scal(a.avant, u) > 0.5f;
            if (touche && protege_ > 0 && geste_ == ESQUIVE) { esquives++; esquive_reussie_ = esquive_cote_; louer(250); }
            if (touche) encaisser(j, c.degats, u);
        }
        if (a.depuis >= a.duree) { passer(a, A::APPROCHE, 0); a.attente = hasard(0.5f, 2.5f); }       // RELOAD_TIME de sa fiche : 1,5 s, à 1 s près
        break;
    }
    case A::TOUCHE:
        marcher(a, a.vitesse * std::max(0.f, 1 - 5 * dt), t, dt);
        if (a.depuis >= a.duree) { passer(a, a.rival ? A::GUETTE : A::APPROCHE, 0); a.attente = std::max(a.attente, hasard(0.3f, 1.2f)); }
        break;
    case A::PROJETE: voler(a, t, dt); break;
    case A::A_TERRE: if (a.depuis >= a.duree) passer(a, A::SE_RELEVE, f.d_releve); break;
    case A::SE_RELEVE: if (a.depuis >= a.duree) { passer(a, A::APPROCHE, 0); a.attente = hasard(0.8f, 1.8f); } break;
    case A::ENGLUE:
        a.vitesse = {};
        if (a.depuis >= a.duree) { a.sante = std::min(100.f, a.sante); passer(a, A::APPROCHE, 0); a.attente = hasard(0.5f, 1.5f); }
        break;
    case A::HORS_COMBAT: a.vitesse = {}; break;
    case A::VISE: viser_et_tirer(a, j, t, u, d, dt); break;
    }
}

void Combat::avancer(Joueur& j, const Manette& m, const Terrain& t, float cap, float dt) {
    elance_ = m.course && std::fabs(m.x) + std::fabs(m.y) > 0.6f && j.etat == Joueur::SOL;
    dt = std::min(dt, 0.1f);
    t_geste_ += dt;
    depuis_coup_ += dt;
    tenue_depuis_ += dt;
    calme_ += dt;
    protege_ = std::max(0.f, protege_ - dt);
    repos_esquive_ = std::max(0.f, repos_esquive_ - dt);
    repos_toile_ = std::max(0.f, repos_toile_ - dt);
    for (Fil& f : balles) f.reste -= dt;
    balles.erase(std::remove_if(balles.begin(), balles.end(), [](const Fil& f) { return f.reste <= 0; }), balles.end());
    for (Fil& f : fils) f.reste -= dt;
    fils.erase(std::remove_if(fils.begin(), fils.end(), [](const Fil& f) { return f.reste <= 0; }), fils.end());
    for (Etoile& e : etoiles) e.age += dt;
    etoiles.erase(std::remove_if(etoiles.begin(), etoiles.end(), [](const Etoile& e) { return e.age >= ETOILE; }), etoiles.end());
    tiree_reste_ -= dt;
    lourd_attente_ -= dt * lenteur_;

    if (geste_ == CHUTE && t_geste_ > 3.2f) repartir(j);
    atouts_ = j.permis.atouts;
    if (m.reflexes && !reflexes_avant_) reflexes = !reflexes && heros > 200;
    reflexes_avant_ = m.reflexes;
    if (reflexes) { louer(-500 * dt); if (heros <= 0 || geste_ == CHUTE) reflexes = false; }
    lenteur_ += ((reflexes ? 0.35f : 1.f) - lenteur_) * std::min(1.f, 8 * dt);
    if (!reflexes && lenteur_ > 0.99f) lenteur_ = 1;
    commander(j, m, t, cap);

    for (const Choc& c : chocs) if (geste_ != CHUTE) { if (protege_ > 0 && geste_ == ESQUIVE) { esquives++; esquive_reussie_ = esquive_cote_; louer(250); } else encaisser(j, c.degats, c.sens); }
    chocs.clear();
    const int avant = restants();
    float pres = 1e9f;
    for (Adversaire& a : groupe) {
        if (!std::isfinite(a.pieds.x + a.pieds.y + a.pieds.z)) { a.pieds = a.sur; a.vitesse = {}; }
        if (!a.gele && !a.mene) vivre(a, j, t, dt * lenteur_);
        if (a.etat != Adversaire::HORS_COMBAT) pres = std::min(pres, norme(a.pieds - j.pieds));
    }
    suivre_special(j, dt);
    // Chacun garde sa place : on s'écarte les uns des autres et du joueur.
    for (size_t i = 0; i < groupe.size(); i++) {
        Adversaire& a = groupe[i];
        if (!a.debout() || a.cale || a.gele || a.mene) continue;
        V3 ecart;
        for (size_t k = 0; k < groupe.size(); k++) {
            if (k == i || !groupe[k].debout()) continue;
            const V3 e = a_plat(a.pieds - groupe[k].pieds);
            const float d = norme(e);
            if (d < 0.95f) ecart = ecart + (d > 0.01f ? e * (1 / d) : cap_vers(float(i))) * ((0.95f - d) * 0.5f);
        }
        const V3 e = a_plat(a.pieds - j.pieds);
        const float d = norme(e);
        if (d < 1.05f && std::fabs(a.pieds.y - j.pieds.y) < 1.6f) ecart = ecart + (d > 0.01f ? e * (1 / d) : j.avant) * (1.05f - d);
        if (norme(ecart) > 0.002f) { const V3 v = a.vitesse; marcher(a, ecart * (std::min(1.f, 10 * dt) / dt), t, dt); a.vitesse = v; }
    }
    if (avant && !restants() && !scripte) { victoires++; fete = 5; attend = PAUSE; }

    // Dernier endroit sûr, loin de la bagarre. La santé ne remonte pas seule : la vidéo de référence reste au même niveau deux minutes et demie.
    if (++tour_ % 16 == 0 && j.etat == Joueur::SOL && geste_ == RIEN && (pres > 25 || !repli_connu_)) { repli_ = j.pieds; repli_connu_ = true; }
    if (!repli_connu_) repli_ = j.pieds;
    rencontrer(j, t, dt);
}

// ------------------------------------------------------------------ poses

// Les gestes des scripts portent des noms généraux ; la correspondance avec les animations est la nôtre.
static std::string geste_de_voyou(const Personnage& p, const std::string& debut, const std::string& nom) {
    static const struct { const char *nom, *fins[3]; } GESTES[] = {
        {"THUG_TUG", {"RCTCIVSPURSETUGWAR", nullptr, nullptr}}, {"THUG_00_SHOVE_THE_CIV", {"SHOVECIV1", nullptr, nullptr}},
        {"THUG_00_LAST_SHOVE", {"SHOVECIV2", nullptr, nullptr}}, {"THUG_01_SHOVE_THE_CIV", {"SHOVECIV2", nullptr, nullptr}},
        {"THUG_01_SHOVE_IDLE", {"SHOVECIV2IDL", "SHOVECIV2IDL2", nullptr}}, {"CHEER", {"CHEER", "CHEER2", "CHEER1"}},
        {"SORT_A_GAUCHE", {"GETOUTCARDS", nullptr, nullptr}}, {"SORT_A_DROITE", {"GETOUTCARPS", nullptr, nullptr}},
        {"LOOK_OUT", {"IDLLOOKOUT1", nullptr, nullptr}}, {"LOCK_PICK", {"PICKLOCK", nullptr, nullptr}}};
    if (p.animation(nom)) return nom;
    for (const auto& g : GESTES) if (nom == g.nom) for (const char* f : g.fins) if (f && p.animation(debut + f)) return debut + f;
    return "";
}

void Combat::animer(Adversaire& a) {
    using A = Adversaire;
    const Fiche& f = fiche(a);
    const bool entre = a.entre;
    a.entre = false;
    switch (a.etat) {
    case A::GUETTE: case A::APPROCHE: {
        const float v = norme(a_plat(a.vitesse));
        if (a.passif && v < 0.25f && !a.geste.empty()) {
            const std::string n = geste_de_voyou(*reserve_[size_t(a.corps)].p, f.garde.substr(0, 3), a.geste);
            if (n.empty()) a.fini = true;
            else {
                a.anim.jouer(n.c_str(), a.boucle, 0.2f);
                a.fini = !a.boucle && a.anim.fini();
                break;
            }
        }
        if (v < 0.25f) { a.anim.jouer(f.garde.c_str(), true, 0.2f); break; }
        const float devant = scal(a.vitesse, a.avant), droite = scal(a.vitesse, {a.avant.z, 0, -a.avant.x});
        if (v > 3) a.anim.jouer(f.course.c_str(), true, 0.18f, borner(v / f.v_course, 0.6f, 1.6f));
        else if (devant > 0.6f * v && v > f.v_pas * 1.2f) a.anim.jouer(f.marche.c_str(), true, 0.18f, borner(v / f.v_marche, 0.6f, 2));
        else {
            const std::string& n = std::fabs(devant) > std::fabs(droite) ? (devant > 0 ? f.devant : f.derriere) : droite > 0 ? f.droite : f.gauche;
            a.anim.jouer(n.c_str(), true, 0.18f, borner(v / f.v_pas, 0.5f, 2));
        }
        break;
    }
    case A::FRAPPE: if (entre) a.anim.jouer(f.coups[size_t(a.coup)].nom.c_str(), false, 0.12f); break;
    case A::TOUCHE: if (entre) a.anim.jouer(a.cote > 2 ? f.desarme.c_str() : f.touche[a.cote].c_str(), false, 0.05f); break;
    case A::PROJETE: if (entre) a.anim.jouer(f.chute.c_str(), false, 0.06f, 1.25f); break;
    case A::A_TERRE: break;                // la chute se termine couchée
    case A::SE_RELEVE: if (entre) a.anim.jouer(f.releve.c_str(), false, 0.12f); break;
    case A::ENGLUE: a.anim.jouer(a.ligote ? f.ligote.c_str() : f.aveugle.c_str(), true, 0.15f); break;
    case A::HORS_COMBAT: if (a.ligote) a.anim.jouer(f.ligote.c_str(), true, 0.2f, 0.5f); break;
    case A::VISE: a.anim.jouer(f.devant.c_str(), true, 0.2f, 0.15f); break;      // la garde du combat : avec elle, et elle seule, le bras tendu pointe droit devant
    }
}

void Combat::habiller(V3 oeil, V3 regard, const Lumiere& l, float dt) {
    for (size_t k = 0; k < groupe.size(); k++) {
        Adversaire& a = groupe[k];
        a.visible = false;
        if (a.corps < 0 || a.cache) continue;
        animer(a);
        const V3 e = a.pieds - oeil;
        const float d = norme(e);
        if (d > 180) continue;
        const bool vise = a.etat == Adversaire::VISE;
        a.anim.calquer(vise && (a.droite || !a.gauche) ? (fiche(a).vise + "R").c_str() : nullptr, dt, 0);
        a.anim.calquer(vise && a.gauche && (a.genre != 2 || !a.droite) ? (fiche(a).vise + "L").c_str() : nullptr, dt, 1);      // chez la troisième famille, chaque geste prend tout le buste
        a.anim.avancer(dt);
        if (scal(e, regard) < -3) continue;
        if (cachee && d > 8) {
            Boite b;
            b.ajouter(a.pieds - V3{1.5f, 0, 1.5f}); b.ajouter(a.pieds + V3{1.5f, 2.3f, 1.5f});
            if (cachee(b)) continue;
        }
        a.visible = true;
        if (d > 18 && (tour_ + unsigned(k)) % (d > 35 ? 3 : 2)) continue;
        Reserve& r = reserve_[size_t(a.corps)];
        const std::vector<float>& trame = a.anim.trame();
        float sol = 1;
        for (const Squelette::Groupe& g : r.p->squelette.groupes) if (g.codec == Squelette::REEL1 && g.nombre) sol = trame[size_t(g.decalage)];
        const V3 dr{a.avant.z, 0, -a.avant.x}, p = a.pieds + V3{0, sol + a.leve, 0};
        const V3 L[4] = {dr, {0, 1, 0}, a.avant, p};
        for (int i = 0; i < 4; i++) { a.repere.m[i][0] = L[i].x; a.repere.m[i][1] = L[i].y; a.repere.m[i][2] = L[i].z; }
        r.p->habiller(trame.data(), a.repere, l, r.c);
        float bas = 0;                     // quelques poses passent sous le sol : on les relève doucement
        for (const M4& o : r.c.os) bas = std::min(bas, o.m[3][1] + sol);
        a.leve += (std::min(0.3f, -bas) - a.leve) * std::min(1.f, 12 * dt);
    }
}

}  // namespace sm2
