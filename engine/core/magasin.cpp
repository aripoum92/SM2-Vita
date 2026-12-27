#include "magasin.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
constexpr const char* SCRIPT = "CITY";
constexpr int COMMUNES = 0, PARTIE = 1, ICONE_MAGASIN = 7;
constexpr uint32_t R_NOMS_PARTIE = 0x23, R_NOMS_COMMUNS = 0x24;

// Coups achetés, et ceux que le portage ne sait pas encore faire (il lui manque les réflexes d'araignée, l'arène, le cinéma).
struct Effet { const char* variable; uint32_t coup; };
const Effet EFFETS[] = {
    {"gv_grapple", Atouts::GRAPPIN}, {"gv_air_jump_off_kick", Atouts::REBOND}, {"gv_cannonball", Atouts::BOULET}, {"gv_rising_knee", Atouts::GENOU},
    {"gv_yank_back", Atouts::RETRO}, {"gv_earthbreaker", Atouts::SISMIQUE}, {"gv_launch_kick", Atouts::LANCE}, {"gv_dizzy_strike", Atouts::ETOURDIT},
    {"gv_web_hammer_b", Atouts::MARTEAU}, {"gv_hero_punch", Atouts::HEROS}, {"gv_interceptor", Atouts::INTERCEPTION}, {"gv_web_hanger", Atouts::SUSPENSION},
    {"gv_air_pile_driver", Atouts::PILON}, {"gv_slide_kick", Atouts::MULE}, {"gv_super_web", Atouts::SUPER_TOILE}, {"gv_whirlwind_kick", Atouts::TOURBILLON},
    {"gv_rising_shoulder", Atouts::EPAULE}, {"gv_air_web_slam", Atouts::TOILE_AIR}, {"gv_spider_missile", Atouts::MISSILE}};
const char* const PAS_PRETS[] = {"gv_jaw_launcher", "gv_stairsteps", "gv_reflex_recharge", "gv_movie_theatre_unlocked", "gv_difficulty_level"};
const char* const TRICKS_SAUT[] = {"gv_sm2trickjmpu2", "gv_sm2trickjmpu3", "gv_sm2trickjmpu4", "gv_sm2trickjmpu5", "gv_sm2trickjmpu4quick", "gv_sm2trickjmpu5quick"};
const char* const TRICKS_CHUTE[] = {"gv_sm2trickjmpd2", "gv_sm2trickjmpd3", "gv_sm2trickjmpd4"};

// Ce que réclame la liste de tâches de chaque chapitre : les guetteurs que lance display_current_list() du script.
struct Tache { int liste; const char* variable; };
const Tache TACHES[] = {{1, "gv_swing_speed_lvl1"}, {3, "gv_swing_speed_lvl2"}, {4, "gv_grapple"}, {5, "gv_swing_speed_lvl3"}, {7, "gv_swing_speed_lvl4"}, {9, "gv_swing_speed_lvl5"}};

// Vitesse où le frein de l'air équilibre la chute. Formule lue dans le jeu (0x2FE784) : le frein vaut
// coefficient x échelle x (vitesse - seuil)², l'échelle de la descente étant 1,1. La pesanteur est la nôtre.
float vitesse_limite(float frein, float seuil) { return seuil + std::sqrt(Joueur::PESANTEUR / std::max(0.0005f, frein * 1.1f)); }
}  // namespace

// En-tête de 44 octets : +0x10 taille des valeurs de départ, +0x20 nombre de noms ; puis ces valeurs, des paires (genre, place), et les noms
// (longueur avec le zéro, lettres, complétés à 4).
bool lire_noms_variables(Vue v, std::map<std::string, uint32_t>& noms) {
    const uint32_t taille = v.u32(0x10), n = v.u32(0x20);
    if (n > 4096 || taille > 0x10000 || !v.contient(44 + size_t(taille), size_t(n) * 8)) return false;
    const size_t paires = 44 + size_t(taille);
    size_t p = paires + size_t(n) * 8;
    std::map<std::string, uint32_t> r;
    for (uint32_t k = 0; k < n; k++) {
        const uint32_t l = v.u32(p), place = v.u32(paires + size_t(k) * 8 + 4);
        if (l < 2 || l > 80 || !v.contient(p + 4, l) || place + 4 > taille) return false;
        r[v.texte(p + 4, l)] = place;
        p = (p + 4 + l + 3) & ~size_t(3);
    }
    noms.swap(r);
    return true;
}

