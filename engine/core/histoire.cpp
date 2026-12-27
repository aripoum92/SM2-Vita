// L'histoire : quelle mission vient ensuite, ce qui la déclenche, son départ et sa fin. Le script de chaque mission fait le reste.
// Les conditions sont celles que vérifie le script CITY du disque (notes/histoire.md), récrites ici.
#include "police.hpp"
#include "monde.hpp"
#include <set>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
// Places, en octets, des variables que partagent les scripts et le moteur.
enum : uint32_t { GV_REPRISE = 0x18, GV_ETAT = 0x2C, GV_DELITS = 0x408, GV_ARENE = 0x3F4, SV_HEURE = 0xC, SV_BUTEE = 0x1C, SV_BUTEE_LA = 0x20, SV_EN_MISSION = 0x24, SV_MISSION = 0x28, SV_PROCHAINE = 0xD6C, SV_LISTE = 0xD88,
    SV_A_DELITS = 0xE58, SV_A_PHOTOS = 0xF24, SV_A_POINTS = 0xFAC, SV_A_LIEU = 0xFF0, SV_A_ACHATS = 0x1078,
    SV_DELITS = 0x10D4, SV_PHOTOS = 0x10D8, SV_LIEU = 0x10DC, SV_ACHATS = 0x10E4, SV_POINTS = 0x10EC, SV_DEBUT_COMPTES = 0x10BC };

struct Etape { int numero; const char* script; int liste; Monde::Depart depart; float valeur; bool jouable; };
const Etape ETAPES[] = {
    {0, "STORY_00", 0, Monde::AUSSITOT, 0, true}, {1, "TUTORIAL_00", 0, Monde::AUSSITOT, 0, true}, {2, "TUTORIAL_01", 1, Monde::AUSSITOT, 0, true},
    {3, "STORY_01", 1, Monde::AUSSITOT, 0, true}, {4, "STORY_02", 2, Monde::HEURE, 14.2f * 3600, true}, {5, "STORY_03", 2, Monde::POINTS, 1000, true},
    {6, "STORY_04", 2, Monde::LISTE_FINIE, 0, true}, {7, "STORY_05", 3, Monde::ARRIVEE, 0, true}, {8, "STORY_05B", 3, Monde::AUSSITOT, 0, true},
    {9, "STORY_06", 4, Monde::ARRIVEE, 0, true}, {12, "STORY_09", 5, Monde::LISTE_FINIE, 0, true}, {13, "STORY_10", 6, Monde::ARRIVEE, 0, true},
    {14, "STORY_11", 7, Monde::ARRIVEE, 0, true}, {15, "STORY_12", 7, Monde::AUSSITOT, 0, true}, {16, "STORY_13", 7, Monde::AUSSITOT, 0, true},
    {17, "STORY_14", 8, Monde::ARRIVEE, 0, true}, {18, "STORY_15", 8, Monde::AUSSITOT, 0, true}, {19, "STORY_16", 8, Monde::AUSSITOT, 0, true},
    {20, "STORY_17", 9, Monde::POINTS, 600, true}, {22, "STORY_19", 9, Monde::LISTE_FINIE, 0, true}, {25, "STORY_22", 10, Monde::ARRIVEE, 0, true},
    {30, "STORY_27", 11, Monde::ARRIVEE, 0, true}, {31, "STORY_28", 11, Monde::AUSSITOT, 0, true}, {32, "STORY_29", 12, Monde::ARRIVEE, 0, true},
    {33, "STORY_30", 12, Monde::AUSSITOT, 0, true}, {35, "STORY_32", 13, Monde::AUSSITOT, 0, true}, {36, "STORY_33", 13, Monde::AUSSITOT, 0, true},
    {37, "STORY_34", 13, Monde::AUSSITOT, 0, true}, {38, "STORY_35", 14, Monde::ARRIVEE, 0, true}, {39, "STORY_36", 14, Monde::AUSSITOT, 0, true},
    {40, "STORY_37", 14, Monde::AUSSITOT, 0, true}, {41, "STORY_38", 14, Monde::AUSSITOT, 0, true}};

