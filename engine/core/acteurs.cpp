#include "acteurs.hpp"
#include "boss.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
float norme(V3 v) { return std::sqrt(scal(v, v)); }
V3 a_plat(V3 v) { return {v.x, 0, v.z}; }

struct Geste { const char* nom; const char* fins[4]; };
// Les noms finissent les animations : KID + CRY, CIVS + WAVE1...
const Geste GESTES[] = {
    {"IDLE", {"IDL", "WAITIDL", nullptr, nullptr}},
    {"WALK", {"WALK", "WALK1", "WALK2", "WALK4"}},
    {"RUN", {"RUN", "RUN2", "RUN1", nullptr}},
    {"WAVE", {"WAVE1", "WAVE", "OVERHERE", nullptr}},
    {"POINT_FORWARD", {"POINT_0DEG", "POINTFU", "POINT_45DEG", nullptr}},
    {"POINT_FORWARD_UP", {"POINTFU", "POINT_0DEG", nullptr, nullptr}},
    {"CHEER", {"CHEER1", "CHEER2", nullptr, nullptr}},
    {"COWER", {"COWER", nullptr, nullptr, nullptr}},
    {"CRYING", {"CRY", nullptr, nullptr, nullptr}},
    {"ARM_OUT", {"ARMOUT", nullptr, nullptr, nullptr}},
    {"FETCH_ITEM", {"FETCH", nullptr, nullptr, nullptr}},
    {"TAKE_ITEM", {"FETCH", nullptr, nullptr, nullptr}},
    {"HUG", {"SMHUG", nullptr, nullptr, nullptr}},
    {"FRET", {"DISTRESS1", "DISTRESS2", "DISTRESS3", nullptr}},
    {"CIV_TUG", {"PURSETUGWAR", nullptr, nullptr, nullptr}},
    {"CIV_TUG_LOST", {"PURSEWARLOST", nullptr, nullptr, nullptr}},
    {"PUSHED_AROUND", {"RCTSHOVE", nullptr, nullptr, nullptr}},
    {"LAST_PUSH", {"RCTSHOVEEND", nullptr, nullptr, nullptr}},
    // missions des passants : blessé, ouvrier suspendu, conducteurs, policiers, secouristes
    {"IN_PAIN_GROUND", {"LEG", "HURT", nullptr, nullptr}},
    {"WHEELCHAIR_MOUNT", {"SITWC", nullptr, nullptr, nullptr}},
    {"WHEELCHAIR_IDLE", {"IDLWC", nullptr, nullptr, nullptr}},
    {"IDLE_WC", {"WCIDL", nullptr, nullptr, nullptr}},
    {"RUN_WC", {"WCRUN", nullptr, nullptr, nullptr}},
    {"TRANS_RUN_WC", {"WCIDL2RUN", nullptr, nullptr, nullptr}},
    {"HANGING", {"HANGLEDGE", nullptr, nullptr, nullptr}},
    {"HANGING_POLE", {"HANGFREE", nullptr, nullptr, nullptr}},
    {"CIV_UPSET_ONE", {"JCK1", "DISTRESS1", nullptr, nullptr}},
    {"CIV_UPSET_ONE_LOOP", {"JCK1IDL", "DISTRESS2", nullptr, nullptr}},
    {"CIV_UPSET_TWO", {"JCK", "DISTRESS1", nullptr, nullptr}},
    {"CIV_UPSET_TWO_LOOP", {"JCKIDL", "DISTRESS2", nullptr, nullptr}},
    {"CIV_UPSET_CRY", {"DISTRESS1", nullptr, nullptr, nullptr}},
    {"COP_IDL", {"RLXIDL1", nullptr, nullptr, nullptr}},
    {"COMBAT_IDLE", {"AIMR", nullptr, nullptr, nullptr}},
    {"STAND_SHOOT", {"AIMR", nullptr, nullptr, nullptr}},
    {"DEFENSE_CROUCH", {"CRCHDEF", nullptr, nullptr, nullptr}},
    {"DEFENSE_STAND_TO_CROUCH", {"CRCHDEF", nullptr, nullptr, nullptr}},
    {"DEFENSE_CROUCH_TO_STAND", {"CRCHDEF2SHOOT", nullptr, nullptr, nullptr}},
};
// Ceux que les scripts nomment comme sur le disque, et ceux d'une personne portée sur l'épaule.
const char* const DIRECTS[] = {"VICMSMCARRY", "VICMSMPUTD", "CIVMHELPME2", "CIVMTALKFRNTK", "CIVMTALKFRNTK2", "CIVMHIT", "CIVMKNOCKD", "CIVSHITHARD", "CIVMDEATH", "CIVSCHEER3", "CIVSCOWER"};