bool Magasin::variable(const std::string& nom, int& genre, uint32_t& place) const {
    for (int g : {PARTIE, COMMUNES}) {
        auto i = noms_[g].find(nom);
        if (i == noms_[g].end()) continue;
        genre = g; place = i->second;
        return true;
    }
    return false;
}

uint32_t Magasin::place(const std::string& nom) const { auto i = noms_[PARTIE].find(nom); return i == noms_[PARTIE].end() ? 0xFFFFFFF0u : i->second; }

float Magasin::lire(const std::string& nom) const {
    int g = 0;
    uint32_t p = 0;
    return m_ && variable(nom, g, p) ? m_->machine.partagee(g, p) : 0;
}

int Magasin::trouver(const std::string& v) const {
    for (size_t k = 0; k < articles_.size(); k++) if (articles_[k].variable == v) return int(k);
    return -1;
}

void Magasin::inscrire(const Article& a) {
    if (trouver(a.variable) >= 0) return;                 // la difficulté y est trois fois ; une suffit, elle n'est pas en vente
    articles_.push_back(a);
}

bool Magasin::preparer(Monde& m, const Paquet& city) {
    m_ = &m;
    articles_.clear(); lieux_.clear();
    atouts_ = Atouts();
    const Ressource* code = city.trouver(SCRIPT, R_SCRIPT);
    for (const Ressource& r : city.ressources) {
        if (r.nom != "MASTER") continue;
        if (r.type == R_NOMS_PARTIE) lire_noms_variables(city.vue(r), noms_[PARTIE]);
        if (r.type == R_NOMS_COMMUNS) lire_noms_variables(city.vue(r), noms_[COMMUNES]);
    }
    if (!code || noms_[PARTIE].empty() || !m.machine.charger(SCRIPT, city.vue(*code), true)) return false;
    int g = 0;
    const std::pair<const char*, uint32_t*> places[] = {{"gv_cur_drag_coef", &r_.frein}, {"gv_cur_drag_coef_min_speed", &r_.mini}, {"gv_cur_swingjump_force", &r_.saut},
        {"gv_cur_chgswingjump_force", &r_.charge}, {"gv_cur_wallsprint_dampening", &r_.mur}, {"gv_cur_max_trap_webs", &r_.toiles}};
    for (const auto& p : places) if (!variable(p.first, g, *p.second) || g != PARTIE) return false;
    frein0_ = m.machine.partagee(PARTIE, r_.frein); mini0_ = m.machine.partagee(PARTIE, r_.mini); saut0_ = m.machine.partagee(PARTIE, r_.saut);
    if (!m.par_nom("LL_GOTO_NULLO")) m.machine.derouler(SCRIPT, "initialize_entities()");      // le repère par lequel les missions apprennent qu'on arrive au Bugle
    m.machine.derouler(SCRIPT, "init_stores()");
    m.machine.derouler(SCRIPT, "tutorial_hack()");       // la mission 2 fait signe : une flèche et un conseil devant le magasin
    for (Article& a : articles_) for (const char* n : PAS_PRETS) if (a.variable == n) a.pret = false;
    reprendre();
    return pret();
}

int Magasin::etat(int k) const { return k < 0 || size_t(k) >= articles_.size() ? int(CACHE) : int(m_->machine.partagee(PARTIE, articles_[size_t(k)].etat)); }
int Magasin::prix(int k) const { return k < 0 || size_t(k) >= articles_.size() ? 0 : int(m_->machine.partagee(PARTIE, articles_[size_t(k)].prix)); }
bool Magasin::achetable(int k) const { return etat(k) == EN_VENTE && articles_[size_t(k)].pret && m_->points >= prix(k); }

std::vector<int> Magasin::au_comptoir() const {
    std::vector<int> l;
    for (size_t k = 0; k < articles_.size(); k++)
        if (articles_[k].comptoir == comptoir_ && (articles_[k].rayon & rayon_) && etat(int(k)) != CACHE) l.push_back(int(k));
    return l;
}

// « upgrade_purchased » : le script marque l'article, débloque le suivant et règle le héros.
void Magasin::noter(int k) {
    const float n = float(articles_[size_t(k)].nom);
    uint32_t mot;
    std::memcpy(&mot, &n, 4);
    m_->machine.derouler(SCRIPT, "upgrade_purchased(num)", {mot});
}