struct Rendez { int numero; V3 ou; float rayon; const char* nom; };
const Rendez RENDEZ_VOUS[] = {{0, {771, 87, 39}, 2, "DAILY BUGLE"}, {1, {-256, 1, -757}, 5, "PIZZERIA"}, {2, {-660, 1, 157}, 15, "EGOUTS"}, {3, {1321, 13, -25}, 10, "CHEZ PETER"},
    {4, {1566, 2, 361}, 2, "CHEZ MARY JANE"}, {5, {-222, 1, -473}, 3, "MAGASIN"}, {6, {-805, 33, -323}, 60, "CHEZ OCTAVIUS"}, {8, {-715, 1, 439}, 60, "TANTE MAY"}, {9, {-664, 1, -227}, 10, "STADE"}};

// Les tâches de chaque chapitre, telles que CITY les écrit : délits, photos, points, lieu (-1 : aucun), achats.
struct Taches { float delits, photos, points, lieu, achats; };
const Taches TACHES[17] = {{0, 0, 0, -1, 0}, {1, 0, 0, -1, 1}, {0, 0, 2000, 1, 0}, {0, 0, 3000, 0, 1}, {0, 0, 2000, 6, 1}, {0, 5, 2000, 4, 1}, {0, 0, 3000, 0, 0}, {0, 0, 3000, 6, 1}, {0, 0, 0, 0, 0},
    {0, 0, 3000, -1, 1}, {0, 0, 4000, 8, 0}, {0, 0, 4000, 3, 0}, {0, 0, 4000, 0, 0}, {0, 0, 3000, -1, 0}, {0, 0, 0, 3, 0}, {0, 0, 50000, -1, 0}, {0, 0, 0, -1, 0}};

const Etape* etape(int n) { for (const Etape& e : ETAPES) if (e.numero == n) return &e; return nullptr; }
}  // namespace

void Monde::ecrire_partagee(int genre, uint32_t place, float v) {
    Octets& o = machine.partage(genre);
    if (place + 4 <= o.size()) std::memcpy(&o[place], &v, 4);
}

float Monde::tache(uint32_t place) const { const int l = int(machine.partagee(1, SV_LISTE)); return l >= 0 && l < 17 ? machine.partagee(1, place + uint32_t(l) * 4) : 0; }

void Monde::regler_heure(float s) {
    heure = s;
    ecrire_partagee(1, SV_HEURE, s);
}

// Ce qu'il reste à faire dans la liste du chapitre. L'achat demandé se voit à ce que le joueur possède, comme les guetteurs du script.
bool Monde::liste_finie() const {
    const float lieu = tache(SV_A_LIEU);
    return machine.partagee(1, SV_DELITS) >= tache(SV_A_DELITS) && machine.partagee(1, SV_PHOTOS) >= tache(SV_A_PHOTOS) &&
           machine.partagee(1, SV_POINTS) >= tache(SV_A_POINTS) && (tache(SV_A_ACHATS) < 1 || magasin.tache_faite(int(machine.partagee(1, SV_LISTE)))) && (lieu < 0 || machine.partagee(1, SV_LIEU) >= 1);
}

bool Monde::rendez_vous(V3& ou, std::string& nom) const {
    if (!histoire_active || conte_.phase != REPOS || machine.partagee(1, SV_LIEU) >= 1) return false;
    const float n = tache(SV_A_LIEU);
    for (const Rendez& r : RENDEZ_VOUS) if (float(r.numero) == n) { ou = r.ou; nom = r.nom; return true; }
    return false;
}

std::string Monde::achat_attendu() const {
    const int l = int(machine.partagee(1, SV_LISTE));
    if (!histoire_active || conte_.phase != REPOS || tache(SV_A_ACHATS) < 1 || magasin.tache_faite(l)) return "";
    return texte(magasin.articles()[size_t(magasin.tache(l))].nom);
}