// Recul du pied posé, dans le repère du personnage : la vitesse où il ne glisse pas.
float vitesse_du_pied(const Personnage& p, const Animation& a) {
    const int pieds[2] = {p.squelette.trouver("bip01 l foot"), p.squelette.trouver("bip01 r foot")};
    if (pieds[0] < 0 || pieds[1] < 0 || a.duree <= 0) return 0;
    std::vector<float> t(p.squelette.repos.size()), v;
    std::vector<M4> os;
    constexpr int N = 24;
    V3 avant[2];
    for (int i = 0; i <= N; i++) {
        a.echantillon(p.squelette, a.duree * float(i % N) / N, true, t.data());
        p.squelette.poser(t.data(), os);
        for (int k = 0; k < 2; k++) {
            const M4& m = os[size_t(pieds[k])];
            const V3 q{m.m[3][0], m.m[3][1], m.m[3][2]};
            if (i) v.push_back(-(q.z - avant[k].z) * N / a.duree);
            avant[k] = q;
        }
    }
    std::sort(v.begin(), v.end());
    return v.empty() ? 0 : v[v.size() * 3 / 4];
}
}  // namespace

std::string ModeleActeur::geste(const std::string& nom) const {
    if (p.animation(nom)) return nom;
    const auto x = table.find(nom);
    if (x != table.end()) for (const std::string& a : x->second) if (p.animation(a)) return a;
    for (const Geste& g : GESTES) {
        if (nom != g.nom) continue;
        const std::string sexe = famille.size() == 4 ? famille : "";
        for (const char* f : g.fins) {
            if (!f) break;
            for (const std::string& debut : {famille, std::string(sexe.empty() ? "" : "CIVS")})
                if (!debut.empty() && p.animation(debut + f)) return debut + f;
        }
    }
    return "";
}

// Les personnages de l'histoire que les scripts posent dans le décor, hors des cinématiques : leur paquet, et leurs gestes de tous les jours.
namespace {
struct Principal { const char *nom, *paquet, *repos, *marche, *course; };
const Principal PRINCIPAUX[] = {{"BETTY_B", "CITY_EXTRA_J", "BBSITIDL", "", ""}, {"JONAH_J", "CITY_EXTRA_J", "JJJIDL", "JJJWLK", ""}, {"ROBBIE_R", "CITY_EXTRA_J", "RRIDL", "RRWALK", ""},
                                {"MARYJANE", "PK_LM_MARY_JANE_00", "MJIDL", "MJWALK", "MJRUN"}, {"QUINTEN_BECK", "PK_STORY_10", "QBIDL", "", ""}};
const Principal* principal(const std::string& m) { for (const Principal& p : PRINCIPAUX) if (m == p.nom) return &p; return nullptr; }
}  // namespace
bool est_principal(const std::string& m) { return principal(m) != nullptr; }
bool est_figurant(const std::string& m) { return !m.compare(0, 4, "PED_") || !m.compare(0, 4, "KID_") || m == "COP" || !m.compare(0, 6, "MEDIC_") || est_principal(m); }

// ------------------------------------------------------------------ jeu

void Acteur::jouer(const std::string& nom, bool en_boucle) { geste = nom; boucle = en_boucle; }

