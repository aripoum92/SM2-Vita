// La rue vue par les scripts : passagers des véhicules, Spider-Man accroché à une voiture, personnes portées.
#include "police.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cstring>

namespace sm2 {

Vehicule* Monde::piece_auto(uint32_t n, std::string& nom) {
    if (n >> 24 != PIECE >> 24) return nullptr;
    Vehicule* v = vehicules.trouver(ENTITE + (n >> 6 & 0x3FFFF));
    if (!v || (n & 63) >= noms_pieces_.size()) return nullptr;
    nom = noms_pieces_[n & 63];
    return v;
}

// Une pièce se désigne par son nom, même avant l'arrivée du modèle.
uint32_t Monde::nommer_piece(uint32_t entite, const std::string& nom) {
    size_t k = 0;
    while (k < noms_pieces_.size() && noms_pieces_[k] != nom) k++;
    if (k == noms_pieces_.size()) { if (k >= 64) return 0; noms_pieces_.push_back(nom); }
    return PIECE | (entite & 0x3FFFF) << 6 | uint32_t(k);
}

V3 Monde::place_piece(uint32_t n) const {
    const Vehicule* v = vehicules.trouver(ENTITE + (n >> 6 & 0x3FFFF));
    if (!v) {                                             // un repère nommé d'un objet du décor
        auto e = entites_.find(ENTITE + (n >> 6 & 0x3FFFF));
        if (e == entites_.end() || (n & 63) >= noms_pieces_.size()) return {};
        auto c = e->second.champs.find(noms_pieces_[n & 63]);
        return c != e->second.champs.end() ? c->second : e->second.p;
    }
    const int k = v->gabarit && (n & 63) < noms_pieces_.size() ? v->gabarit->piece(noms_pieces_[n & 63]) : -1;
    const V3 q = k >= 0 ? v->gabarit->pieces[size_t(k)].p : V3{0, 1, 0};
    return v->p + v->droite() * q.x + V3{0, q.y, 0} + v->dir * q.z;
}

// Un point d'un objet ou d'une de ses parties, l'objet tournant avec sa direction.
V3 Monde::place_sur(uint32_t n, V3 v) const {
    const uint32_t o = n >> 24 == PARTIE >> 24 ? ENTITE + (n >> 5 & 0x7FFFF) : n;
    auto i = entites_.find(o);
    if (i != entites_.end() && i->second.gabarit) {
        const Entite& e = i->second;
        float s = std::sin(e.tour), c = std::cos(e.tour);
        if (scal(e.avant, e.avant) > 0.1f) { const V3 a = unite(V3{e.avant.x, 0, e.avant.z}); s = a.x; c = a.z; }
        return position(n) + V3{v.x * c + v.z * s, v.y, v.z * c - v.x * s};
    }
    return position(n) + tourner(n, v);
}

// Une partie d'un objet : sa place dans l'objet, déplacée ou non par le script, puis dans la ville.
V3 Monde::point_partie(uint32_t n, bool locale) const {
    auto i = entites_.find(ENTITE + (n >> 5 & 0x7FFFF));
    const size_t k = n & 31;
    if (i == entites_.end() || k >= i->second.parties.size()) return {};
    const Entite& e = i->second;
    if (e.decor) { const M4 m = locale ? e.parties[k].locale : place_partie(n); return {m.m[3][0], m.m[3][1], m.m[3][2]}; }
    if (!e.gabarit) return position(i->first);
    const V3 v = (e.gabarit->parties[k].place + e.parties[k].ecart) * e.echelle;
    if (locale) return v;
    float s = std::sin(e.tour), c = std::cos(e.tour);
    if (scal(e.avant, e.avant) > 0.1f) { const V3 a = unite(V3{e.avant.x, 0, e.avant.z}); s = a.x; c = a.z; }
    return position(i->first) + V3{v.x * c + v.z * s, v.y, v.z * c - v.x * s};
}

void Monde::plus_tard(float delai, uint32_t n, const char* signal) { retards_.push_back({delai, n, signal}); }

// ------------------------------------------------------------------ passagers

void Monde::monter(uint32_t n, uint32_t a, int place) {
    Entite* e = entite(n);
    Vehicule* v = vehicules.trouver(a);
    if (!e || !v) return;
    if (e->engage && combat) combat->retirer(n);
    e->engage = false;
    e->voiture = a;
    e->siege = std::min(Vehicule::SIEGES - 1, std::max(0, place));
    v->sieges[e->siege] = n;
    plus_tard(0.5f, n, "entity::AI_GET_IN_CAR_FINISHED");
}

void Monde::sortir(uint32_t n) {
    Entite* e = entite(n);
    if (!e || !e->voiture) return;
    if (Vehicule* v = vehicules.trouver(e->voiture)) {
        v->sieges[e->siege] = 0;
        e->p = v->portiere(e->siege) + V3{0, 1, 0};
        Impact i;
        if (terrain && terrain->collision.rayon(e->p + V3{0, 1, 0}, {0, -1, 0}, 5, i)) e->p = i.point + V3{0, 1, 0};
        if (e->acteur) { e->acteur->pieds = e->p - V3{0, 1, 0}; e->acteur->avant = v->dir; e->acteur->pose = false; e->acteur->va = false; }
        // Le geste du disque part du siège et finit debout, à côté de la portière.
        const int k = e->siege;
        e->descente = SORTIE;
        e->descente_dir = v->dir;
        e->descente_ou = e->p - V3{0, 1, 0};
        e->descente_de = v->pied_du_siege(k);
        e->descente_de.y = e->descente_ou.y;
        v->portes[k] = 0;
        if (e->acteur) {
            std::string g;
            if (e->acteur->modele)
                for (const std::string& n : {std::string("CIVSGETOUTCAR") + (k > 1 ? "R" : "F") + (k % 2 ? "PS" : "DS"), std::string("COPGETOUTCAR") + (k % 2 ? "PS" : "DS")})
                    if (g.empty() && e->acteur->modele->p.animation(n)) g = n;
            if (g.empty()) e->descente = 0;
            else { e->acteur->pieds = e->descente_de; e->acteur->pose = true; e->acteur->jouer(g, false); }
        }
        e->geste.clear();
        const float duree = e->descente;
        e->voiture = 0;
        e->va = false;
        plus_tard(std::max(0.5f, duree), n, "entity::AI_GET_OUT_OF_CAR_FINISHED");
        return;
    }
    e->voiture = 0;
    e->va = false;
    plus_tard(0.5f, n, "entity::AI_GET_OUT_OF_CAR_FINISHED");
}

// ------------------------------------------------------------------ à chaque image

// Quelqu'un descend de voiture : le geste porte le déplacement ; à la fin, on le pose où le geste l'a mené.
void Monde::descendre_de_voiture(Entite& e, Adversaire* a, float dt) {
    if (e.descente <= 0) return;
    e.descente -= dt;
    const V3 dr{e.descente_dir.z, 0, -e.descente_dir.x};
    const bool a_droite = scal(e.descente_ou - e.descente_de, dr) > 0;
    const V3 dehors = a_droite ? dr : dr * -1.f;
    if (a) {
        const bool libre = a->etat == Adversaire::GUETTE || a->etat == Adversaire::APPROCHE;
        const char* const g = a_droite ? "SORT_A_DROITE" : "SORT_A_GAUCHE";
        if (libre && e.descente > 0 && !(a->fini && a->geste == g)) {
            if (a->geste != g) a->fini = false;
            a->geste = g; a->boucle = false; a->passif = a->cale = true; a->va = false;
            a->pieds = a->sur = e.descente_de; a->avant = e.descente_dir; a->vitesse = {};
            return;
        }
        if (a->geste == g) a->geste.clear();
        a->cale = a->fini = false;
        a->pieds = a->sur = e.descente_ou;
        a->avant = dehors;
    } else if (e.acteur) {
        if (e.descente > 0 && !e.acteur->va) return;
        e.acteur->pieds = e.descente_ou; e.acteur->avant = dehors; e.acteur->pose = false;
        e.acteur->geste.clear();
    }
    e.descente = 0;
}

void Monde::rouler(float dt) {
    for (const std::string& n : coulisses.paquets()) if (const Coulisses::Colis* c = coulisses.colis(n)) for (const auto& g : c->vehicules) vehicules.gabarits.insert(g);
    vehicules.lumiere = lumiere;
    vehicules.images_communes = foule ? foule->images_voitures() : nullptr;
    if (!terrain) return;
    std::vector<uint32_t> arrives;
    vehicules.avancer(*terrain, pieds_, monture_ != 0, dt * lenteur(), arrives);
    for (const auto& x : vehicules.liste()) if (Entite* e = entite(x.first)) { e->p = x.second->centre(); if (Vehicule* v = vehicules.trouver(x.first)) v->visible = e->visible; }
    for (uint32_t n : arrives) machine.signaler(n, "entity::FINISHED_TRAFFIC_GOTO");
    std::vector<Retard> murs;
    for (size_t k = 0; k < retards_.size();) {
        if ((retards_[k].reste -= dt) > 0) { k++; continue; }
        murs.push_back(retards_[k]);
        retards_.erase(retards_.begin() + long(k));
    }
    for (const Retard& r : murs) if (entites_.count(r.entite)) machine.signaler(r.entite, r.signal);
    // Le script peut n'écouter qu'après son texte d'ouverture : on le lui redit jusqu'à ce qu'il entende.
    if (porte_) leve_ += dt;
    if (porte_ && !leve_dite_ && leve_ > 0.5f) leve_dite_ = machine.signaler(porte_, "entity::PICKED_UP") || leve_ > 20;
    aider(dt);
    recevoir();
    metro();
    // Spider-Man sur une voiture que l'on peut arrêter.
    refus_ = std::max(0.f, refus_ - dt);
    if (monture_) {
        const Vehicule* v = vehicules.trouver(monture_);
        if (!v || !v->combat) descendre();
        else if (combat && combat->coups_lances != coups_vus_) frapper_voiture();
    } else if (refus_ <= 0) {
        for (const auto& x : vehicules.liste()) {
            const Vehicule& v = *x.second;
            if (!v.combat) continue;
            for (int k = 0; k < 3 && !monture_; k++) {
                const V3 d = pieds_ - v.noeud(k);
                if (std::fabs(d.y) > 0.9f || std::hypot(d.x, d.z) > (k == 1 ? 1.7f : 1.4f)) continue;
                monture_ = x.first;
                noeud_ = k;
                machine.signaler(monture_, "entity::CAR_COMBAT_ENGAGED");
            }
        }
    }
    if (combat && !monture_ && combat->coups_lances != coups_vus_) frapper_objets();
    if (combat) coups_vus_ = combat->coups_lances;
}

// Ce que les missions donnent à casser (« BRK_... », tout objet à qui un script a donné des points de vie, ou dont un script guette
// les coups, comme les miroirs du palais des glaces) : un coup le touche à moins de 2,6 m.
void Monde::frapper_objets() {
    std::vector<uint32_t> touches;
    for (auto& i : entites_) {
        Entite& e = i.second;
        if (e.acteur || e.voyou || e.mort || !e.visible || e.intouchable || vehicules.trouver(i.first)) continue;
        const bool guette = e.decor && (machine.ecoute(i.first, "entity::DAMAGED") || machine.ecoute(i.first, "entity::DESTROYED"));
        if (e.modele.compare(0, 4, "BRK_") && !e.variables.count("HIT_POINTS") && !guette) continue;
        const V3 d = position(i.first) - pieds_ - V3{0, 1, 0};
        if (guette ? std::hypot(d.x, d.z) < 3.4f && std::fabs(d.y) < 4 : norme(d) < 2.6f) touches.push_back(i.first);
        if (guette) e.variables.emplace("HIT_POINTS", 75.f);
    }
    for (uint32_t n : touches) {
        Entite* e = entite(n);
        if (!e) continue;
        float& pv = e->variables.emplace("HIT_POINTS", 1.f).first->second;
        pv -= 25;
        const bool casse = pv <= 0;
        if (casse) e->mort = true;
        machine.signaler(n, "entity::DAMAGED");
        if (casse) machine.signaler(n, "entity::DESTROYED");
    }
}

void Monde::descendre() {
    const uint32_t n = monture_;
    if (!n) return;
    monture_ = 0;
    refus_ = 0.8f;
    machine.signaler(n, "entity::CAR_COMBAT_DISENGAGED");
}

// Un coup sur le capot, le toit ou le coffre. Le script lit HIT_POINTS et décide quand le véhicule s'arrête.
void Monde::frapper_voiture() {
    Vehicule* v = vehicules.trouver(monture_);
    Entite* e = entite(monture_);
    if (!v || !e) return;
    const float d = std::min(COUP_VOITURE, std::max(0.f, v->noeuds[noeud_]));
    v->noeuds[noeud_] -= d;
    float& pv = e->variables["HIT_POINTS"];
    pv = std::max(0.f, pv - d);
    v->v *= 0.85f;
    if (bruiteur) bruiteur->bruit("FX_CARHIT", e->p);
    const uint32_t n = monture_;
    if (d > 0) machine.signaler(n, "entity::DAMAGED");
    if (pv <= 0) machine.signaler(n, "entity::DESTROYED");
}

float Monde::jauge_vehicule() const {
    auto e = entites_.find(jauge_);
    if (!jauge_ || e == entites_.end()) return -1;
    auto a = e->second.variables.find("HIT_POINTS"), b = e->second.variables.find("MAX_HIT_POINTS");
    if (a == e->second.variables.end() || b == e->second.variables.end() || b->second <= 0) return -1;
    return std::min(1.f, std::max(0.f, (a->second - b->second * 2 / 3) / (b->second / 3)));      // il s'arrête au tiers des dégâts
}

// ------------------------------------------------------------------ un passant demande de l'aide

uint32_t Monde::placer_passant(V3 ou) {
    static const char* const QUI[] = {"PED_FEM_NORM", "PED_MALE_NORM_TEE", "PED_MALE_NORM_COAT", "PED_MALE_FAT_JACKET"};
    const uint32_t n = creer(QUI[std::rand() % 4], "PASSANT_AIDE", "AIDE");
    Entite* e = entite(n);
    e->variante = std::rand() % 40;
    e->p = ou + V3{0, 1, 0};
    if (e->acteur) { e->acteur->pieds = ou; e->acteur->pose = false; e->acteur->jouer("WAVE", true); }
    return n;
}

bool Monde::ecoute_les_passants() const {
    if (!delits_actifs || defi_ >= 0 || conte_.phase == EN_COURS || (histoire_active && chapitre() < 2)) return false;
    if (phase_ == REPOS) return true;
    if (delit_script_.compare(0, 3, "SH_") || (combat && combat->restants())) return false;
    return std::hypot(delit_cas_.ou.x - pieds_.x, delit_cas_.ou.z - pieds_.z) > 45;
}

// Le passant attend sur le trottoir le plus proche du lieu de sa mission, entre 40 et 140 m du héros.
void Monde::aider(float dt) {
    const bool libre = ecoute_les_passants();
    if (autre_.entite) {
        const bool la = entite(autre_.entite) != nullptr;
        const float d = la ? norme(position(autre_.entite) - pieds_) : 0;
        if (Entite* e = entite(autre_.entite); e && e->acteur && !e->acteur->modele && !coulisses.servi(e->modele)) coulisses.demander(e->modele);
        if (aide_.prise && la && !autre_.prise) { autre_.prise = true; if (Entite* e = entite(autre_.entite); e->acteur) { e->acteur->geste.clear(); e->acteur->flane = true; } }      // redevenu un passant comme les autres
        if (!la || d > (autre_.prise ? 60 : 190) || !delits_actifs) { if (la) supprimer(autre_.entite); autre_ = Aide(); }
        else if (d < 3 && !aide_.proche && !autre_.prise && !aide_.prise) std::swap(aide_, autre_);                 // c'est à lui qu'on parle
    } else if (libre && aide_.entite && !aide_.prise) placer_aide(autre_, aide_, dt);
    if (aide_.entite) {
        Entite* e = entite(aide_.entite);
        if (!e) { aide_ = Aide(); return; }
        const float d = norme(position(aide_.entite) - pieds_);
        if (e->acteur && !e->acteur->modele && !coulisses.servi(e->modele)) coulisses.demander(e->modele);
        if (aide_.prise) {                                // sa mission est en cours, ou finie : il s'en va
            if (phase_ == REPOS) { if (e->acteur) { e->acteur->geste.clear(); e->acteur->flane = true; } if (d > 60) { supprimer(aide_.entite); aide_ = Aide(); } }
            return;
        }
        if (d > 190 || !delits_actifs) { supprimer(aide_.entite); aide_ = Aide(); return; }
        const bool pres = libre && d < 3.5f;
        // Son paquet se lit pendant qu'on approche : la conversation commence dès qu'on appuie.
        if (libre && phase_ == REPOS && d < 40) { if (combat && !coulisses.servi("PK_" + majuscules(aide_.cas.nom))) coulisses.voyous = combat->modeles(); coulisses.demander("PK_" + majuscules(aide_.cas.nom)); }
        if (pres) { regarder(aide_.entite, pieds_); if (invite.empty() || aide_.proche) invite = T_CARRE " : " + texte(317); }
        else if (aide_.proche) invite.clear();
        aide_.proche = pres;
        return;
    }
    if (libre) placer_aide(aide_, autre_, dt);
}

void Monde::placer_aide(Aide& a, const Aide& voisin, float dt) {
    if ((a.attente -= dt) > 0) return;
    a.attente = 3;
    std::vector<const CasMission*> l;
    for (const auto& q : cas_delits_) for (const CasMission& c : q.second) {
        if (c.nom.compare(0, 3, "vm_") && c.nom.compare(0, 3, "VM_")) continue;
        const float d = std::hypot(c.ou.x - pieds_.x, c.ou.z - pieds_.z);
        const bool partout = !c.ou.x && !c.ou.z;          // l'embuscade se passe là où l'on se trouve
        if (partout ? std::rand() % 12 == 0 : d > 40 && d < (c.nom.find("BOAT") != std::string::npos || c.nom.find("boat") != std::string::npos ? 260 : 140)) l.push_back(&c);
    }
    if (l.empty()) return;
    const CasMission& c = *l[size_t(std::rand()) % l.size()];
    const V3 vers = !c.ou.x && !c.ou.z ? pieds_ + V3{avant_.x, 0, avant_.z} * 45 : c.ou;
    V3 ou;
    const bool large = majuscules(c.nom).find("BOAT") != std::string::npos;         // le bateau est au large : le témoin est sur le rivage
    float mieux = large ? 170 : !c.ou.x && !c.ou.z ? 130 : 60;
    const float loin = mieux;
    for (const auto& v : terrain->voies) if (v.second) for (const Voie& t : v.second->trottoirs) for (size_t k = 0; k + 1 < t.points.size(); k++) {
        const V3 p = (t.points[k] + t.points[k + 1]) * 0.5f;
        const float d = std::hypot(p.x - vers.x, p.z - vers.z);
        if (d < 7 || d > mieux || std::hypot(p.x - pieds_.x, p.z - pieds_.z) < 25 || (voisin.entite && norme(position(voisin.entite) - p) < 50)) continue;
        Impact i;
        const V3 oeil = pieds_ + V3{0, 1.2f, 0}, vue = p + V3{0, 1.2f, 0} - oeil;
        if (norme(vue) < 100 && !terrain->collision.rayon(oeil, vue, norme(vue), i)) continue;      // jamais sous les yeux du héros, comme dans le script
        if (terrain->collision.rayon(p + V3{0, 0.5f, 0}, {0, -1, 0}, 3, i) && i.normale.y > 0.8f) { mieux = d; ou = i.point; }
    }
    if (mieux >= loin) return;
    a.entite = placer_passant(ou);
    a.cas = c;
}

// La pizzeria et le mot de Mary Jane sont tenus par deux objets du script CITY : marqueur, bouton, annonce et lancement sont les siens. Nous ne
// faisons que les créer quand on approche. Places et conditions du mot lues dans CITY ; le chapitre où la pizzeria ouvre est un choix du portage.
namespace {
struct Accueil { const char *objet, *ouvrir, *fermer; V3 ou; uint32_t faites; int nombre, chapitre; };
constexpr Accueil ACCUEILS[] = {{"pizza_deliver_location_manager", "create_pizza_home(", "destroy_pizza_home(", {-256.25f, 0.966f, -757.35f}, 0xC4, 20, 2},
                                {"mary_jane_location_manager", "create_note(", "destroy_note(", {1566.1f, 2.17f, 360.45f}, 0xC0, 6, 5}};
constexpr uint32_t GV_PHOTOS_VOULUES = 0x440;
}  // namespace

void Monde::recevoir() {
    const bool libre = phase_ == REPOS && defi_ < 0 && conte_.phase != EN_COURS;
    // Une activité vient d'être acceptée : le délit de rue en cours lui laisse la place, sinon le héros resterait figé à l'attendre.
    if (!demandee_.empty() && phase_ != REPOS && defi_ < 0 && conte_.phase != EN_COURS) { finir_delit(); return; }
    if (!demandee_.empty() && libre) { const std::string n = demandee_; demandee_.clear(); lancer_delit(n, pieds_); return; }
    if (libre && machine.partagee(0, GV_PHOTOS_VOULUES) == 1 && machine.charge("D34I01")) { ecrire_partagee(0, GV_PHOTOS_VOULUES, 0); lancer_delit("LM_BUGLE", pieds_); return; }
    for (int k = 0; k < 2; k++) {
        const Accueil& a = ACCUEILS[k];
        const bool ici = delits_actifs && norme(a.ou - pieds_) < 150 && conte_.phase != EN_COURS && (!histoire_active || chapitre() >= a.chapitre) && machine.partagee(1, a.faites) < float(a.nombre);
        // Livraison acceptée (GV 0x450) : le repère du retour est à cet objet, il doit durer jusqu'au bout.
        const bool servi = !demandee_.empty() || (!k && machine.partagee(0, 0x450) != 0);
        if (accueil_[k] && !ici && !servi && phase_ == REPOS) { machine.appeler(accueil_[k], a.fermer, k ? std::vector<uint32_t>{} : std::vector<uint32_t>{0x3F800000}); machine.detruire(accueil_[k]); accueil_[k] = 0; }
        if (!accueil_[k] && ici && libre && (accueil_[k] = machine.instancier("CITY", a.objet, {}))) machine.appeler(accueil_[k], a.ouvrir);
    }
}

void Monde::accepter_aide() {
    if (phase_ != REPOS) finir_delit();
    if (Entite* e = entite(aide_.entite); e && e->acteur) { e->acteur->geste.clear(); regarder(aide_.entite, pieds_); }      // il baisse les bras et se tourne vers nous
    delit_cas_ = aide_.cas;
    delit_script_ = majuscules(aide_.cas.nom);
    delit_paquet_ = "PK_" + delit_script_;
    aide_.prise = true;
    aide_.proche = false;
    invite.clear();
    const uint32_t n = aide_.entite;
    std::memcpy(&machine.partage(0)[0x418], &n, 4);
    if (combat) coulisses.voyous = combat->modeles();
    coulisses.demander(delit_paquet_);
    attente_ = 0;
    phase_ = PREPARE;
    delit_avant_ = prochain_;
}

// ------------------------------------------------------------------ dans l'eau

// Les 64 sorties que le script CITY prépare : leurs places (+0x354), le numéro de leur face (+0x654) et les faces des quais (+0x228).
bool Monde::points_de_sortie(V3 pres, V3& point, V3& normale) {
    float v[3];
    if (!machine.statique("CITY", 0x354, v, 3)) return false;
    if (v[1] == 0) machine.derouler("CITY", "set_up_water_spawns()");
    float mieux = 1e30f;
    for (size_t k = 0; k < 64; k++) {
        float n = 0, f[3];
        if (!machine.statique("CITY", 0x354 + 12 * k, v, 3) || !machine.statique("CITY", 0x654 + 4 * k, &n, 1) || n < 0 || n > 24) return false;
        if (!machine.statique("CITY", 0x228 + 12 * size_t(n), f, 3)) return false;
        const V3 p{v[0], v[1], v[2]};
        if (const float d = std::hypot(p.x - pres.x, p.z - pres.z); d < mieux) { mieux = d; point = {p.x, MER - 0.2f, p.z};
            normale = unite(V3{f[0], f[1], f[2]}); }
    }
    return mieux < 1e29f;
}

bool Monde::couler(Joueur& j, Manette& p, float dt) {
    // Au tout début d'une partie le héros attend au-dessus de la mer, derrière l'écran noir : ce n'est pas une chute.
    libre_depuis = eau.phase || (scene.empty() && permis().bouger && voile < 0.1f && voile_but < 0.1f && !transport) ? libre_depuis + dt : 0;
    j.peut_couler = histoire_active && defi_ < 0 && libre_depuis > 1;
    if (j.a_l_eau && eau.phase == 0) {
        eau = Eau();
        eau.ou = {j.pieds.x, MER + 0.12f, j.pieds.z};
        eau.phase = 1;
        if (!points_de_sortie(j.pieds, eau.quai, eau.mur)) { const int n = j.repeches + 1; j.a_l_eau = false; eau.phase = 0; j.pieds.y = -3; j.repeches = n - 1; j.peut_couler = false; return false; }
        ecrire_partagee(1, 0x2364, machine.partagee(1, 0x2364) + 1);
    }
    if (!eau.phase) return false;
    eau.t += dt;
    p = Manette();
    auto paroi = [&] {                                     // le quai, là où la ville l'a vraiment
        for (const float haut : {0.6f, 1.4f, 2.4f, 3.4f}) {
            Impact i;
            if (!terrain || !terrain->collision.rayon({eau.quai.x + eau.mur.x * 2, MER + haut, eau.quai.z + eau.mur.z * 2}, eau.mur * -1.f, 5, i) || std::fabs(i.normale.y) > 0.5f) continue;
            eau.quai = i.point; eau.mur = unite(V3{i.normale.x, 0, i.normale.z});
            return true;
        }
        return false;
    };
    if (eau.phase == 1) {                                  // la gerbe, vue d'où l'on était, puis le noir
        if (eau.t > 0.9f) { voile_but = 1; voile_vite = 2.5f; }
        if (eau.t < 1.5f) return true;
        eau.phase = 2;
        if (norme(eau.quai - j.pieds) < 120 && paroi()) return true;
        transport_ou = eau.quai; transport = true; apres_transport_ = 5;       // le quai est loin : on attend sa ville
        return true;
    }
    if (eau.phase == 2) {                                  // de retour dans l'image
        paroi();
        j.sortir_de_l_eau(eau.quai, eau.mur);
        voile_but = 0; voile_vite = 1.5f;
        dire(heros_, "smaiv0" + std::to_string(40 + int(eau.ou.x * 7 + eau.ou.z * 3 + 9000) % 4));
        eau.phase = 3; eau.t = 0;
        return false;
    }
    p.y = 1;                                               // il grimpe tout seul, le temps de sortir de l'eau
    if (eau.t > 1.7f || (eau.t > 0.3f && j.etat != Joueur::MUR)) eau.phase = 0;
    return false;
}

// ------------------------------------------------------------------ porter quelqu'un

bool Monde::appuyer(const char* bouton) {
    if (!std::strcmp(bouton, porte_ ? "TRIANGLE" : "CIRCLE") && prendre_ou_poser()) return true;
    return machine.signaler(machine.ecrire("CONTROLLER_1"), std::string("script_controller::") + bouton + "_PRESSED");
}

uint32_t Monde::a_porter() const {
    uint32_t n = 0;
    auto pris = reglages.find("LOCK_CONTROLS");
    if (phase_ == EN_COURS && conte_.phase != EN_COURS && machine.partagee(0, 0x2C) != 1) return 0;
    if (fige || (pris != reglages.end() && pris->second != 0)) return 0;       // la petite scène d'ouverture n'est pas finie
    float d = etat_ == Joueur::SOL ? 2.2f : 4.5f;         // suspendu dans le vide, on l'attrape de plus loin
    for (const Fiche_& f : gens_) {
        if (!f.e) continue;
        const std::pair<uint32_t, const Entite&> e{f.n, *f.e};
        if (!e.second.portable || !e.second.acteur || !e.second.visible || e.second.voiture) continue;
        auto p = e.second.priorites.find("GRAPPLE");
        if (p != e.second.priorites.end() && p->second <= 0) continue;
        const float x = norme(e.second.acteur->pieds - pieds_);
        if (x < d) { d = x; n = e.first; }
    }
    return n;
}

bool Monde::prendre_ou_poser() {
    if (porte_) {
        auto r = reglages.find("ALLOW_PUTDOWN");
        if (etat_ != Joueur::SOL || (r != reglages.end() && r->second == 0)) return false;
        const uint32_t n = porte_;
        machine.signaler(n, "entity::BEGIN_PUT_DOWN");
        lacher();
        plus_tard(0.4f, n, "entity::PUT_DOWN");
        return true;
    }
    const uint32_t n = a_porter();
    if (!n) return false;
    porte_ = n;
    leve_ = 0;
    leve_dite_ = false;
    if (Entite* e = entite(n)) { e->acteur->va = false; e->acteur->suit = 0; e->parent = e->sur = 0; }
    machine.signaler(n, "entity::BEGIN_PICK_UP");
    return true;
}

// Il se retrouve debout, ou couché si c'est un blessé, juste devant le héros.
void Monde::lacher() {
    Entite* e = entite(porte_);
    porte_ = 0;
    if (!e || !e->acteur) return;
    V3 d{avant_.x, 0, avant_.z};
    d = scal(d, d) > 0.01f ? unite(d) : V3{0, 0, 1};
    e->acteur->pieds = pieds_ + d * 0.9f;
    e->acteur->avant = d * -1.f;
    e->acteur->haut = {0, 1, 0};
    e->acteur->pose = false;
    e->p = e->acteur->pieds + V3{0, 1, 0};
}

// Avant Joueur::avancer : saute quand on le demande, sinon le manche fait passer du coffre au toit et au capot.
void Monde::tenir(Joueur& j, Manette& m, float cap) {
    if (!monture_) return;
    const Vehicule* v = vehicules.trouver(monture_);
    if (!v || m.saut || m.toile) {
        if (v) j.vitesse = j.vitesse + v->dir * v->v;
        descendre();
        return;
    }
    if (std::fabs(m.y) < 0.4f) change_ = false;
    else if (!change_) { change_ = true; noeud_ = std::min(2, std::max(0, noeud_ + ((m.y > 0) == (scal(v->dir, V3{std::sin(cap), 0, std::cos(cap)}) > 0) ? -1 : 1))); }
    m.x = m.y = 0;
    m.course = false;
}

// Après Joueur::avancer : il reste où il est accroché.
void Monde::accrocher(Joueur& j) {
    if (Entite* e = entite(porte_)) if (e->acteur) {      // l'animation du porté est dessinée dans le repère du porteur
        const float k = std::min(1.f, leve_ * 3);
        e->acteur->pieds = e->acteur->pieds + (j.pieds - e->acteur->pieds) * k;
        e->acteur->haut = unite(j.haut);
        e->acteur->avant = unite(j.avant - e->acteur->haut * scal(j.avant, e->acteur->haut));
        e->p = j.pieds + V3{0, 1, 0};
    }
    if (!monture_) return;
    const Vehicule* v = vehicules.trouver(monture_);
    if (!v) return;
    j.pieds = v->noeud(noeud_);
    j.vitesse = {};
    j.haut = {0, 1, 0};
    j.avant = noeud_ ? v->dir : v->dir * -1.f;
    if (j.etat != Joueur::COMBAT) j.etat = Joueur::SOL;
}

}  // namespace sm2