std::string Monde::objectif() const {
    if (!histoire_active || conte_.phase != REPOS) return "";
    V3 ou;
    std::string s, nom;
    auto ligne = [&](const std::string& x) { s += (s.empty() ? "" : "\n") + x; };
    const float d = tache(SV_A_DELITS), p = tache(SV_A_POINTS), f = tache(SV_A_PHOTOS);
    auto compte = [&](const char* t, uint32_t ici, float but) { if (but > 0) ligne(std::string(t) + " : " + std::to_string(int(std::min(but, machine.partagee(1, ici)))) + "/" + std::to_string(int(but))); };
    compte("DELITS", SV_DELITS, d);
    compte("POINTS", SV_POINTS, p);
    compte("PHOTOS", SV_PHOTOS, f);
    if (rendez_vous(ou, nom)) ligne("REJOINDRE : " + nom);
    if (const std::string a = achat_attendu(); !a.empty()) ligne("MAGASIN : " + a);
    return s;
}

std::map<std::string, std::string> Monde::distribution() const {
    std::map<std::string, std::string> q{{"HERO", heros_montre ? "SPIDERMAN" : ""}};         // sans modèle : hors de la scène
    for (const auto& e : entites_) if (!e.second.nom.empty() && e.second.script == conte_.script) q[e.second.nom] = e.second.modele + (e.second.variante ? "#" + std::to_string(e.second.variante) : "");      // « PED_FEM_NORM#5 » : ses habits
    return q;
}

bool Monde::position_gardee(V3& p) const {
    p = {machine.partagee(1, 0x64), machine.partagee(1, 0x68), machine.partagee(1, 0x6C)};
    return std::isfinite(p.x + p.y + p.z) && scal(p, p) > 1;
}

int Monde::prochaine_mission() const { return int(machine.partagee(1, SV_PROCHAINE)); }
int Monde::chapitre() const { return int(machine.partagee(1, SV_LISTE)) + 1; }

void Monde::commencer_histoire(Archive& a) {
    const auto tenu = a.partage("CITY");
    if (!tenu) return;
    const Paquet& p = *tenu;
    std::vector<CasMission> l;
    if (const Ressource* r = p.trouver("CITY", R_MISSIONS)) if (lire_missions(p.vue(*r), l))
        for (CasMission& c : l) { const int n = numero_histoire(c); if (n >= 0) histoire_[n] = std::move(c); }
    poser_taches();
}

void Monde::poser_taches() {
    for (uint32_t i = 0; i < 17; i++) {
        const Taches& t = TACHES[i];
        const std::pair<uint32_t, float> v[] = {{SV_A_DELITS, t.delits}, {SV_A_PHOTOS, t.photos}, {SV_A_POINTS, t.points}, {SV_A_LIEU, t.lieu}, {SV_A_ACHATS, t.achats}};
        for (const auto& x : v) ecrire_partagee(1, x.first + i * 4, x.second);
    }
    magasin.reprendre();
}

bool Monde::lancer_histoire(int n) {
    const Etape* e = etape(n);
    if (!e || conte_.phase != REPOS) return false;
    if (phase_ != REPOS) finir_delit();
    if (defi_ >= 0) abandonner();
    conte_ = Conte();
    heros_montre = true;
    consigne.clear();
    suivis_avant_ = SUIVI + prochain_;
    conte_.numero = n;
    conte_.script = e->script;
    if (pieds_.y > -300) avant_mission_ = pieds_;
    conte_.paquet = std::string("PK_") + e->script;
    auto c = histoire_.find(n);
    if (c != histoire_.end()) conte_.cas = c->second;
    if (combat) coulisses.voyous = combat->modeles();
    coulisses.demander(conte_.paquet, true);
    conte_.phase = PREPARE;
    return true;
}

bool Monde::lancer_arene(int genre, int rang) {
    static const struct { const char* nom; int nombre; } SORTES[3] = {{"TIMED_ARENA_0", 5}, {"BOSS_ARENA_0", 8}, {"ENDURANCE_ARENA_0", 4}};
    if (genre < 0 || genre > 2 || rang < 0 || rang >= SORTES[genre].nombre || conte_.phase != REPOS) return false;
    if (phase_ != REPOS) finir_delit();
    if (defi_ >= 0) abandonner();
    conte_ = Conte();
    heros_montre = true;
    consigne.clear();
    suivis_avant_ = SUIVI + prochain_;
    conte_.numero = ARENES + genre * 10 + rang;
    conte_.script = SORTES[genre].nom + std::to_string(rang);
    conte_.paquet = "PK_" + conte_.script;
    if (combat) coulisses.voyous = combat->modeles();
    coulisses.demander(conte_.paquet, true);
    conte_.phase = PREPARE;
    return true;
}