void Acteur::avancer(const Terrain* t, V3 suivi, float dt) {
    if (!modele) {                                       // pas encore chargé : il avance quand même, un script peut l'attendre
        const V3 d = but - pieds;
        const float l = norme(d), pas = (court ? 4.f : 1.5f) * dt;
        if (va && !suspendu) { if (l > pas + 0.3f) pieds = pieds + d * (pas / l); else va = false; }
        return;
    }
    if (suspendu) pose = true;
    else if (!pose && t) {
        Impact i;
        if (t->sol(pieds + V3{0, 1.6f, 0}, 4, i)) { pieds = i.point; pose = true; }
    }
    humeur += dt;
    V3 cible = pieds;
    float veut = 0;
    const float marche = modele->marche * allure, course = modele->course * allure;
    if (suspendu) va = false;
    else if (va) {
        cible = but;
        const float d = norme(a_plat(cible - pieds));
        if (d < 0.5f) va = false;
        else veut = court ? course : marche;
    } else if (suit) {
        const float d = norme(a_plat(suivi - pieds));
        cible = suivi;
        if (d > distance + (vitesse > 0 ? 0 : 1)) veut = d > distance * 2.5f ? course : marche;
    } else if (flane) {
        cible = pieds + avant * 5;
        veut = marche;
    }
    vitesse = 0;
    if (veut > 0 && t) {
        const V3 dir = unite(a_plat(cible - pieds));
        avant = unite(a_plat(avant + (dir - avant) * std::min(1.f, 6 * dt) + V3{avant.z, 0, -avant.x} * (scal(avant, dir) < -0.95f ? 0.2f : 0.f)));
        const V3 p = pieds + avant * (veut * dt);
        Impact i;
        const bool mur = t->collision.rayon(pieds + V3{0, 0.8f, 0}, avant, 0.7f, i) && std::fabs(i.normale.y) < 0.5f;
        if (!mur && t->sol(p + V3{0, 1, 0}, 1.8f, i) && i.normale.y > 0.6f) { pieds = i.point; vitesse = veut; }
        else if (flane) avant = V3{avant.z, 0, -avant.x};                                 // un mur, un vide : on prend à droite
        else va = false;
    }
    std::string a;
    bool tourne = true;
    float rythme = 1;
    if (vitesse > 0) {
        const bool vite = vitesse > marche * 1.2f;
        a = modele->geste(vite ? "RUN" : "WALK");
        rythme = vitesse / std::max(0.4f, vite ? modele->course : modele->marche);
    } else if (!geste.empty()) { a = modele->geste(geste); tourne = boucle; }
    if (a.empty()) { a = modele->geste("IDLE"); tourne = true; }
    if (!a.empty()) anim.jouer(a.c_str(), tourne, 0.2f, std::min(2.f, rythme));
    anim.avancer(dt);
}

void Acteur::habiller(const Lumiere& l) {
    if (!modele || anim.trame().empty()) return;
    const std::vector<float>& trame = anim.trame();
    float bassin = 1;
    for (const Squelette::Groupe& g : modele->p.squelette.groupes) if (g.codec == Squelette::REEL1 && g.nombre && size_t(g.decalage) < trame.size()) bassin = trame[size_t(g.decalage)];
    const V3 L[4] = {vect(haut, avant), haut, avant, pieds + haut * bassin};
    for (int i = 0; i < 4; i++) { repere.m[i][0] = L[i].x; repere.m[i][1] = L[i].y; repere.m[i][2] = L[i].z; }
    modele->p.habiller(trame.data(), repere, l, corps);
}

V3 Acteur::os(const std::string& nom) const {
    std::string n = nom;
    for (char& c : n) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    const int i = modele ? modele->p.squelette.trouver(n) : -1;
    if (i < 0 || size_t(i) >= corps.os.size()) return pieds + V3{0, 1.2f, 0};
    const M4& m = corps.os[size_t(i)];
    return repere.point({m.m[3][0], m.m[3][1], m.m[3][2]});
}

// ------------------------------------------------------------------ chargement

void Coulisses::demander(const std::string& nom, bool pressant) {
    if (servi(nom)) return;
    if (etat_.load(std::memory_order_acquire) != LIBRE && colis_.nom == nom) return;
    const auto i = std::find(file_.begin(), file_.end(), nom);
    if (i != file_.end()) { if (!pressant) return; file_.erase(i); }
    if (pressant) file_.push_front(nom); else file_.push_back(nom);
}

void Coulisses::relever() {
    const int e = etat_.load(std::memory_order_acquire);
    if (e == PRET) {
        const std::string nom = colis_.nom;
        if (!nom.compare(0, 3, "PK_")) mission_ = colis_.gestes ? nom : "";
        recus_[nom] = std::move(colis_);
        colis_ = Colis();
        etat_.store(LIBRE, std::memory_order_release);
    }
    if (e != DEMANDE && !file_.empty()) {
        colis_.nom = file_.front();
        file_.pop_front();
        etat_.store(DEMANDE, std::memory_order_release);
    }
}

std::shared_ptr<const ModeleActeur> Coulisses::modele(const std::string& nom) const {
    for (const auto& c : recus_) if (!perime(c.second)) { auto i = c.second.modeles.find(nom); if (i != c.second.modeles.end()) return i->second; }
    return nullptr;
}

bool Coulisses::chercher(const std::string& nom, uint8_t type, const std::function<bool(Vue)>& lire) const {
    for (const auto& c : recus_) if (c.second.paquet) if (const Ressource* r = c.second.paquet->trouver(nom, type)) if (lire(c.second.paquet->vue(*r))) return true;
    return false;
}