Magasin::Reponse Magasin::acheter(int k) {
    if (etat(k) != EN_VENTE || !articles_[size_t(k)].pret) return PAS_EN_VENTE;
    if (m_->points < prix(k)) return TROP_CHER;
    m_->points -= prix(k);
    noter(k);
    if (tache(m_->chapitre() - 1) == k) m_->ecrire_partagee(PARTIE, place("gv_cur_upgrades_completed"), 1);
    relire();
    m_->a_garder = true;
    return VENDU;
}

void Magasin::nouveau_chapitre(int liste) {
    if (!pret()) return;
    const float n = float(liste);
    uint32_t mot;
    std::memcpy(&mot, &n, 4);
    m_->machine.derouler(SCRIPT, "set_store_availability(num)", {mot});
    // Le script remet en vente sans regarder ce qui est déjà acheté : sans conséquence dans le jeu, qui ne passe qu'une fois ; ici on peut repasser.
    for (const Article& a : articles_) if (a.genre == 3 && m_->machine.partagee(PARTIE, a.valeur) >= 1) m_->ecrire_partagee(PARTIE, a.etat, ACHETE);
}

void Magasin::reprendre() {
    if (!pret()) return;
    demande = guide_ = false;
    lieux_.clear();
    m_->machine.derouler(SCRIPT, "zoom_map_location_marker_place_o_matic()");
    // Les parties d'avant le magasin ont passé des chapitres sans rien acheter : ce qu'ils réclamaient leur est donné.
    Bruiteur* const b = m_->bruiteur;
    m_->bruiteur = nullptr;
    for (int l = 0; l < m_->chapitre(); l++) {
        nouveau_chapitre(l);
        if (l + 1 < m_->chapitre() && !tache_faite(l)) noter(tache(l));
    }
    m_->bruiteur = b;
    relire();
}

int Magasin::tache(int liste) const {
    for (const Tache& t : TACHES) if (t.liste == liste) return trouver(t.variable);
    return -1;
}

bool Magasin::tache_faite(int liste) const {
    const int k = pret() ? tache(liste) : -1;
    return k < 0 || m_->machine.partagee(PARTIE, articles_[size_t(k)].valeur) >= 1;
}

std::vector<V3> Magasin::places() const {
    std::vector<V3> l;
    for (const Lieu& x : lieux_) if (x.icone == ICONE_MAGASIN) l.push_back(x.ou);
    return l;
}

// Le didacticiel passé, le script du jeu montre le magasin dès le chargement si la première vitesse manque.
void Magasin::guider() {
    if (guide_ || !pret() || m_->en_histoire() || m_->chapitre() != 2 || tache_faite(1)) return;
    guide_ = true;
    m_->machine.lancer(SCRIPT, "tutorial_hack_what_is_in_store_for_our_hero()");
}

void Magasin::avancer(float dt) {
    for (size_t k = 0; k < rappels_.size();) {
        if ((rappels_[k].reste -= dt) > 0) { k++; continue; }
        const Rappel r = rappels_[k];
        rappels_.erase(rappels_.begin() + long(k));
        m_->machine.signaler(r.entite, r.signal);
    }
}

void Magasin::relire() {
    Atouts a;
    const Machine& m = m_->machine;
    auto val = [&](uint32_t p) { return m.partagee(PARTIE, p); };
    auto a_lui = [&](const char* n) { const int k = trouver(n); return k >= 0 && val(articles_[size_t(k)].valeur) >= 1; };
    a.allure = std::max(1.f, vitesse_limite(val(r_.frein), val(r_.mini)) / vitesse_limite(frein0_, mini0_));
    a.saut_toile = std::max(0.f, val(r_.saut) - saut0_);
    if (a_lui("gv_slingshot")) a.catapulte = std::max(10.f, val(r_.charge));
    if (a_lui("gv_wallsprint_dur")) a.frein_mur = std::max(0.f, val(r_.mur));
    a.lancer = a_lui("gv_web_zip");
    if (a_lui("gv_strength_upgrade_1")) a.force = 1.3f;                  // COMBO_DAMAGE_MOD dans le script
    a.toiles = std::max(1, std::min(4, int(val(r_.toiles))));
    a.coups_en_l_air = a_lui("gv_air_punch_4") ? 4 : a_lui("gv_air_punch_3") ? 3 : 2;
    for (const Effet& e : EFFETS) if (a_lui(e.variable)) a.coups |= e.coup;
    for (const char* n : TRICKS_SAUT) if (a_lui(n)) a.tricks_saut++;
    for (const char* n : TRICKS_CHUTE) if (a_lui(n)) a.tricks_chute++;
    atouts_ = a;
}

}  // namespace sm2