bool Monde::mission_a_l_essai() const {
    const Etape* e = conte_.phase == EN_COURS ? etape(conte_.numero) : nullptr;
    // Finies au banc seulement : on garde de quoi les passer tant que la console ne les a pas confirmées.
    static const std::set<int> RECENTES{13, 15, 17, 19, 20, 25, 40};
    return e && (!e->jouable || RECENTES.count(e->numero));
}

void Monde::passer_mission() {
    if (conte_.phase != EN_COURS || dans_l_arene()) return;
    const Etape* e = etape(conte_.numero);
    const Etape* suivante = e && e + 1 < std::end(ETAPES) ? e + 1 : nullptr;
    conte_.rate = false;
    scene.clear(); film.clear(); plans_.clear(); plans_scene.clear();
    finir_histoire();
    ecrire_partagee(1, SV_PROCHAINE, suivante ? float(suivante->numero) : 42.f);
    voile = voile_but = 0;
    salles_voulues.clear(); costume.clear(); reglages.clear();
    if (norme(avant_mission_) > 1) { transport_ou = avant_mission_; transport = true; apres_transport_ = 5; }
    annonce = "MISSION PASSEE";
    conte_.attente = 4;
    a_garder = true;
}

// Vrai jusqu'à la fin de l'apprentissage, et quand la mission suivante va partir d'elle-même.
bool Monde::debut_du_jeu() const {
    const int n = prochaine_mission();
    const Etape* e = etape(n);
    return n < 4 || (e && e->jouable && e->depart == AUSSITOT && conte_.phase == REPOS);
}

void Monde::finir_histoire() {
    const bool rate = conte_.rate;
    const int n = conte_.numero;
    eteindre(conte_.script);
    coulisses.vider();
    cordes_.clear(); os_.clear(); oublier_depuis(suivis_avant_ - SUIVI);
    cible_ = 0;
    consigne.clear(); invite.clear();
    fige = false;
    voile_but = 0; voile_vite = 0.5f;
    ecrire_partagee(0, GV_ETAT, 0);
    ecrire_partagee(1, SV_EN_MISSION, 0);
    ecrire_partagee(0, GV_DELITS, 1);
    if (combat) { combat->scripte = false; combat->sorte = -1; combat->oublier(); }
    chrono = Chrono(); compteurs[0] = compteurs[1] = Compteur(); marques_visibles = coups_visibles = false;
    // Dans un intérieur, son script reste maître du costume et de la sortie.
    if (!terrain || !terrain->dans_une_salle(pieds_)) { salles_voulues.clear(); costume.clear(); reglages.clear(); }
    geste_heros = GesteHeros();
    rythme = 1;
    conte_ = Conte();
    heros_montre = true;
    poursuite = -1;
    bilan.attendu = !rate && n > 0 && n < ARENES;
    bilan.avant = points;
    // Le script a noté son dernier point de passage : on y revient tout seul, au lieu de rejouer la mission depuis son repère.
    reprise_ = machine.partagee(0, GV_REPRISE);
    reprise_de_ = rate && n < ARENES && reprise_ > 0 ? n : -1;
    conte_.attente = rate ? reprise_de_ >= 0 ? 3.f : 6.f : 2.f;
    if (rate) annonce = reprise_de_ >= 0 ? "MISSION RATEE. REPRISE AU DERNIER POINT DE PASSAGE" : "MISSION RATEE";
    else { ecrire_partagee(0, GV_REPRISE, 0); a_garder = true; }
    (void)n;
}