bool Coulisses::etape(Archive& a) {
    if (etat_.load(std::memory_order_acquire) != DEMANDE) return false;
    // Une mission a ses propres gestes, dans son paquet ou dans un voisin qui porte son numéro : ceux que son script nomme.
    // Et sa fiche (l'entité) dit quelles animations jouer pour chaque geste que ce script demande : tendre la boîte à pizza, compter des billets…
    auto de_mission = [&](ModeleActeur& m, const std::string& paquet, const std::string& nom) {
        const auto q = dernier_.compare(0, 3, "PK_") ? nullptr : a.partage(dernier_);
        if (!q) return;
        const std::string numero = dernier_.substr(3);
        std::string dit;
        for (const Ressource& r : q->ressources) if (r.type == R_SCRIPT) { const Vue v = q->vue(r); dit += majuscules(std::string(reinterpret_cast<const char*>(v.d), v.n)); }
        std::vector<std::string> fiche;
        for (const std::string& n : {paquet, std::string("CITY")}) {
            const auto p = a.partage(n);
            const Ressource* r = p ? p->trouver(nom, R_ENTITE) : nullptr;
            if (!r) continue;
            for (auto& g : lire_gestes(p->vue(*r))) {
                if (g.first.size() < 5 || m.table.count(g.first) || dit.find(g.first) == std::string::npos) continue;
                if (std::any_of(std::begin(GESTES), std::end(GESTES), [&](const Geste& x) { return g.first == x.nom; })) continue;
                fiche.insert(fiche.end(), g.second.begin(), g.second.end());
                m.table.emplace(g.first, std::move(g.second));
            }
            break;
        }
        for (const std::string& n : {paquet, dernier_, std::string("CITY")}) if (!fiche.empty()) m.p.prendre_animations(a, n, fiche);
        for (const std::string& n : a.noms()) {
            if (n.find(numero) == std::string::npos) continue;
            const auto p = a.partage(n);
            std::vector<std::string> l;
            if (p) for (const Ressource& r : p->ressources) if (r.type == R_ANIMATION && r.nom.size() > 5 && dit.find(r.nom) != std::string::npos) l.push_back(r.nom);
            if (!l.empty()) m.p.prendre_animations(a, n, l);
        }
    };
    auto charger = [&](const std::string& paquet, const std::string& nom) {
        auto m = std::make_shared<ModeleActeur>();
        const bool enfant = !nom.compare(0, 3, "KID"), metier = nom == "COP" || !nom.compare(0, 6, "MEDIC_") || est_principal(nom);      // ceux-là ont leur propre squelette
        m->famille = enfant ? "KID" : nom == "COP" ? "COP" : nom == "MEDIC_MALE" ? "MED" : nom == "MEDIC_FEM" ? "MEDF" : nom.find("_FEM") != std::string::npos ? "CIVF" : "CIVM";
        if (!m->p.charger(a, paquet, nom, enfant ? "kid_skel" : metier ? "" : "ped_male_skel")) return;
        if (const Principal* q = principal(nom)) { m->famille.clear(); m->table = {{"IDLE", {q->repos}}, {"WALK", {q->marche}}, {"RUN", {q->course, q->marche}}}; }
        if (metier) {
            if (const auto q = a.partage(paquet)) if (const Ressource* r = q->trouver(nom, R_ENTITE)) { m->combat = lire_combat(q->vue(*r)); m->armes = lire_armes(q->vue(*r)); m->voix = lire_voix(q->vue(*r)); }
            m->p.prendre_animations(a, paquet);
            de_mission(*m, paquet, nom);
            for (auto [geste, v] : {std::pair<const char*, float*>{"WALK", &m->marche}, {"RUN", &m->course}})
                if (const Animation* x = m->p.animation(m->geste(geste))) { const float s = vitesse_du_pied(m->p, *x); if (s > 0.5f && s < 8) *v = s; }
            colis_.modeles[nom] = m;
            return;
        }
        std::vector<std::string> noms;
        for (const Geste& g : GESTES) for (const char* f : g.fins) if (f) { noms.push_back(m->famille + f); if (!enfant) noms.push_back(std::string("CIVS") + f); }
        if (!enfant) for (const char* d : DIRECTS) noms.push_back(d);
        m->p.prendre_animations(a, paquet, noms);
        if (!enfant) m->p.prendre_animations(a, "CITY", noms);
        if (!enfant && !dernier_.empty()) { m->p.prendre_animations(a, dernier_, noms); de_mission(*m, paquet, nom); }
        for (auto [geste, v] : {std::pair<const char*, float*>{"WALK", &m->marche}, {"RUN", &m->course}})
            if (const Animation* x = m->p.animation(m->geste(geste))) { const float s = vitesse_du_pied(m->p, *x); if (s > 0.5f && s < 8) *v = s; }
        colis_.modeles[nom] = m;
    };
    auto vehicules = [&](const Paquet& p) {
        for (const Ressource& r : p.ressources) {
            if (r.type != R_MODELE || !est_vehicule(r.nom) || (!p.nom.compare(0, 4, "CITY") && r.nom != colis_.nom)) continue;
            auto g = std::make_shared<GabaritVehicule>();
            if (lire_vehicule(p, r.nom, *g)) colis_.vehicules[r.nom] = g;
        }
    };
    if (!colis_.nom.compare(0, 3, "PS_")) {
        const size_t b = colis_.nom.find('|');
        const std::string nom = colis_.nom.substr(0, b), indice = b == std::string::npos ? "" : colis_.nom.substr(b + 1);
        std::vector<std::string> l = {indice, "PK_" + indice, "CITY"};
        static const char* const AILLEURS[][2] = {{"PS_CLP", "SW_BOSS_ROUND_TWO_PACK"}, {"PS_SHCK", "SHOCKER_THUG"}, {"PS_SHCK", "PK_STORY_28"}, {"PS_FLY", "MYSTLILROBOT"},
            {"PS_GENAEXP", "ARMORED_THUG"}, {"PS_ATAC", "ARMORED_THUG"}, {"PS_GENGRENA", "DOC_OCK_THUG"}, {"PS_BRKBARRELA", "BRK_BARRELA"}, {"PS_BRKBARRELB", "BRK_BARRELB"}};
        for (const auto& x : AILLEURS) if (!nom.compare(0, std::strlen(x[0]), x[0])) l.push_back(x[1]);
        if (nom[3] == 'X' && nom.size() > 5) l.push_back(std::string("CITY_EXTRA_") + nom[4]);                  // ceux des salles : la lettre du groupe
        for (char c = 'A'; c <= 'H'; c++) l.push_back(std::string("CITY_EXTRA_") + c);
        colis_.effet = Systeme::charger(a, nom, l);
        if (!colis_.effet && !indice.empty()) {                                                                // les paquets voisins de la mission
            std::vector<std::string> v;
            for (const std::string& n : a.noms()) if (n.find(indice) != std::string::npos && n != indice) v.push_back(n);
            v.push_back("CITY");
            colis_.effet = Systeme::charger(a, nom, v);
        }
    } else if (colis_.nom == "MULTICAR_PACK" || !colis_.nom.compare(0, 6, "V_CITY")) {
        if (auto p = a.partage(colis_.nom[0] == 'M' ? colis_.nom : "CITY")) vehicules(*p);
    } else if (!colis_.nom.compare(0, 3, "PK_") || (colis_.nom.compare(0, 4, "PED_") && a.existe(colis_.nom))) {
        if (auto p = a.partage(colis_.nom)) {
            colis_.paquet = p;
            if (!colis_.nom.compare(0, 3, "PK_")) dernier_ = colis_.nom;       // la mission en cours, pas le paquet d'un figurant
            vehicules(*p);
            for (const Ressource& r : p->ressources) {
                if (r.type != R_ANIMATION) continue;
                const std::string s = p->vue(r).texte(0x4C, 0x20);
                colis_.gestes |= !s.compare(0, 3, "ped") || !s.compare(0, 3, "kid");
                Animation x;
                for (const Personnage* v : voyous) if (v->squelette.nom == s) { if (x.lire(p->vue(r), v->squelette)) colis_.mouvements[s].emplace(r.nom, std::move(x)); break; }
            }
            for (const Ressource& r : p->ressources) if (r.type == R_MODELE && est_figurant(r.nom)) charger(colis_.nom, r.nom);
            for (const Ressource& r : p->ressources) if (r.type == R_MODELE && (fiche_boss(r.nom) || squelette_de_voleur(r.nom))) if (auto m = charger_boss(a, *p, r.nom)) colis_.modeles[r.nom] = m;
        }
    } else if (const Principal* q = principal(colis_.nom)) {
        const auto p = dernier_.empty() ? nullptr : a.partage(dernier_);           // dans le paquet de la mission, sinon dans le sien
        charger(p && p->trouver(colis_.nom, R_MODELE) ? dernier_ : q->paquet, colis_.nom);
    } else {
        charger(colis_.nom == "PED_MALE_CONSTN_WORKER" ? "PK_VM_HANGER_00" : a.existe(colis_.nom) ? colis_.nom : "CITY", colis_.nom);        // l'ouvrier n'a pas de paquet à lui
        if (a.existe(colis_.nom)) if (auto p = a.partage(colis_.nom); p && p->trouver("SHOCKER", R_SCRIPT)) colis_.paquet = p;      // un chef et son script : voir Monde::armer
    }
    colis_.mission = dernier_;
    etat_.store(PRET, std::memory_order_release);
    return true;
}

}  // namespace sm2