bool Monde::objectif(V3& ou) const {
    if (conte_.phase != EN_COURS) return false;
    if (conte_.script == "TUTORIAL_00") {                    // le repère posé sur un toit, après le premier saut
        for (const auto& e : entites_) if (e.second.nom == "GO_TO_HERE" && e.second.visible) { ou = e.second.p; return true; }
        return false;
    }
    if (conte_.script != "TUTORIAL_01") return false;
    if (combat && combat->restants()) { ou = combat->centre(); return norme(ou - pieds_) > 15; }
    const uint32_t n = cible_ && entites_.count(cible_) ? cible_ : fuyard_;
    if (n) ou = position(n);
    return n != 0;
}

// Au deuxième apprentissage, le jeu ne guide que par la voix : on l'écrit.
void Monde::annoncer_chapitre(int n) {
    bandeau = Bandeau();
    if (n < 1 || n > 17) return;
    bandeau.chapitre = n;
    bandeau.titre = texte(450 + n);
    if (n <= 2) bandeau.taches[0] = texte(n == 1 ? 470 : 472);
    else {
        const std::string o = objectif();
        for (size_t d = 0, k = 0; d < o.size() && k < 2; k++) { const size_t f = std::min(o.find('\n', d), o.size()); bandeau.taches[k] = o.substr(d, f - d); d = f + 1; }
    }
}

void Monde::conseiller(float dt) {
    if (bandeau.chapitre && (bandeau.t += dt) > BANDEAU) bandeau = Bandeau();
    if (annonce != annoncee_) { annoncee_ = annonce; annonce_reste_ = 6; }
    else if (!annonce.empty() && (annonce_reste_ -= dt) <= 0) annonce.clear();
    conseil.clear();
    poursuite_depuis_ = poursuite < 0 ? 0 : poursuite_depuis_ + dt;
    if (poursuite >= 0 && (poursuite_depuis_ < 9 || poursuite > 0.75f)) { conseil = poursuite > 0.75f ? "L'ECART SE CREUSE ! RAPPROCHE-TOI" : "SUIS LA FLECHE BLANCHE SANS TE LAISSER DISTANCER"; return; }
    if (V3 etape; defi_ >= 0 && !defi_fini_ && cible(etape)) {        // une course : où aller, que le temps est passé, et la fin si l'on s'en va
        if (chrono.visible && dit_course_ == 0) { dit_course_ = 1; annonce = "SUIS LE SYMBOLE BLEU JUSQU'A CHAQUE ETAPE"; }
        if (dit_course_ == 1 && defi_objectif() > 0 && chrono.t > defi_objectif()) { dit_course_ = 2; annonce = "TEMPS DEPASSE. TERMINE, OU START : ABANDONNER LE DEFI"; }
        if (etape_vue_ != cible_) { etape_vue_ = cible_; etape_d_ = norme(etape - pieds_); }
        egare_ = norme(etape - pieds_) > std::max(260.f, etape_d_ + 150) || (dit_course_ == 2 && chrono.t > 3 * defi_objectif() + 60) ? egare_ + dt : 0;
        if (egare_ > 4) { abandonner(); annonce = "COURSE ABANDONNEE"; egare_ = 0; }
    } else if (defi_ < 0) { egare_ = 0; dit_course_ = 0; }
    if (V3 la; conte_.script == "TUTORIAL_00" && objectif(la)) { conseil = pieds_.y < la.y - 6 ? "GRIMPE AUX MURS JUSQU'AU REPERE, TOUT EN HAUT DE L'IMMEUBLE" : "MARCHE JUSQU'AU REPERE LUMINEUX"; return; }
    if (conte_.phase != EN_COURS || conte_.script != "TUTORIAL_01") { balance_ = sur_le_toit_ = 0; derniere_.clear(); bagarre_ = false; fuyard_ = 0; return; }
    if (combat && combat->restants()) bagarre_ = true;
    if (!consigne.empty()) derniere_ = consigne;
    if (etat_ == Joueur::FIL || balance_ > 1) balance_ += dt;
    if (balance_ > 12 && balance_ < 13) consigne.clear();            // il sait se balancer : la consigne s'efface
    sur_le_toit_ = pieds_.y > 120 && (etat_ == Joueur::SOL || etat_ == Joueur::MUR) ? sur_le_toit_ + dt : 0;
    fuyard_ = 0;
    if (balance_ > 14 && !bagarre_) for (const auto& i : entites_) if (i.second.script == conte_.script && vehicules.trouver(i.first)) { fuyard_ = i.first; break; }
    if (V3 ou; objectif(ou)) conseil = combat && combat->restants() ? "REJOINS LA BAGARRE. " T_CARRE " POUR FRAPPER, " T_ROND " POUR ESQUIVER" : "RATTRAPE LA VOITURE : SUIS LE SYMBOLE BLEU";
    else if (sur_le_toit_ > 5 && consigne.empty()) conseil = balancement_facile ? "SAUTE DANS LE VIDE, PUIS GARDE R ENFONCEE POUR TE BALANCER" : "SAUTE DANS LE VIDE, PUIS APPUIE SUR R. " T_CROIX " POUR LACHER LA TOILE";
    else if (consigne.empty() && bagarre_ && !derniere_.empty()) conseil = derniere_;          // la bagarre est finie : ce que le jeu attend encore de lui
    else if (balance_ > 14 && !(combat && combat->restants())) conseil = "BALANCE-TOI DANS LA VILLE EN ATTENDANT LA SUITE";
}

void Monde::conter(float dt) {
    for (auto i = salles_attendues.begin(); i != salles_attendues.end();) { if (!salles_voulues.count(i->first)) i = salles_attendues.erase(i); else { i->second += dt; ++i; } }
    for (const std::string& s : salles_voulues) if (!poses_.count(s)) salles_attendues.emplace(s, 0.f);
    voile += voile_vite > 0 ? std::max(-dt / voile_vite, std::min(dt / voile_vite, voile_but - voile)) : voile_but - voile;
    const float avant = heure, butee = machine.partagee(1, SV_BUTEE);
    if (!jour_file() || !scene.empty()) heure += dt * allure_jour_;           // en accéléré, le soleil attend que la scène commence
    if (machine.partagee(1, SV_BUTEE_LA) != 0 && allure_jour_ < 100 && avant <= butee && heure > butee) heure = butee;       // une mission retient le jour
    if (heure >= 86400) heure -= 86400;
    ecrire_partagee(1, SV_HEURE, heure);
    if (conte_.phase == PREPARE) {
        conte_.attente += dt;
        const Coulisses::Colis* c = coulisses.colis(conte_.paquet);
        if (!c && (conte_.attente < 30 || (coulisses.en_attente(conte_.paquet) && conte_.attente < 180))) return;      // la carte mémoire peut être occupée par la ville
        const Ressource* r = c && c->paquet ? c->paquet->trouver(conte_.script, R_SCRIPT) : nullptr;
        if (!r) { conte_.phase = REPOS; coulisses.rendre(conte_.paquet); conte_.attente = 10; return; }
        for (const Ressource& x : c->paquet->ressources) if (x.type == R_MODELE && !x.nom.compare(0, 4, "ITM_") && !gabarits_.count(x.nom)) gabarit(*c->paquet, x.nom);
        if (attaches_.count("ITM_MARKDEST") == 0) if (const Ressource* q = c->paquet->trouver("ITM_MARKDEST", R_SCRIPT)) if (machine.charger("ITM_MARKDEST", c->paquet->vue(*q))) attaches_.insert("ITM_MARKDEST");      // la colonne du but : sa teinte, son anneau qui tourne
        ecrire_partagee(0, GV_REPRISE, conte_.reprise);
        ecrire_partagee(0, GV_ETAT, dans_l_arene() ? 1.f : conte_.script[0] == 'T' ? 11.f : 8.f);
        for (uint32_t p = GV_ARENE; p <= GV_ARENE + 12; p += 4) ecrire_partagee(0, p, 0);
        if (combat) { combat->apprendre(c->mouvements); combat->oublier(); combat->scripte = true; }
        if (!machine.charger(conte_.script, c->paquet->vue(*r))) { conte_.fini = true; }
        conte_.phase = EN_COURS;
        if (conte_.reprise <= 0) bilan.temps = 0;
        if (conte_.numero == 1) annoncer_chapitre(1);
    } else if (conte_.phase == EN_COURS) {
        bilan.temps += dt;
        if (conte_.fini || conte_.rate || !machine.charge(conte_.script)) finir_histoire();
    } else if (machine.partagee(0, GV_ARENE) == 1 && machine.partagee(0, GV_ETAT) == 0) {       // le héros a frappé l'interrupteur d'une épreuve
        // 3F8 : au temps, 3FC : d'endurance, 400 : contre un chef ; 404 : son rang
        const int g = machine.partagee(0, GV_ARENE + 4) == 1 ? 0 : machine.partagee(0, GV_ARENE + 8) == 1 ? 2 : machine.partagee(0, GV_ARENE + 12) == 1 ? 1 : -1;
        if (!lancer_arene(g, int(machine.partagee(0, GV_ARENE + 16)))) ecrire_partagee(0, GV_ARENE, 0);
    } else if (histoire_active && phase_ != EN_COURS && defi_ < 0) {
        if (conte_.attente > 0) {
            conte_.attente -= dt;
            if (bilan.attendu && conte_.attente < 0.7f) {       // le script a eu le temps de donner sa récompense
                bilan.attendu = false; bilan.pret = true;
                bilan.gain = points > bilan.avant ? points - bilan.avant : gain_reste > 2 ? gain : 0;
            }
            return;
        }
        if (reprise_de_ >= 0) {
            const int n = reprise_de_;
            reprise_de_ = -1;
            if (n == prochaine_mission() && lancer_histoire(n)) { conte_.reprise = reprise_; return; }
        }
        const Etape* e = etape(prochaine_mission());
        if (!e) return;
        V3 ou;
        std::string nom;
        if (rendez_vous(ou, nom)) for (const Rendez& r : RENDEZ_VOUS) if (nom == r.nom && norme(pieds_ - r.ou) < std::max(4.f, r.rayon)) {
            // À la pizzeria, la visite compte après une première livraison, réussie ou non : sinon la mission suivante partait aussitôt
            // et l'on ne livrait jamais rien. Si l'anneau de la livraison manque, on ne bloque pas l'histoire.
            if (r.numero != 1) { ecrire_partagee(1, SV_LIEU, 1); annonce = nom; continue; }
            if (delit_en_cours() || (combat && combat->restants())) pizzeria_ = 0;                // pendant un événement le marqueur est éteint : on attend
            else if (invite.empty() && (pizzeria_ += dt) > 20) { ecrire_partagee(1, SV_LIEU, 1); pizzeria_ = 0; }
            else if (!invite.empty()) pizzeria_ = 0;
        }
        if (e->liste > int(machine.partagee(1, SV_LISTE))) {          // la suite est au chapitre d'après : finir d'abord celui-ci
            if (!liste_finie()) { magasin.guider(); return; }
            ecrire_partagee(1, SV_LISTE, float(int(machine.partagee(1, SV_LISTE)) + 1));
            for (uint32_t p = SV_DEBUT_COMPTES; p <= SV_POINTS; p += 4) ecrire_partagee(1, p, 0);
            magasin.nouveau_chapitre(int(machine.partagee(1, SV_LISTE)));
            annoncer_chapitre(chapitre());
            a_garder = true;
            return;
        }
        bool part = false;
        switch (e->depart) {
        case AUSSITOT: part = true; break;
        case HEURE: part = heure >= e->valeur; break;
        // Dans le jeu on passe d'abord à la pizzeria : sans cela, des points gagnés en route envoyaient ailleurs sans l'avoir faite.
        case POINTS: part = machine.partagee(1, SV_POINTS) >= e->valeur && (tache(SV_A_LIEU) < 0 || machine.partagee(1, SV_LIEU) >= 1); break;
        case LISTE_FINIE: part = liste_finie(); break;
        case ARRIVEE: part = machine.partagee(1, SV_LIEU) >= 1; break;
        }
        if (!part) return;
        if (lancer_histoire(e->numero) && !e->jouable) annonce = "MISSION A L'ESSAI : SI ELLE SE BLOQUE, START PUIS PASSER LA MISSION";
    }
}

}  // namespace sm2
