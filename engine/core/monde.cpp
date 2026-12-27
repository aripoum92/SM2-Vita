#include "police.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace sm2 {

namespace {

float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
constexpr float PRES = 350, OUBLI = 450;                 // un script de quartier tourne entre ces distances
const char* const COURSE = "CITY_TRICK_RACE";
constexpr int ACTEURS = 8;                               // montrés en même temps
struct SorteDelit { const char* nom; int combat; bool seul; };      // ceux dont le script tourne ; `combat` : rang dans Combat::Sorte, sinon -1
const SorteDelit DELITS[] = {
    {"SH_BALLOON_00", -1, true}, {"SH_GANG_WAR_00", Combat::GANGS, true},
    {"SH_PURSE_SNATCH_00", Combat::ARRACHE, true}, {"SH_STORE_MUG_00", Combat::COMMERCE, true}, {"SH_BREAK_IN_00", Combat::CAMBRIOLAGE, true}, {"VM_FRACAS_00", -1, false},
    {"VM_MEDICAL_00", -1, false}, {"VM_HANGER_00", -1, false}, {"VM_ROBBERY_01", -1, false}, {"VM_CARJACK_00", -1, false}, {"SH_ROAD_RAGE_00", -1, true},
    {"VM_OFFICER_ASST_00", -1, false}, {"VM_OFFICER_ASST_02", -1, false}, {"VM_AMBUSH_00", -1, false}, {"VM_SINKING_BOAT_00", -1, false},
};
constexpr uint32_t PLACE_JETONS[] = {0x81C, 0x820, 0x824, 0x828, 0x82C};       // compteurs des jetons dans les variables du jeu

// « items\entities\itm_markbonus_clone » : le modèle est ITM_MARKBONUS.
// Un effet posé par un script : des particules, ou une forme translucide.
static bool est_effet(const std::string& modele) { return !modele.compare(0, 3, "PS_") || !modele.compare(0, 3, "FX_"); }

std::string modele_de(const std::string& chemin) {
    const size_t p = chemin.find_last_of("\\/");
    std::string s = majuscules(p == std::string::npos ? chemin : chemin.substr(p + 1));
    if (s.size() > 6 && !s.compare(s.size() - 6, 6, "_CLONE")) s.resize(s.size() - 6);
    return s;
}

// Les textes nomment les gestes ; nos boutons ne sont pas ceux de la PS2.
std::string boutons(const std::string& s) {
    static const std::pair<const char*, const char*> NOMS[] = {
        {"~attack", T_CARRE}, {"~square", T_CARRE}, {"~counter", T_ROND}, {"~circle", T_ROND}, {"~triangle", T_TRIANGLE}, {"~triange", T_TRIANGLE}, {"~web", T_TRIANGLE},
        {"~jump", T_CROIX}, {"~cross", T_CROIX}, {"~swing", "R"}, {"~modifier", "L"}, {"~reflexes", T_FLECHE_HAUT}, {"~start", "START"}, {"~START", "START"}};
    std::string r;
    const bool liste = s.find("LISTE DE TACHES") != std::string::npos;
    for (size_t i = 0; i < s.size();) {
        bool trouve = false;
        if (liste && !s.compare(i, 6, "~start")) { r += "BAS (OU START)"; i += 6; continue; }
        if (s[i] == '~')
            for (const auto& n : NOMS) {
                const size_t l = std::strlen(n.first);
                if (s.compare(i, l, n.first)) continue;
                r += n.second; i += l; trouve = true;
                break;
            }
        if (!trouve && !s.compare(i, 2, "\\n")) { while (!r.empty() && r.back() == ' ') r.pop_back(); r += '\n'; i += 2; while (i < s.size() && s[i] == ' ') i++; continue; }      // « \n » écrit en toutes lettres
        if (!trouve) r += s[i++];
    }
    return r;
}

float vers_segment(V3 bas, float hauteur, V3 p) { const V3 q = p - V3{bas.x, borner(p.y, bas.y, bas.y + hauteur), bas.z}; return std::sqrt(scal(q, q)); }

}  // namespace

// ------------------------------------------------------------------ fonctions appelées par les scripts
// Les arguments sont retirés du dernier au premier.

// 0:43.21
static std::string temps(float s) {
    const int c = int(std::max(0.f, s) * 100 + 0.5f);
    char t[32];
    std::snprintf(t, sizeof t, "%d:%02d.%02d", c / 6000, c / 100 % 60, c % 100);
    return t;
}

struct NativesMonde {
    static Monde& de(void* m) { return *static_cast<Monde*>(m); }
    static bool ici(Fil& f, float duree, float dt) {      // attendre : vrai quand c'est fini
        if (!f.reprise) f.compte = 0;
        f.compte += dt;
        return f.compte >= duree && (f.reprise || duree <= 0);      // même un centième de seconde rend la main une image
    }

    static void installer(Machine& cible) {
#define N(classe, numero, ...) cible.native(classe, numero, [](Machine& m, Fil& f, void* p) -> bool { Monde& w = de(p); (void)m; (void)w; (void)f; __VA_ARGS__; return true; })
        // --- entités
        N(0, 50, { const std::string t = m.texte(f.prendre()); f.laisser(w.creer(t, "", f.prog->code.nom)); });
        N(0, 56, { f.laisser(w.creer("corde", "", f.prog->code.nom)); });
        N(0, 51, { const std::string n = m.texte(f.prendre()); const std::string t = m.texte(f.prendre()); f.laisser(w.creer(t, n, f.prog->code.nom)); });
        N(0, 71, { w.supprimer(f.prendre()); });
        N(0, 104, { f.laisser(w.par_nom(majuscules(m.texte(f.prendre())))); });
        N(0, 90, { const float v = f.nombre(); w.ouvrir_passage(f.vecteur(), v != 0); });
        N(0, 143, { f.laisser(w.heros_); });
        N(6, 54, { const uint32_t n = f.prendre(); f.laisser(n == w.marky_ && w.marky_vue_.active ? w.marky_vue_.oeil : w.position(n)); });
        N(6, 72, { const uint32_t n = f.prendre(); if (n == w.marky_) { f.laisser(w.marky_vue_.oeil); return true; } auto* e = w.entite(n); f.laisser(e ? e->p : n >> 24 == Monde::PARTIE >> 24 ? w.point_partie(n, true) : V3()); });      // par rapport à ce qui la porte
        N(6, 137, {
            V3 v = f.vecteur();
            const uint32_t n = f.prendre();
            if (n == w.marky_) { w.marky_vue_.oeil = v; w.marky_vue_.reste = 0; }
            if ((n == Monde::CAMERA || (w.marky_ && n == w.marky_)) && w.arcade_.visible) { w.arcade_.camera = true; w.arcade_.oeil = v; return true; }        // seuls les jeux d'arcade s'en servent (camera_arcade)
            if (auto* q = w.piece(n)) { q->ecart = q->ecart + v - w.point_partie(n, true); q->locale.m[3][0] = v.x; q->locale.m[3][1] = v.y; q->locale.m[3][2] = v.z; return true; }       // une partie : dans le repère de l'objet
            if (auto* e = w.entite(n)) {
                if (e->parent && (e->acteur || e->voyou)) {      // un personnage se tient debout tout seul, sauf sur un objet qui bouge
                    const Monde::Entite* o = w.entite(e->parent >> 24 == Monde::PARTIE >> 24 ? Monde::ENTITE + (e->parent >> 5 & 0x7FFFF) : e->parent);
                    e->sur = o && o->gabarit ? e->parent : 0;
                    e->place_sur = v;
                    v = w.place_sur(e->parent, v);
                    e->parent = 0;
                } else e->sur = 0;
                e->p = v;
                if (e->rail) e->rail_s = e->rail->pres(v);
                if (e->decor) for (size_t k = 0; k < e->parties.size(); k++) w.mur(*e, k, e->visible);      // ses murs le suivent : le faux plancher qu'on retire ouvre les fosses
                if (Vehicule* a = w.vehicules.trouver(e->numero)) w.vehicules.placer(*a, v);
                if (e->acteur) { e->acteur->pieds = v - V3{0, 1, 0}; e->acteur->pose = false; }
                if (e->boss) e->boss->place = true;
                if (e->engage && w.combat) if (Adversaire* a = w.combat->trouver(e->numero)) { Impact i; if (w.terrain && w.terrain->sol(v + V3{0, 1, 0}, 5, i)) a->pieds = a->sur = i.point; }
            }
        });
        N(6, 130, { const uint32_t pere = f.prendre(); const uint32_t n = f.prendre(); if (auto* e = w.entite(n)) if (pere != n) e->parent = pere; });
        N(6, 148, {                                       // un point à regarder ; de petits nombres, une direction
            const V3 v = f.vecteur(); const uint32_t n = f.prendre(); auto* e = w.entite(n);
            if (!e || (!v.x && !v.z)) return true;
            const V3 ici_ = w.position(n), d = v - ici_, a = scal(v, v) > 1.1f && std::hypot(d.x, d.z) < 60 ? d : v;
            e->tour = std::atan2(a.x, a.z);
            w.regarder(n, ici_ + unite(V3{a.x, 0, a.z}));
        });
        N(6, 33, { const float sens = f.nombre(), v = f.nombre(); const V3 a = f.vecteur(); if (auto* e = w.entite(f.prendre())) { e->axe = a; if (!e->vitesse && v) e->tour = float(e->numero % 628) * 0.01f; e->vitesse = sens > 0 ? v : 0; } });
        N(6, 147, {
            const float v = f.nombre(); const uint32_t n = f.prendre();
            std::string piece;
            if (auto* a = w.piece_auto(n, piece)) { if (v != 0) a->cachees.erase(piece); else a->cachees.insert(piece); a->refaire = true; }
            else if (n == w.heros_) w.heros_montre = v != 0;
            else if (auto* e = w.entite(n)) {
                if (e->naissant && v == 0 && f.instance && f.instance == e->instance) { e->naissant = false; return true; }      // son script le cache en naissant, avant tout le monde : déjà fait
                if (e->decor && e->visible != (v != 0)) for (size_t k = 0; k < e->parties.size(); k++) w.mur(*e, k, v != 0);
                if (v != 0 && e->partiel) { for (auto& x : e->parties) x.visible = true; e->partiel = false; e->refaire = true; }
                if (v != 0 && !e->modele.compare(0, 3, "PS_")) e->relances++;
                e->visible = v != 0;
            }
            else if (auto* q = w.piece(n)) {
                auto* tout = w.entite(Monde::ENTITE + (n >> 5 & 0x7FFFF));
                if (v != 0 && !tout->visible) { for (auto& x : tout->parties) x.visible = false; tout->visible = tout->partiel = true; }      // cacher l'objet avait caché ses parties : une seule revient
                q->visible = v != 0; tout->refaire = true;
            }
        });
        N(6, 84, { auto* e = w.entite(f.prendre()); f.laisser(e && e->visible ? 1.f : 0.f); });
        N(6, 82, { const float v = f.nombre(); const uint32_t n = f.prendre(); if (auto* e = w.entite(n)) e->variante = std::abs(int(v)); if (auto* a = w.vehicules.trouver(n)) { a->variante = std::abs(int(v)); a->refaire = true; } });
        N(6, 136, {                                       // tourné vers une direction : l'introduction, et elle seule
            const V3 v = f.vecteur();
            if (auto* e = w.entite(f.prendre())) if (scal(v, v) > 0.01f) { e->avant = unite(v); e->haut = {0, 1, 0}; e->change = true; }
        });
        N(6, 60, { f.laisser(w.devant(f.prendre())); });
        N(6, 122, { const float v = f.nombre(); if (auto* e = w.entite(f.prendre())) e->portee = v; });
        N(6, 141, { const float v = f.nombre(); if (auto* e = w.entite(f.prendre())) if (v > 0.01f && v < 100) e->echelle = v; });
        N(6, 110, { const int k = int(borner(f.nombre(), 0, 9)); const uint32_t n = f.prendre(); if (k >= 1 && k <= 5 && w.entite(n)) m.signaler(n, "entity::GENERIC_SIGNAL_" + std::to_string(k)); });
        N(6, 83, { const uint32_t n = f.prendre(); auto* e = w.entite(n); f.laisser(n == w.heros_ || (e && !e->mort) ? 1.f : 0.f); });
        N(6, 59, { const uint32_t n = f.prendre(); f.laisser(float(w.numero_quartier(w.position(n)))); });      // le numéro du quartier où il se trouve
        N(6, 69, { auto* e = w.entite(f.prendre()); f.laisser(m.ecrire(e ? e->nom : "")); });
        N(6, 124, {
            const float v = f.nombre(); const std::string n = m.texte(f.prendre()); const uint32_t h = f.prendre(); auto* e = w.entite(h);
            if (h == w.heros_ && n == "HIT_POINTS" && w.combat) w.sante = w.combat->sante = borner(v * 100 / Combat::VIE_HEROS, 0.5f, Combat::SANTE);
            if (!e) return true;
            e->variables[n] = v;
            const bool vie = n == "HIT_POINTS";
            if (!vie && n != "MAX_HIT_POINTS") return true;
            Adversaire* a = e->engage && w.combat ? w.combat->trouver(e->numero) : nullptr;
            if (a) a->vie = w.vie_de(*e);
            if (vie && e->voyou) { e->sante = borner(v / w.vie_de(*e) * 100, 0.5f, 100); if (a) a->sante = e->sante; }
        });
        N(6, 125, {
            const std::string v = m.texte(f.prendre()); const std::string n = m.texte(f.prendre()); auto* e = w.entite(f.prendre());
            if (!e) return true;
            e->chaines[n] = v;
            if (!e->voyou) return true;
            if (n == "AI_ADD_ENEMY_TEAM") e->variables["RIVAL"] = 1;
            if (n == "AI_REMOVE_ENEMY_TEAM") e->variables["RIVAL"] = 0;
        });
        N(6, 62, {
            const std::string n = m.texte(f.prendre()); const uint32_t h = f.prendre(); auto* e = w.entite(h);
            const Adversaire* a = e && e->engage && w.combat && n == "AI_CURRENT_GOAL" ? w.combat->trouver(h) : nullptr;
            if (a) f.laisser(m.ecrire(a->etat != Adversaire::ENGLUE ? "" : a->ligote ? "WEB_TRAP" : "BLINDED"));
            else f.laisser(m.ecrire(e && e->chaines.count(n) ? e->chaines[n] : ""));
        });
        N(6, 126, { const V3 v = f.vecteur(); const std::string n = m.texte(f.prendre()); if (auto* e = w.entite(f.prendre())) e->champs[n] = v; });
        N(6, 6, { const int k = int(f.nombre()); const std::string n = majuscules(m.texte(f.prendre())); if (auto* e = w.entite(f.prendre())) w.armer(*e, n, k); });      // garnir un emplacement
        N(3, 6, { f.prendre(); if (auto* e = w.entite(w.porteur(f.prendre()))) e->degaine = true; });      // dégainer
        N(6, 105, { f.nombre(); const uint32_t o = f.prendre(); if (auto* e = w.entite(f.prendre())) { e->tient = o; e->elan = {}; } });
        N(6, 101, { if (auto* e = w.entite(f.prendre())) if (e->tient) { e->p = w.position(e->numero); e->tient = 0; } });
        N(6, 86, {
            const V3 v = f.vecteur(); const uint32_t n = f.prendre(); auto* e = w.entite(n);
            if (e && est_effet(e->modele)) {                 // un faisceau vise aussi en hauteur
                const V3 d = v - w.position(n);
                if (scal(d, d) > 1e-6f) { e->avant = unite(d); e->haut = unite(vect(e->avant, unite(vect(std::fabs(e->avant.y) > 0.95f ? V3{1, 0, 0} : V3{0, 1, 0}, e->avant)))); }
                return true;
            }
            w.regarder(n, v);
        });
        N(6, 97, { const float v = f.nombre(), k = f.nombre(); if (auto* e = w.entite(f.prendre())) if (k == 0 || k == 1) e->coupe[int(k)] = v; });
        N(6, 149, {                                       // les animations à deux partagent un même repère : celui du second
            const uint32_t b = f.prendre(), a = f.prendre(); auto* e = w.entite(a);
            if (!e || a == b || (b != w.heros_ && !w.entite(b))) return true;
            const V3 la = w.position(b), d = w.devant(b);
            e->p = la;
            if (e->acteur) { e->acteur->pieds = la - V3{0, 1, 0}; e->acteur->avant = d; }
            if (Adversaire* x = e->engage && w.combat ? w.combat->trouver(a) : nullptr) { x->pieds = x->sur = la - V3{0, 1, 0}; x->avant = d; x->cale = true; x->va = false; }
        });
        // Les trois axes d'un objet, dans l'ordre : x (sa droite), y (le haut), z (devant).
        N(6, 76, { const uint32_t n = f.prendre(); if (w.de_decor(n)) { f.laisser(w.repere_de(n, {1, 0, 0})); return true; } const V3 d = w.devant(n); f.laisser(V3{d.z, 0, -d.x}); });
        N(6, 77, { const uint32_t n = f.prendre(); f.laisser(w.de_decor(n) ? w.repere_de(n, {0, 1, 0}) : V3{0, 1, 0}); });
        N(6, 78, { f.laisser(w.devant(f.prendre())); });
        N(6, 158, {                                       // tourne d'un angle autour d'un axe, en un temps donné : ici d'un coup
            const float t = f.nombre(), a = f.nombre(); const V3 axe = f.vecteur(); const uint32_t n = f.prendre(); const V3 d = w.devant(n);
            const auto* e = w.entite(n >> 24 == Monde::PARTIE >> 24 ? Monde::ENTITE + (n >> 5 & 0x7FFFF) : n);
            if (auto* x = w.entite(n); x && est_effet(x->modele)) {      // autour de son propre axe
                if (f.reprise) return w.patienter(f, t);
                if (scal(x->avant, x->avant) < 0.1f) { x->avant = {0, 0, 1}; x->haut = {0, 1, 0}; }
                const V3 z = x->avant, y = x->haut, q = vect(y, z), k = q * axe.x + y * axe.y + z * axe.z;
                auto rot = [&](V3 v) { return v * std::cos(a) - vect(k, v) * std::sin(a) + k * (scal(k, v) * (1 - std::cos(a))); };
                x->avant = unite(rot(z)); x->haut = unite(rot(y));
                return w.patienter(f, t);
            }
            if (e && e->decor) { if (!f.reprise) w.mouvoir(n, V3(), axe, a, t); return w.patienter(f, t); }
            if (!f.reprise) w.regarder(n, w.position(n) + V3{d.x * std::cos(a) + d.z * std::sin(a), 0, d.z * std::cos(a) - d.x * std::sin(a)});
            return w.patienter(f, t);
        });
        N(6, 8, { f.nombre(); const float mode = f.nombre(); const V3 v = f.vecteur(); w.aller(f.prendre(), v, mode >= 3); });
        N(6, 51, { f.nombre(); f.nombre(); const V3 v = f.vecteur(); w.aller(f.prendre(), v, true); });
        N(6, 109, { f.nombre(); const float b = f.nombre(); const std::string n = majuscules(m.texte(f.prendre())); w.jouer(f.prendre(), n, b != 0); f.laisser(0u); });
        N(0, 269, { w.costume = m.texte(f.prendre()); });
        N(6, 118, { const float v = f.nombre(); const std::string n = majuscules(m.texte(f.prendre())); const uint32_t h = f.prendre(); if (h == w.heros_) { w.reglages[n] = v; return true; } if (n == "RUN_SPEED") if (auto* a = w.vehicules.trouver(h)) a->course = borner(v, 3, 30); auto* e = w.entite(h); if (e && !e->acteur && (e->rail || !e->rail_voulu.empty()) && n == (e->modele.compare(0, 9, "ITM_TRAIN") ? "WALK_SPEED" : "RUN_SPEED")) e->rail_vitesse = v; if (e && e->acteur && n == "SPEED_MODIFIER") e->acteur->allure = borner(v, 0.2f, 3); if (auto* a = w.vehicules.trouver(h)) if (n == "SPEED_MODIFIER") a->facteur = borner(v, 0.1f, 3); });
        // --- intelligences : « SCRIPTED_X » est l'objet X du script ; follow et civilian_handler sont refaits ici
        N(6, 4, {
            const std::string script = majuscules(m.texte(f.prendre())); const std::string objet = m.texte(f.prendre()); const uint32_t e = f.prendre();
            const uint32_t ia = Monde::IA + w.prochain_++;
            Monde::Comportement c;
            c.entite = e; c.nom = majuscules(objet); c.instance = m.instancier(script, objet, {ia});
            if (c.instance) w.comportements_[ia] = c;
        });
        N(6, 115, {
            const float v = f.nombre(); const uint32_t variable = f.prendre(); const std::string c = majuscules(m.texte(f.prendre())); const uint32_t n = f.prendre();
            const std::string nom = majuscules(m.texte(variable)); auto* e = w.entite(n);
            if (n == w.heros_) { w.reglages[nom] = v; return true; }
            for (auto& k : w.comportements_) {
                if (k.second.entite != n || c != "SCRIPTED_" + k.second.nom) continue;
                if (nom == "PRIORITY_MOD") k.second.priorite = v;
                else { uint32_t bits; std::memcpy(&bits, &v, 4); m.appeler(k.second.instance, "set_num(", {m.ecrire(m.texte(variable)), bits}); }
            }
            if (e && nom == "PRIORITY_MOD") e->priorites[c] = v;
            else if (e) e->variables[c + "." + nom] = v;
            if (!e || !e->acteur) return true;
            if (c == "FOLLOW" && nom == "MAX_DIST") e->acteur->distance = v;
            if (c == "CIVILIAN_HANDLER" && nom == "PRIORITY_MOD") e->acteur->flane = v > 0;
        });
        N(6, 116, {
            const std::string v = majuscules(m.texte(f.prendre())), n = majuscules(m.texte(f.prendre())), c = majuscules(m.texte(f.prendre())); auto* e = w.entite(f.prendre());
            if (e && e->acteur && c == "FOLLOW" && n == "LEADER") for (auto& x : w.entites_) if (x.second.nom == v) e->acteur->suit = x.first;
        });
        N(3, 17, { auto c = w.comportements_.find(f.prendre()); f.laisser(c != w.comportements_.end() ? c->second.entite : 0u); });
        N(3, 31, { const int drapeaux = int(f.nombre()); f.nombre(); const std::string g = majuscules(m.texte(f.prendre())); w.jouer(w.porteur(f.prendre()), g, drapeaux & 4); f.laisser(0u); });
        N(3, 29, { f.nombre(); w.jouer(w.porteur(f.prendre()), "", false); });
        N(3, 1, { f.nombre(); f.laisser(w.geste_fini(w.porteur(f.prendre())) ? 1.f : 0.f); });
        // Suivre du regard : le héros en marche garde son cap.
        N(3, 9, { f.nombre(); const V3 v = f.vecteur(); const uint32_t e = w.porteur(f.prendre()); if (e != w.heros_ || !w.geste_heros.marche()) w.regarder(e, v); });
        N(3, 13, { const V3 v = f.vecteur(); w.regarder(w.porteur(f.prendre()), v); });
        N(3, 4, { w.arreter(w.porteur(f.prendre())); });
        N(3, 0, { f.laisser(w.en_route(w.porteur(f.prendre())) ? 0.f : 1.f); });
        N(3, 32, { f.laisser(w.en_route(w.porteur(f.prendre())) ? 0.f : 1.f); });      // arrivé, ou arrêté par un mur
        N(3, 24, { f.nombre(); const float mode = f.nombre(); const V3 v = f.vecteur(); w.aller(w.porteur(f.prendre()), v, mode >= 1); });
        N(3, 42, {                                        // a-t-il remarqué le joueur ?
            const V3 oeil = w.position(w.porteur(f.prendre())) + V3{0, 0.6f, 0}, d = w.pieds_ + V3{0, 1.5f, 0} - oeil;
            const float l = Monde::norme(d);
            Impact i;
            f.laisser(l < 14 && (l < 2 || !w.terrain || !w.terrain->collision.rayon(oeil, d, l, i)) ? 1.f : 0.f);
        });
        // --- la place où se passe la mission, la vue, l'encombrement
#include "histoire.inc"
#include "arcade.inc"
#include "decor.inc"
#include "magasin.inc"
        N(0, 43, { f.laisser(uint32_t(Monde::CAMERA)); });
        N(0, 130, { const int i = int(f.nombre()); const auto* c = w.cas(); f.laisser(c && i >= 0 && size_t(i) < c->positions.size() ? c->positions[size_t(i)] : V3()); });
        N(0, 129, { const auto* c = w.cas(); f.laisser(c ? c->ou : V3()); });
        N(0, 165, { const V3 b = f.vecteur(), a = f.vecteur(); Impact i; const V3 d = b - a; f.laisser(w.terrain && w.terrain->collision.rayon(a, d, Monde::norme(d), i) ? 0.f : 1.f); });
        N(0, 47, { f.nombre(); const V3 b = f.vecteur(), a = f.vecteur(); Impact i; const V3 d = b - a; f.laisser(w.terrain && Monde::norme(d) > 0.01f && w.terrain->collision.rayon(a, d, Monde::norme(d), i) ? 1.f : 0.f); });
        N(0, 214, { f.nombre(); const float rayon = f.nombre(); V3 v = f.vecteur(), n; f.laisser(w.terrain && w.terrain->collision.repousser(v, std::max(0.05f, rayon), n) ? 1.f : 0.f); });
        // --- paquets de personnages : les voyous sont déjà en mémoire
        N(0, 172, {
            std::string n = majuscules(m.texte(f.prendre()));
            if (n == "SW_ENDURANCE_ROUND_THREE_PACK") n = "SW_ROUND_THREE_PACK";      // absent du disque : l'autre a les mêmes personnages
            if (!n.compare(0, 5, "THUG_") || w.coulisses.servi(n)) return true;
            if (n == "MULTICAR_PACK" && w.vehicules.gabarits.count("V_MISSIONCARA")) return true;
            if (!f.reprise) { f.compte = 0; w.coulisses.demander(n); }
            f.compte += m.dt;
            if (f.compte < 10) return false;              // mieux vaut un absent qu'un script bloqué
        });
        N(0, 169, { f.prendre(); });
        // --- ce que montre le plan
        N(0, 53, { const uint32_t e = f.prendre(); const uint32_t n = Monde::SUIVI + w.prochain_++; w.suivis_[n] = {e, true, 0}; f.laisser(n); });
        N(0, 98, { const uint32_t e = f.prendre(); bool la = false; for (auto& s : w.suivis_) la = la || s.second.entite == e; f.laisser(la ? 1.f : 0.f); });
        N(0, 97, { const uint32_t e = f.prendre(); uint32_t r = 0; for (auto& s : w.suivis_) if (s.second.entite == e) r = s.first; f.laisser(r); });
        N(0, 73, { w.suivis_.erase(f.prendre()); });
        N(9, 0, { const uint32_t e = f.prendre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.entite = e; });
        N(9, 3, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.visible = v != 0; });
        // 9.3 : à l'écran ; 9.1 : sur la boussole ; 9.2 : avec sa distance ; 9.5 : décalé de ce vecteur ; 9.6 : clignote ; 9.7 : tenu au bord de la boussole
        N(9, 1, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.plan = v != 0; });
        N(9, 2, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.metres = v != 0; });
        N(9, 5, { const V3 v = f.vecteur(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) { s->second.ecart = v; s->second.pose = true; } });
        N(9, 6, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.eclair = v != 0; });
        N(9, 7, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.bord = v != 0; });
        N(9, 4, { const float v = f.nombre(); auto s = w.suivis_.find(f.prendre()); if (s != w.suivis_.end()) s->second.icone = int(v); });
        // --- une corde : entre deux points, ou entre deux choses qui bougent
        // Un tube : des points, une épaisseur, une image. Le jeu en fait des ficelles, les arcs du réacteur et les faisceaux des anneaux.
        N(18, 0, { const V3 p = f.vecteur(); if (auto* e = w.entite(f.prendre())) { if (e->fil.empty()) e->bouts[0] = p; e->bouts[1] = p; if (e->fil.size() < 16) e->fil.push_back(p); } });
        N(18, 7, { const V3 p = f.vecteur(); const int k = int(f.nombre()); if (auto* e = w.entite(f.prendre())) if (k >= 0 && size_t(k) < e->fil.size()) { e->fil[size_t(k)] = p; e->suivi = true; } });
        N(18, 24, { const V3 p = f.vecteur(); if (auto* e = w.entite(f.prendre())) { e->bouts[0] = e->p; e->bouts[1] = p; } });      // il part de sa place
        N(18, 14, { const float r = f.nombre(); if (auto* e = w.entite(f.prendre())) e->epais = r; });
        N(18, 10, { const std::string t = majuscules(m.texte(f.prendre())); if (auto* e = w.entite(f.prendre())) e->tube = t.find("LIGHTNING") != std::string::npos ? Monde::Entite::FOUDRE : t.find("BEAM") != std::string::npos ? Monde::Entite::FAISCEAU : t.find("TRAIL") != std::string::npos ? Monde::Entite::RUBAN : Monde::Entite::FICELLE; });
        N(18, 15, { f.nombre(); const V3 b = f.vecteur(), a = f.vecteur(); if (auto* e = w.entite(f.prendre())) { e->bouts[0] = a; e->bouts[1] = b; e->noeuds[0] = e->noeuds[1] = 0; } });
        N(18, 16, { f.nombre(); const uint32_t b = f.prendre(), a = f.prendre(); if (auto* e = w.entite(f.prendre())) { e->noeuds[0] = a; e->noeuds[1] = b; } });
        N(18, 2, { if (auto* e = w.entite(f.prendre())) { e->noeuds[0] = e->noeuds[1] = 0; e->bouts[0] = e->bouts[1] = V3(); } });
        // --- abonnements retirés
        N(22, 0, { const std::string n = m.texte(f.prendre()); m.desabonner(f.prendre(), n); });
        N(22, 1, { m.oublier(f.prendre()); });
        // --- déclencheurs

        N(6, 61, { const std::string n = m.texte(f.prendre()); const uint32_t h = f.prendre(); auto* e = w.entite(h); 
            if (e && e->voyou && n == "HIT_POINTS") {
                const Adversaire* a = w.combat ? w.combat->trouver(h) : nullptr;
                f.laisser(e->mort ? 0.f : (a ? a->sante : e->sante) * w.vie_de(*e) / 100);
                return true;
            }
            if (const Vehicule* a = n == "AI_REACHED_DEST" ? w.vehicules.trouver(h) : nullptr) { f.laisser(a->ordre == Vehicule::ROULE ? 0.f : 1.f); return true; }
            if (e && (e->acteur || e->voyou) && !e->boss && n == "AI_REACHED_DEST") { f.laisser(w.en_route(h) ? 0.f : 1.f); return true; }
            if (e && n.size() == 8 && !n.compare(0, 7, "SD_NUM_") && !e->variables.count(n)) {        // sa fiche : ce qu'il rapporte (2), le numéro de sa voix (5)
                const FicheVoix* x = w.voix_de(*e);
                const float v = x && n[7] >= '1' && n[7] <= '8' ? x->nombres[size_t(n[7] - '1')] : 0;
                if (v || e->voyou) { f.laisser(v ? v : n[7] == '2' ? 10.f : 0.f); return true; }
            }
            f.laisser(h == w.heros_ && n == "HIT_POINTS" ? w.sante * Combat::VIE_HEROS / 100 : h == w.heros_ && n == "MAX_HIT_POINTS" ? Combat::VIE_HEROS : e && e->variables.count(n) ? e->variables[n] : e && e->acteur && (n == "HIT_POINTS" || n == "MAX_HIT_POINTS") ? w.vie_de(*e) : 0.f); });
        // Tactiques de groupe : 0.49 en crée une, 0.181 règle un de ses nombres, 6.21 la donne à quelqu'un ; 0.180 et 0.182 choisissent la commune.
        N(0, 49, { const std::string g = m.texte(f.prendre()); if (w.combat) w.combat->tactiques[g]; });
        N(0, 181, { const float v = f.nombre(); const std::string n = m.texte(f.prendre()), g = m.texte(f.prendre()); if (w.combat) w.combat->tactiques[g].regler(n, v); });
        N(0, 180, { const int k = int(borner(f.nombre(), 0, 8)); if (w.combat) w.combat->tactique = "GLOBAL_SYSTEM_DEFAULT_" + std::to_string(k); });
        N(0, 182, { if (w.combat) w.combat->tactique = "GLOBAL_SYSTEM_DEFAULT_" + std::to_string(std::rand() % 8); });
        N(6, 21, { const std::string g = m.texte(f.prendre()); auto* e = w.entite(f.prendre()); if (e) e->chaines["GROUP_TACTIC"] = g; });
        N(6, 80, { const std::string n = m.texte(f.prendre()); f.laisser(w.partie(f.prendre(), n) ? 1.f : 0.f); });
        N(6, 154, { const float v = f.nombre(); const std::string n = m.texte(f.prendre()); Monde::Entite* e; if (auto* q = w.partie(f.prendre(), n, &e)) { if (q->visible != (v != 0)) { e->refaire = true; q->age = 0; } q->visible = v != 0; } });
        N(6, 153, {
            float c[4]; for (int k = 3; k >= 0; k--) c[k] = f.nombre();
            const std::string n = m.texte(f.prendre()); Monde::Entite* e;
            if (auto* q = w.partie(f.prendre(), n, &e)) { for (int k = 0; k < 4; k++) if (c[k] >= 0) q->couleur[k] = std::min(1.f, c[k]); q->fondu.reste = 0; e->change = true; }
        });
        // Passe à une couleur en un temps donné ; le script attend la fin. Négatif : garder la valeur.
        N(6, 163, {
            const float duree = f.nombre(); float c[4]; for (int k = 3; k >= 0; k--) c[k] = f.nombre();
            const std::string n = m.texte(f.prendre()); auto* q = w.partie(f.prendre(), n);
            if (!q) return true;
            if (!f.reprise) for (int k = 0; k < 4; k++) { q->fondu.couleur[k] = q->couleur[k]; q->fondu.cible[k] = c[k] >= 0 ? std::min(1.f, c[k]) : q->couleur[k]; q->fondu.reste = std::max(0.01f, duree); }
            if (!ici(f, duree, m.dt)) return false;
        });
        // Une partie prise à part (6.68) : couleur et taille.
        N(6, 68, {
            const std::string n = m.texte(f.prendre()); const uint32_t e = f.prendre(); uint32_t r = 0;
            auto* a = w.entite(e);
            if (w.vehicules.trouver(e) || (a && a->champs.count(majuscules(n)))) { f.laisser(w.nommer_piece(e, majuscules(n))); return true; }
            if (e == w.heros_ || (a && (a->acteur || a->voyou))) {
                size_t k = 0;
                while (k < w.os_.size() && w.os_[k] != std::make_pair(e, n)) k++;
                if (k == w.os_.size()) w.os_.push_back({e, n});
                r = Monde::OS + uint32_t(k);
            }
            if (auto* x = a) if (x->decor) for (size_t k = 0; k < x->parties.size(); k++) if (x->decor->objet.parties[k].nom == majuscules(n)) r = Monde::PARTIE | (e & 0x7FFFF) << 5 | uint32_t(k & 31);
            if (auto* x = a) if (x->gabarit) for (size_t k = 0; k < x->parties.size(); k++) if (x->gabarit->parties[k].nom == majuscules(n)) r = Monde::PARTIE | (e & 0x7FFFF) << 5 | uint32_t(k & 31);
            f.laisser(r);
        });
        N(6, 138, { const float v = std::min(1.f, std::max(0.f, f.nombre())); const uint32_t n = f.prendre(); if (auto* e = w.entite(n)) { e->opaque = v; for (auto& q : e->parties) q.couleur[3] = v; e->change = true; } if (auto* q = w.piece(n)) q->couleur[3] = v; });      // son opacité
        N(6, 139, {
            V3 c = f.vecteur(); const uint32_t n = f.prendre();
            if (std::max(c.x, std::max(c.y, c.z)) > 2) c = c * (1 / 255.f);            // les scripts disent tantôt 0 à 1, tantôt 0 à 255
            std::string piece;
            if (auto* v = w.piece_auto(n, piece)) { v->teintes[piece] = c; v->refaire = true; return true; }
            if (auto* e = w.entite(n)) { e->teinte = c; for (auto& q : e->parties) { q.couleur[0] = c.x; q.couleur[1] = c.y; q.couleur[2] = c.z; } e->change = true; }
            if (auto* q = w.piece(n)) { q->couleur[0] = c.x; q->couleur[1] = c.y; q->couleur[2] = c.z; } });
        N(6, 140, { const V3 c = f.vecteur(); const uint32_t n = f.prendre(); const float t = c.x > 0.01f && c.x < 100 ? c.x : 1; if (auto* e = w.entite(n)) { if (!e->modele.compare(0, 3, "FX_")) e->etire = c; else e->echelle = t; } if (auto* q = w.piece(n)) q->echelle = t; });
        N(6, 156, {                                        // passe à une teinte et une opacité en t secondes ; attend d'y être
            const float t = f.nombre(), a = borner(f.nombre(), 0, 1);
            const V3 c = f.vecteur();
            auto* e = w.entite(f.prendre());
            if (!e || e->parties.empty()) return true;
            if (!f.reprise) f.compte = e->parties[0].couleur[3];
            float& ici = e->parties[0].couleur[3];
            const float pas = t > 0 ? std::fabs(a - f.compte) * m.dt / t : 2;
            const float v = ici < a ? std::min(a, ici + pas) : std::max(a, ici - pas);
            for (auto& q : e->parties) { for (int k = 0; k < 3; k++) q.couleur[k] = (&c.x)[k]; q.couleur[3] = v; }
            e->change = true;
            if (v != a) return false;
        });
        N(6, 123, { const V3 h = f.vecteur(); const V3 a = f.vecteur(); if (auto* e = w.entite(f.prendre())) { e->avant = a; e->haut = h; } });
        N(6, 143, { const float v = f.nombre(); const uint32_t n = f.prendre(); if (w.phase_ == Monde::EN_COURS) { if (v != 0) w.cible_ = n; else if (w.cible_ == n) w.cible_ = 0; } });      // désigne ce qu'il faut rejoindre
        // --- le héros
        N(6, 145, { const float v = f.nombre(); if (f.prendre() == w.heros_) w.fige = v < 0.01f; });
        N(6, 150, { if (f.prendre() == w.heros_) w.fige = true; });
        N(6, 151, { if (f.prendre() == w.heros_) w.fige = false; });
        N(6, 57, { f.laisser(f.prendre()); });            // ce qui signale ses gestes : lui-même
        N(0, 241, { f.laisser(w.etat_ == Joueur::SOL ? 1.f : 0.f); });
        N(0, 242, { f.laisser(w.etat_ == Joueur::MUR ? 1.f : 0.f); });
        N(0, 246, { f.laisser(w.etat_ == Joueur::FIL ? 1.f : 0.f); });
        N(0, 247, { f.laisser(w.etat_ == Joueur::MUR && w.allure_ > 7 ? 1.f : 0.f); });
        // --- la mission en cours, prise dans la table
        N(0, 131, { f.laisser(uint32_t(Monde::MISSION)); });
        N(16, 3, { const int i = int(f.nombre()); f.prendre(); const auto* c = w.cas(); f.laisser(c && i >= 0 && size_t(i) < c->nombres.size() ? c->nombres[size_t(i)] : 0.f); });
        N(16, 7, { f.prendre(); const auto* c = w.cas(); f.laisser(c ? float(c->nombres.size()) : 0.f); });
        N(0, 133, { const int i = int(f.nombre()); const auto* c = w.cas(); f.laisser(c && i >= 0 && size_t(i) < c->reperes.size() ? uint32_t(Monde::REPERE + unsigned(i)) : 0u); });
        N(15, 0, { const auto* t = w.repere(f.prendre()); f.laisser(t ? t->p : V3()); });
        N(15, 1, { const auto* t = w.repere(f.prendre()); f.laisser(t ? t->avant : V3()); });
        N(15, 2, { const auto* t = w.repere(f.prendre()); f.laisser(t ? t->haut : V3()); });
        N(0, 237, { const float rayon = f.nombre(); const V3 v = f.vecteur(); f.laisser(Monde::norme(v - w.pieds_) < std::max(rayon, 14.f) ? 1.f : 0.f); });   // boucle faite autour de ce point ?
        N(0, 111, { f.nombre(); f.nombre(); w.demandee_ = majuscules(m.texte(f.prendre())); f.nombre(); });      // quartier, mission, cas, ? : la lance
        N(0, 287, { (f.prog->code.nom == COURSE ? w.defi_fini_ : w.conte_.phase == Monde::EN_COURS && f.prog->code.nom == w.conte_.script ? w.conte_.fini : w.delit_fini_) = true; });
        N(0, 266, { w.sortie_ = f.prendre(); f.nombre(); });
        N(0, 249, { f.laisser(1.f); });                   // montrer la prochaine étape
        N(0, 233, { const uint32_t e = f.prendre(); if (f.nombre() != 0) w.cible_ = e; else if (w.cible_ == e) w.cible_ = 0; });
        N(0, 126, { f.laisser(std::floor(f.nombre())); });
        // --- listes de points, et leur curseur (liste, rang, 0)
        N(0, 67, { const uint32_t n = Monde::VECTEURS + w.prochain_++; w.vecteurs_[n]; f.laisser(n); });
        N(33, 0, { const V3 v = f.vecteur(); auto l = w.vecteurs_.find(f.prendre()); if (l != w.vecteurs_.end() && l->second.size() < 4096) l->second.push_back(v); });
        N(33, 1, { const uint32_t l = f.prendre(); f.laisser(l); f.laisser(0u); f.laisser(0u); });
        N(33, 2, { auto l = w.vecteurs_.find(f.prendre()); if (l != w.vecteurs_.end()) l->second.clear(); });
        N(33, 5, { auto l = w.vecteurs_.find(f.prendre()); f.laisser(l != w.vecteurs_.end() ? float(l->second.size()) : 0.f); });
        N(34, 0, { f.prendre(); const uint32_t i = f.prendre(); auto l = w.vecteurs_.find(f.prendre()); f.laisser(l != w.vecteurs_.end() && i < l->second.size() ? l->second[i] : V3()); });
        N(34, 1, { const uint32_t z = f.prendre(); const uint32_t i = f.prendre(); f.laisser(i + 1); f.laisser(z); });
        // --- le chronomètre
        N(0, 141, { f.laisser(uint32_t(Monde::CHRONO)); });
        // Le chronomètre de l'écran ; les scripts nomment eux-mêmes ces fonctions (« set_count_down », « freeze », « run »...).
        N(0, 190, { const int sur = int(f.nombre()), fait = int(f.nombre()); w.compteurs[0].texte = std::to_string(fait) + "/" + std::to_string(sur); });
        N(0, 191, { const int t = int(f.nombre()); w.compteurs[0].nom = t ? w.texte(t) : std::string("JOURNALISTES SAUVES"); w.compteurs[0].visible = true; });      // le libellé ; 0.276(0) l'éteint
        N(0, 206, { w.marques[0] = int(f.nombre()); });
        N(0, 207, { w.marques[1] = int(f.nombre()); });
        N(0, 281, { w.marques_visibles = f.nombre() != 0; });
        N(0, 278, { w.coups_visibles = f.nombre() != 0; });
        N(0, 200, { w.compteurs[1].texte = std::to_string(int(f.nombre())); });
        N(0, 279, { w.compteurs[1].visible = f.nombre() != 0; });
        N(30, 0, { f.prendre(); w.chrono.rebours = true; });
        N(30, 1, { f.prendre(); w.chrono.rebours = false; });
        N(30, 2, { f.prendre(); w.chrono.marche = false; });
        N(30, 3, { f.prendre(); f.laisser(w.chrono.t); });
        N(30, 4, { f.prendre(); w.chrono.visible = false; w.chrono.gele = true; });
        N(30, 5, { f.prendre(); w.chrono.marche = true; w.chrono.gele = false; });
        N(30, 6, { const float v = f.nombre(); f.prendre(); w.chrono.t = std::max(0.f, v); if (v > w.chrono.plein || !w.chrono.marche) w.chrono.plein = w.chrono.t; });
        N(30, 7, { f.prendre(); w.chrono.visible = true; w.chrono.gele = false; });
        N(30, 8, { f.prendre(); w.chrono.teinte = 3; });
        N(30, 9, { f.prendre(); w.chrono.teinte = 0; });
        N(30, 11, { f.prendre(); w.chrono.teinte = 2; });
        N(30, 12, { f.prendre(); w.chrono.teinte = 1; });
        N(0, 38, { const float duree = f.nombre(); w.grand = w.texte(int(f.nombre())); w.grand_reste = duree; });
        N(0, 37, {                                        // temps à battre, temps obtenu
            const float t = f.nombre(); f.nombre();
            if (!f.reprise) { w.grand = "TEMPS " + temps(t); w.grand_reste = 3; }
            if (!ici(f, 2.5f, m.dt)) return false;
            f.laisser(0.f);
        });
        // --- déclencheurs
        N(0, 63, { const float r = f.nombre(); const uint32_t e = f.prendre(); const uint32_t n = Monde::DECLENCHEUR + w.prochain_++; w.declencheurs_[n] = {f.prog->code.nom, V3(), r, e, false, {}, true}; f.laisser(n); });
        N(0, 65, { const float r = f.nombre(); const V3 v = f.vecteur(); const uint32_t n = Monde::DECLENCHEUR + w.prochain_++; w.declencheurs_[n] = {f.prog->code.nom, v, r, 0, false, {}, true}; f.laisser(n); });
        N(0, 64, { const float r = f.nombre(); const V3 v = f.vecteur(); f.prendre(); const uint32_t n = Monde::DECLENCHEUR + w.prochain_++; w.declencheurs_[n] = {f.prog->code.nom, v, r, 0, false, {}, true}; f.laisser(n); });      // porte aussi un nom
        N(0, 75, { const uint32_t n = f.prendre(); if (w.declencheurs_.erase(n)) m.oublier(n); });
        N(0, 272, { f.laisser(w.declencheurs_.count(f.prendre()) ? 1.f : 0.f); });
        N(31, 7, { const float r = f.nombre(); auto d = w.declencheurs_.find(f.prendre()); if (d != w.declencheurs_.end() && r > 0) d->second.rayon = r; });
        N(31, 0, { const uint32_t e = f.prendre(); auto d = w.declencheurs_.find(f.prendre()); if (d != w.declencheurs_.end() && !d->second.zone.vide()) { const V3 q = w.position(e); f.laisser(w.dans(d->second, q, q) ? 1.f : 0.f); return true; } f.laisser(d != w.declencheurs_.end() && e && Monde::norme(w.position(e) - (d->second.entite ? w.position(d->second.entite) : d->second.p)) <= d->second.rayon ? 1.f : 0.f); });
        // --- interrupteurs : la même entité, vue autrement
        N(26, 0, { const uint32_t n = f.prendre(); f.laisser(w.allumes_.count(n) && w.allumes_[n] ? 1.f : 0.f); });
        N(26, 1, { const bool v = f.nombre() != 0; w.allumes_[f.prendre()] = v; });
        N(0, 271, { const uint32_t n = f.prendre(); if (w.piece(n) || w.entite(n)) w.interrupteurs_.insert(n); f.laisser(w.entite(n) || w.piece(n) ? n : 0u); });      // l'interrupteur d'un objet, ou d'une de ses parties
        // --- temps, hasard, lieux
        // Les pauses de la petite scène d'ouverture n'ont pas lieu d'être tant que sa caméra n'est pas reprise.
        N(0, 70, { const float s = f.nombre(); const bool scene = f.prog->code.objets[f.objet].nom == "the_matt_movie_maker_of_doom"; if (!scene && !ici(f, s, m.dt)) return false; });
        N(0, 77, { if (!ici(f, f.nombre(), m.dt)) return false; });
        N(0, 110, { const float n = f.nombre(); f.laisser(n * float(std::rand() % 10000) / 10000.f); });
        N(0, 175, { const int n = int(borner(f.nombre(), 1, 1e6f)); f.laisser(float(std::rand() % n)); });
        N(0, 105, { f.laisser(float(w.quartier(f.vecteur()))); });
        N(0, 102, { f.laisser(float(w.quartier(f.vecteur()))); });
        // Les scripts nomment les quartiers par un numéro : 34, 13401 pour D34I01, 5101 pour XA01.
        N(0, 147, { const int n = int(f.nombre()); f.laisser(!w.transport && w.la(n) ? 1.f : 0.f); });
        N(0, 164, { w.salles_voulues.erase(w.nom_salle(int(f.nombre()))); });
        N(0, 290, { const std::string n = w.nom_salle(int(f.nombre())); if (!n.empty()) w.salles_voulues.insert(n); });
        N(0, 171, { w.salles_voulues.erase(w.nom_salle(int(f.nombre()))); });
        N(0, 148, { const int n = int(f.nombre()); const V3 v = f.vecteur(); f.laisser(w.dans_quartier(v, n) ? 1.f : 0.f); });
        // --- vecteurs et textes
        N(0, 80, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(Monde::norme(a - b) * 0.999f); });      // la longueur du jeu est approchée (hypothèse) : sans ce millième, l'anneau de XG05 ne s'arrête jamais
        N(32, 9, { f.laisser(f.vecteur().x); });
        N(32, 10, { f.laisser(f.vecteur().y); });
        N(32, 11, { f.laisser(f.vecteur().z); });
        N(32, 3, { const float k = f.nombre(); f.laisser(f.vecteur() * k); });
        N(32, 4, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(a + b); });
        N(32, 5, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(a - b); });
        N(0, 142, { const std::string b = majuscules(m.texte(f.prendre())), a = majuscules(m.texte(f.prendre())); f.laisser(a.find(b) != std::string::npos ? 1.f : 0.f); });
        // --- listes d'entités
        N(0, 52, { while (w.listes_.size() > 64) w.listes_.erase(w.listes_.begin()); const uint32_t n = Monde::LISTE + w.prochain_++; w.listes_[n]; f.laisser(n); });
        N(0, 103, {                                       // y range les adversaires debout autour d'un point
            const int sorte = int(f.nombre()); const float rayon = f.nombre(); const V3 v = f.vecteur(); auto l = w.listes_.find(f.prendre());
            if (l != w.listes_.end()) l->second.clear();      // la même liste resservie à chaque essai
            if (l != w.listes_.end()) for (auto& e : w.entites_) if (e.second.voyou && !e.second.mort && Monde::norme(w.position(e.first) - v) < rayon) l->second.push_back(e.first);
            if (const auto* c = w.cas(); sorte == 1 && l != w.listes_.end() && l->second.empty() && c && !c->textes.empty() && !c->textes[0].empty() && w.phase_ == Monde::EN_COURS && Monde::norme(c->ou - v) < 5) {
                // Un objet du décor que la mission connaît par son nom (une bouche d'égout) : un repère au même endroit.
                const uint32_t n = w.creer("nullo", c->textes[0], f.prog->code.nom);
                w.entite(n)->nom = c->textes[0]; w.entite(n)->p = v; w.entite(n)->visible = false;
                l->second.push_back(n);
            }
            std::vector<Quartier::Acces> toits;               // les accès aux toits ; à défaut, quatre places sur le toit même
            if (sorte == 16) for (const auto& q : w.acces_) for (const auto& x : q.second) if (Monde::norme(x.p - v) <= rayon) toits.push_back(x);
            if (sorte == 16 && toits.empty()) toits.push_back({"TOIT", v, {v, v + V3{3.5f, 0, 0}, v - V3{3.5f, 0, 0}, v + V3{0, 0, 3.5f}}});
            if (l != w.listes_.end()) for (const Quartier::Acces& x : toits) {
                const uint32_t n = w.creer("nullo", x.nom, f.prog->code.nom); auto* e = w.entite(n);
                e->p = x.p; e->variables["SD_NUM_6"] = 1;
                for (int k = 0; k < 4; k++) e->champs["SPAWNPOINT_0" + std::to_string(k + 1)] = x.points[k] + V3{0, 1, 0};
                l->second.push_back(n);
            }
            f.laisser(0u);
        });
        N(7, 0, { const uint32_t e = f.prendre(); auto l = w.listes_.find(f.prendre()); if (l != w.listes_.end()) l->second.push_back(e); });
        N(7, 4, { const int i = int(f.nombre()); auto l = w.listes_.find(f.prendre()); f.laisser(l != w.listes_.end() && i >= 0 && size_t(i) < l->second.size() ? l->second[size_t(i)] : 0u); });
        N(7, 5, { const uint32_t e = f.prendre(); auto l = w.listes_.find(f.prendre()); if (l != w.listes_.end()) l->second.erase(std::remove(l->second.begin(), l->second.end(), e), l->second.end()); });
        N(7, 6, { auto l = w.listes_.find(f.prendre()); f.laisser(l != w.listes_.end() ? float(l->second.size()) : 0.f); });
        // --- messages
        N(0, 27, { const int total = int(f.nombre()), n = int(f.nombre()), t = int(f.nombre()); w.bonus = {int(f.nombre()), w.texte(t), n, total}; w.annonce = "JETON " + w.texte(t) + " " + std::to_string(n) + "/" + std::to_string(total); });
        N(0, 153, { w.annonce.clear(); w.bonus = Monde::Bonus(); });
        N(0, 201, { w.pizzas = int(f.nombre()); });
        N(0, 156, { w.pizzas = 0; });
        N(0, 202, { w.etat_pizzas = int(f.nombre()); });
        N(0, 28, { const int t = int(f.nombre()); const std::string b = m.texte(f.prendre()); w.invite = boutons(b) + " : " + w.texte(t); });
        N(0, 154, { w.invite.clear(); });
        // Un panneau au milieu de l'écran, jeu arrêté : 0.30 un texte, 0.32 un titre et un texte. Style 0 : OUI ou NON (0 ou 1) ; 1 : OK.
        static auto parler = [](Monde& w, Machine&, Fil& f, bool titre) {
            const int n = int(f.nombre()); if (n < 1 || n > 32) { f.laisser(0.f); return true; }
            std::vector<float> a(size_t(n), 0.f);
            for (int k = n - 1; k >= 0; k--) a[size_t(k)] = f.nombre();
            if (f.reprise) {
                if (w.dialogue.ouvert || w.bulle_reste > 0) return false;
                f.laisser(float(w.dialogue.reponse));
                return true;
            }
            w.dialogue.reponse = 0;
            const std::string t = w.composer_texte(int(a[0]), {a.begin() + std::min(n, titre ? 3 : 2), a.end()}), h = titre && n > 2 && a[2] >= 1 && a[2] < 4096 ? w.texte(int(a[2])) : "";
            if (w.dialogues) { w.dialogue.ouvert = true; w.dialogue.question = n > 1 && a[1] == 0; w.dialogue.choix = 0; w.dialogue.texte = t; w.dialogue.titre = h; }
            else { w.bulle = h.empty() ? t : h + " : " + t; w.bulle_reste = 4 + float(t.size()) / 15; }
            return false;
        };
        N(0, 30, { return parler(w, m, f, false); });
        N(0, 32, { return parler(w, m, f, true); });
        N(0, 199, { const int n = int(f.nombre()); if (n < 1 || n > 32) return true; std::vector<float> v; for (int k = 1; k < n; k++) v.insert(v.begin(), f.nombre()); w.consigne = w.composer_texte(int(f.nombre()), v); w.consigne_reste = 4; w.consigne_finie_ = false; });
        N(0, 274, { w.consigne_finie_ = true; });
        // --- partie
        N(0, 215, { const int n = int(f.nombre()); if (n >= 100) w.prix_ = n; w.points += n; w.gain = w.gain_reste > 0 ? w.gain + n : n; w.gain_reste = 5; });
        N(0, 235, { f.laisser(float(w.points)); });
        N(0, 213, { f.nombre(); w.a_garder = true; if (w.phase_ == Monde::EN_COURS && w.reussi_ < 0 && w.points - w.points_avant_ >= 100) w.reussi_ = 0; });
        N(0, 159, { f.nombre(); f.nombre(); });           // avancement de la liste de tâches du menu pause
        N(0, 208, { f.nombre(); f.nombre(); });
        // --- sons
#include "sons.inc"
#include "rue.inc"
#include "boss.inc"
#include "voix.inc"
#undef N
    }
};

// ------------------------------------------------------------------ préparation

Monde::Monde() : machine(this) {
    heros_ = machine.ecrire("HERO");
    NativesMonde::installer(machine);
}

void Monde::lire_textes(Vue v) {
    // En-tête : début des adresses, nombre de textes, début des caractères, nombre de ceux de l'histoire (rangés après ceux des menus).
    const uint32_t adresses = v.u32(0), n = v.u32(4), caracteres = v.u32(8), histoire = v.u32(12);
    if (n > 20000 || histoire > n || !v.contient(adresses, size_t(n) * 4)) return;
    textes_.clear();
    for (uint32_t i = 0; i < n; i++) textes_.push_back(v.texte(size_t(caracteres) + v.u32(adresses + i * 4), 2000));
    debut_textes_ = int(n - histoire);
}

std::string Monde::texte(int n) const {
    n += debut_textes_;
    return n >= 0 && size_t(n) < textes_.size() ? boutons(textes_[size_t(n)]) : "";
}

bool Monde::gabarit(const Paquet& p, const std::string& nom) {
    const Ressource *r = p.trouver(nom, R_MODELE), *r2 = p.trouver(nom, R_ENTITE);
    Modele m;
    if (!r || !lire_modele(nom, p.vue(*r), m)) return false;
    Compose c;
    if (r2) {
        const std::vector<Etiquette> e = lire_etiquettes(p.vue(*r2));
        for (size_t i = 0; i < e.size() && c.parties.empty(); i++) if (!lire_compose(p.vue(*r2), e, i, nullptr, c)) c.parties.clear();
    }
    if (c.parties.empty() && !lire_pieces(p, nom, c.parties)) c.parties.clear();
    Gabarit g;
    g.flotte = !nom.compare(0, 8, "ITM_BOUY") || nom == "ITM_SAILBOAT";
    std::set<std::string> poses;
    auto ajouter = [&](Morceau_& x, const Morceau& o, const M4& t) {
        const std::string tex = majuscules(o.texture);
        if (tex == "C_BANANA" || tex.find("PLACEHOLDER") != std::string::npos) return;      // cubes de l'éditeur de niveaux, matières d'attente : rien à voir en jeu
        auto deja = std::find_if(g.images.begin(), g.images.end(), [&](const auto& i) { return i.first == tex; });
        if (deja == g.images.end()) {
            const Ressource* q = p.trouver(tex, R_TEXTURE);
            if (const Ressource* l = q ? nullptr : p.trouver(tex, R_LISTE)) {        // une liste d'images : la première
                const std::string s = majuscules(p.vue(*l).texte(0, 1024));
                if (const size_t f = s.find(".TGA"); f != std::string::npos) q = p.trouver(s.substr(0, f), R_TEXTURE);
            }
            auto im = std::make_shared<Image>();
            if (q && lire_texture(p.vue(*q), *im) == Lecture::OK) { g.images.push_back({tex, im}); deja = g.images.end() - 1; }
            else if (auto c = std::find_if(communes_.begin(), communes_.end(), [&](const auto& i) { return i.first == tex; }); c != communes_.end()) { g.images.push_back(*c); deja = g.images.end() - 1; }
        }
        Lot l;
        l.texture = tex;
        const bool verre = o.programme == "smtranslucent";
        const bool ajoute = o.fusion == 3 || o.matiere.find(" add") != std::string::npos || tex.find("LAMPLITE") != std::string::npos;       // de la lumière ajoutée à l'image
        l.melange = verre ? (ajoute ? Melange::ADDITIF : Melange::TRANSPARENT) : deja != g.images.end() && deja->second->decoupee ? Melange::DECOUPE : Melange::OPAQUE;
        std::vector<V3> normales;
        if (o.sommets.size() > 65000) return;
        for (const Sommet& s : o.sommets) {
            const V3 q = t.point(s.p);
            g.rayon = std::max(g.rayon, norme(q));
            g.boite.ajouter(q);
            // Les pièces chromées sont presque noires dans le fichier : leur éclat venait d'un reflet, que la teinte remplace ici.
            const bool chrome = o.programme == "smfxenv";
            l.sommets.push_back({q.x, q.y, q.z, s.u, s.v, {chrome ? uint8_t(128) : s.c[0], chrome ? uint8_t(128) : s.c[1], chrome ? uint8_t(128) : s.c[2], verre ? uint8_t(std::min(255, s.c[3] * (tex.find("LAMPLITE") != std::string::npos ? 5 : 2))) : uint8_t(255)}});
            normales.push_back(unite(t.direction(s.n)));
        }
        for (uint32_t i : o.indices) l.indices.push_back(uint16_t(i));
        x.lots.push_back(std::move(l));
        x.normales.push_back(std::move(normales));
    };
    for (const Partie& q : c.parties) {
        Morceau_ x;
        x.nom = q.nom;
        x.emetteur = !q.nom.compare(0, 3, "PS_");
        if (q.sorte == 0x17) { x.emetteur = true; x.systeme = q.modele; x.pose = q.pose; }
        x.place = {q.pose.m[3][0], q.pose.m[3][1], q.pose.m[3][2]};
        for (const Morceau& o : m.morceaux) if (!q.modele.empty() && majuscules(o.sous_modele) == q.modele) { ajouter(x, o, q.pose); poses.insert(q.modele); }
        g.parties.push_back(std::move(x));
    }
    if (poses.empty()) {                                  // objet simple : tout le modèle d'un bloc
        Morceau_ x;
        x.nom = nom;
        for (const Morceau& o : m.morceaux) ajouter(x, o, M4());
        g.parties.push_back(std::move(x));
    }
    for (Morceau_& x : g.parties) decoller_les_faces(x.lots);
    gabarits_[nom] = std::move(g);
    return true;
}

bool Monde::preparer(Archive& a, const std::string& langue) {
    salles_.clear();
    for (const std::string& n : a.noms()) if (est_salle(n)) salles_.push_back(n);
    Paquet t;
    const auto tenu = a.partage("CITY");
    if (!tenu) return false;
    const Paquet& p = *tenu;
    if (const Ressource* r = p.trouver("LOOPING_TRAIN", R_CHEMIN)) {       // le métro aérien
        auto c = std::make_shared<Chemin>();
        if (c->lire(p.vue(*r)) && c->noeuds.size() > 2 && gabarit(p, "ITM_TRAINB")) voie_ = c;
    }
    marky_ = machine.ecrire("MARKY_CAM");
    if (const Ressource* q = p.trouver("SPIDERMAN", R_ENTITE)) voix_heros_ = lire_voix(p.vue(*q));
    if (const Ressource* q = p.trouver("PED_MALETEE_SIMPLE", R_ENTITE)) voix_passants_ = lire_voix(p.vue(*q));
    // Les fiches des passants sont ici sous un autre nom : elles ne dépendent plus du chargement de leur modèle.
    static const char* const FICHES[][2] = {{"PED_FEM_NORM", "PED_FEM_SIMPLE"}, {"PED_FEM_TRNDY", "PED_FEMTRENDY_SIMPLE"}, {"PED_MALE_FAT_COAT", "PED_MALEFATCOAT_SIMPLE"}, {"PED_MALE_FAT_JACKET", "PED_MALEFATJAKSIMPLE"},
                                            {"PED_MALE_NORM_TEE", "PED_MALETEE_SIMPLE"}, {"PED_MALE_NORM_COAT", "PED_MALETEE_SIMPLE"}};
    for (const auto& x : FICHES) if (const Ressource* q = p.trouver(x[1], R_ENTITE)) voix_lues_[x[0]] = lire_voix(p.vue(*q));
    voix_lues_["PED_MALE_NORM_COAT"].nombres[4] = 17;
    for (const char* n : {"ITM_BRIEFCASEA", "ITM_MJNOTEA", "ITM_GENWEBA", "PISTOL", "MP5", "ITM_PIPE", "ITM_CROWBAR", "ITM_CRESENT_WRENCH", "ITM_BOTTLEA", "ITM_ROCKA"}) gabarit(p, n);       // objets de la ville que des missions posent
    // Textures que des objets de mission empruntent au paquet de la ville (relevé par `bancs/communes.cpp`) : flammes blanches du but à
    // atteindre, cerceaux des courses, bouclier de la statue, roues et phares des voitures accidentées.
    for (const char* n : {"CRANEBEAMS", "C_ALPHA", "C_BRUSHEDMETALA", "C_CIRCUITA", "C_GRIDA", "C_LIGHTSCROLL", "C_WATERB", "C_WHITERANDOMA", "C_WHITERANDOMB", "FX_WHITEBARB", "FX_WHITEFAULTA",
                          "FX_WHITERANDOMA", "S_DCL_LAMPLITE1_A", "S_ITM_FIREESCAPEFLOOR", "S_ITM_SCAFFOLD", "V_ITM_CAR_LIGHT1", "V_ITM_CAR_WINDOW", "V_ITM_TIRE"}) {
        const Ressource* q = p.trouver(n, R_TEXTURE);
        auto im = std::make_shared<Image>();
        if (q && lire_texture(p.vue(*q), *im) == Lecture::OK) communes_.push_back({n, im});
    }
    for (const char* n : {"INIT_GV", "INIT_SV"}) {
        const Ressource* r = p.trouver(n, R_SCRIPT);
        if (!r || !machine.charger(n, p.vue(*r))) return false;
    }
    for (int i = 0; i < 4; i++) machine.avancer(0);       // les valeurs de départ, avant tout autre script
    // Ce que le script de la ville (« numbers_init ») prépare pour tous les autres : les axes, qui font glisser et tourner
    // les portes ou pencher les bateaux, un gris, et trois repères sans image pour la caméra des scènes et la musique.
    const float axes[][4] = {{0x90C, 1, 0, 0}, {0x918, 0, 1, 0}, {0x924, 0, 0, 1}, {0x930, 0.273f, 0, 0}, {0x93C, 0, 1, 0}, {0x948, 0, 0, 1}, {0x960, 0.5f, 0.5f, 0.5f},
                             {0x96C, 175 / 255.f, 175 / 255.f, 175 / 255.f}};
    for (const auto& x : axes) for (uint32_t k = 0; k < 3; k++) ecrire_partagee(0, uint32_t(x[0]) + k * 4, x[k + 1]);
    for (const uint32_t place : {0x4u, 0x0u, 0x758u}) {
        const uint32_t n = creer("items\\entities\\marker", "", "CITY");
        if (Entite* e = entite(n)) e->visible = false;
        float v;
        std::memcpy(&v, &n, 4);
        ecrire_partagee(0, place, v);
    }
    if (const Ressource* r = p.trouver("DOOR_MEGA", R_SCRIPT)) if (machine.charger("DOOR_MEGA", p.vue(*r))) attaches_.insert("DOOR_MEGA");
    for (const char* n : {"ITM_MARKBONUS", "ITM_MARKGEN", "ITM_MARKHEALTH", "ITM_CHASECOMPASS"}) {
        gabarit(p, n);
        const Ressource* r = p.trouver(n, R_SCRIPT);
        if (r && machine.charger(n, p.vue(*r))) attaches_.insert(n);
    }
    magasin.preparer(*this, p);
    if (a.charger("GLOBALTEXT_" + langue, t))
        for (const Ressource& r : t.ressources) if (r.type == R_TEXTES) { lire_textes(t.vue(r)); break; }
    Paquet courses;
    if (a.charger("PK_CITY_TRICK_RACE", courses)) {
        for (const char* n : {"ITM_MARKSKILL", "ITM_MARKTRICK_PLATA", "ITM_MARKTRICK_HOOPA"}) {
            gabarit(courses, n);
            const Ressource* r = courses.trouver(n, R_SCRIPT);
            if (r && machine.charger(n, courses.vue(*r))) attaches_.insert(n);
        }
        if (const Ressource* r = courses.trouver(COURSE, R_SCRIPT)) script_defi_.assign(courses.vue(*r).d, courses.vue(*r).d + r->taille);
    }
    // Les zones de mer n'ont pas de décor : leurs scripts, qui posent bouées et voiliers, restent toujours en route.
    for (const std::string& n : a.noms()) {
        if (n.size() < 3 || n.size() > 4 || n[0] != 'Z' || n.find_first_not_of("0123456789", 1) != std::string::npos) continue;
        Paquet z;
        if (!a.charger(n, z)) continue;
        if (const Ressource* r = z.trouver(n, R_SCRIPT)) scripts_[n] = {Octets(z.vue(*r).d, z.vue(*r).d + r->taille), -1e9f, -1e9f, 1e9f, 1e9f};
        std::vector<CasMission> l;
        if (const Ressource* r = z.trouver(n, R_MISSIONS)) if (lire_missions(z.vue(*r), l)) retenir_defis(n, l);
    }
    Paquet mer;
    if (a.charger("C20", mer)) for (const char* n : {"ITM_BOUY", "ITM_BOUYB", "ITM_SAILBOAT"}) gabarit(mer, n);
    return true;
}

void Monde::retenir_defis(const std::string& quartier, const std::vector<CasMission>& l) {
    if (script_defi_.empty()) return;
    for (const CasMission& c : l) {
        if (c.nom != "city_trick_race" || c.nombres.size() < 8) continue;
        const int n = int(c.nombres[1]);
        if (n < 0 || n >= DEFIS || defis_.count(n)) continue;
        defis_[n] = {c, quartier, 0};
    }
}

void Monde::compter_arcade() {
    compteurs[0].visible = compteurs[1].visible = arcade_.visible;
    if (!arcade_.visible) return;
    if (delit_script_ == "AG_AIR_COMBO") {
        char t[48];
        std::snprintf(t, sizeof t, "TEMPS EN L'AIR %.1f", double(arcade_.temps)); compteurs[0].texte = t;
        std::snprintf(t, sizeof t, "RECORD %.1f", double(arcade_.meilleur)); compteurs[1].texte = t;
        return;
    }
    compteurs[0].texte = "MANCHE " + std::to_string(arcade_.manche) + "   SCORE " + std::to_string(arcade_.score);
    compteurs[1].texte = "VIES " + std::to_string(std::max(0, arcade_.vies)) + "   RECORD " + std::to_string(arcade_.record);
}

void Monde::drapeau(uint32_t gv, uint32_t cible) {
    ecrire_partagee(0, gv, 1);
    std::memcpy(&machine.partage(0)[0x988], &cible, 4);
    drapeaux_.push_back({gv, 0.16f});
}

// « Combat aérien » : le mannequin s'envole sous les coups et les toiles, et retombe ; le script chronomètre.
// Une seule visite de toutes les entités par image : elle les trie et fait avancer ce que chacune a de propre.
void Monde::recenser(float dt) {
    recensees_ = naissances_;
    for (auto* l : {&gens_, &objets_du_monde_, &decors_, &rares_}) l->clear();
    souffles_.clear();
    if (dt > 0) filmer(dt);
    for (auto& i : entites_) {
        Entite& e = i.second;
        const Fiche_ f{i.first, &e};
        if (e.acteur || e.voyou || !e.variables.empty() || e.rail || !e.rail_voulu.empty()) gens_.push_back(f);
        if (e.acteur || e.gabarit || !e.modele.compare(0, 3, "PS_")) objets_du_monde_.push_back(f);
        if (e.decor) decors_.push_back(f);
        if (e.boss || e.rail || e.modele == "CORDE") rares_.push_back(f);
        if (e.modele == "PS_RADCHEMEXP") { if (e.visible) souffles_.push_back({position(i.first), e.report += dt}); else e.report = 0; }
        if (dt <= 0) continue;
        e.tour += e.vitesse * dt;
        if (e.tour > 6.2831853f) e.tour -= 6.2831853f;
        for (Etat& q : e.parties) {
            q.age += dt;
            if (q.fondu.reste <= 0) continue;
            const float k = std::min(1.f, dt / q.fondu.reste);
            for (int c = 0; c < 4; c++) q.couleur[c] += (q.fondu.cible[c] - q.couleur[c]) * k;
            q.fondu.reste -= dt;
            e.change = true;
        }
    }
}

// Un mannequin ne se traverse pas.
static void contourner(Joueur& j, V3 p) {
    const V3 d{j.pieds.x - p.x, 0, j.pieds.z - p.z};
    const float l = std::sqrt(scal(d, d));
    if (l < 0.8f && l > 0.01f && j.pieds.y < p.y + 0.6f && j.pieds.y + 1.8f > p.y - 1) j.pieds = j.pieds + d * ((0.8f - l) / l);
}

void Monde::jongler(Joueur& j, float dt) {
    Arcade& a = arcade_;
    if (a.compte) { a.temps += dt; compter_arcade(); }
    a.tire = std::max(0.f, a.tire - dt);
    if (!combat) return;
    annoncer_coup(j);
    for (auto& i : entites_) {
        Entite& e = i.second;
        if (e.modele != "WOODENDUMMY" || !e.visible) continue;
        if (!a.la) { a.la = true; a.ou = e.p; }
        Adversaire& moi = combat->mener(i.first);
        moi.pieds = moi.sur = e.p - V3{0, 1, 0};
        moi.visible = moi.prenable = true; moi.gele = false; moi.sante = 100;
        if (moi.etat == Adversaire::PROJETE) {            // tiré d'un coup sec : vers le haut depuis le sol, vers soi si l'on est en l'air
            a.tire = 0.6f; a.elan = moi.vitesse;
            if (j.etat == Joueur::AIR) { const V3 v = (j.pieds + V3{0, 1.4f, 0} - e.p) * 1.8f; a.elan = {v.x, v.y + 5, v.z}; }
        }
        if (moi.etat != Adversaire::ENGLUE || !combat->retient(moi)) moi.etat = Adversaire::GUETTE;
        const bool vole = e.p.y > a.ou.y + 0.2f;
        if (!vole) contourner(j, e.p);
        if (moi.recu > 0) {
            retards_.push_back({0.1f, i.first, "entity::DAMAGED"});       // le temps que le script ait vu partir le coup
            jouer(i.first, "WDHIT", false);
            if (moi.recu_fort || vole) a.elan = V3{moi.recu_sens.x * 0.6f, vole ? (e.p.y > a.ou.y + 8 ? 1.f : std::max(0.8f, 3.5f - 0.15f * float(a.serie++))) : 11.5f, moi.recu_sens.z * 0.6f};
        }
        moi.recu = 0; moi.recu_fort = moi.recu_toile = false;
        e.variables["WEB_YANK.IS_IN_SERVICE"] = a.tire > 0 ? 1 : 0;
        if (vole || a.elan.y > 0) {
            a.elan.y -= 13 * dt;
            e.p = e.p + a.elan * dt;
            if (e.p.y <= a.ou.y) { e.p.y = a.ou.y; a.elan = {}; }
        } else { a.elan = {}; a.serie = 0; e.p = e.p + (a.ou - e.p) * std::min(1.f, 2 * dt); }
        if (e.acteur) { e.acteur->pieds = e.p - V3{0, 1, 0}; e.acteur->pose = true; }
        break;
    }
}

void Monde::annoncer_coup(const Joueur& j) {
    if (!combat || combat->coups_partis == arcade_.coups) return;
    arcade_.coups = combat->coups_partis;
    const std::string& n = combat->dernier_coup();
    drapeau(n == "SM2UPPERCUT" ? 0x9C8 : j.etat == Joueur::AIR ? 0x9D8 : n == "SM2ATTACKL" ? 0x99C : n == "SM2QQQRHOOK" ? 0x9A0 : 0x998, combat->vise());
}

void Monde::mannequins(Joueur& j) {
    if (!combat) return;
    for (auto& i : entites_) {
        Entite& e = i.second;
        if (e.modele != "WOODENDUMMY" || !e.visible) continue;
        Adversaire& moi = combat->mener(i.first);
        moi.pieds = moi.sur = e.p - V3{0, 1, 0};
        moi.visible = true; moi.gele = false; moi.sante = 100; moi.etat = Adversaire::GUETTE;
        contourner(j, e.p);
        if (moi.recu > 0) retards_.push_back({0.08f, i.first, "entity::DAMAGED"});
        moi.recu = 0; moi.recu_fort = moi.recu_toile = false;
    }
}

bool Monde::tenir_arcade(Joueur& j, Manette& m, float dt, float& cap) {
    if (arcade_.visible && delit_script_ == "AG_AIR_COMBO") { jongler(j, dt); return false; }
    if (arcade_.visible && delit_script_ == "AG_DIRECTIONAL") { annoncer_coup(j); mannequins(j); return false; }      // « attaques directionnelles » : une leçon, le héros libre
    const auto l = reglages.find("LOCK_MOVEMENT");
    if (!arcade_.visible || l == reglages.end() || l->second == 0) return false;
    if (!arcade_.place) { arcade_.place = true; arcade_.ou = j.pieds; }
    if (delit_script_ == "AG_WEB_ATTACK") {                // sur place, il tourne par quarts de tour et ficelle le robot qui lui fait face
        arcade_.stick = m.x;
        const bool tient = m.lacher;
        if (arcade_.triangle && !tient) machine.signaler(machine.ecrire("CONTROLLER_1"), "script_controller::TRIANGLE_RELEASED");
        arcade_.triangle = tient;
        arcade_.tient = tient ? arcade_.tient + dt : 0;
        for (auto& i : entites_) {
            Entite& r = i.second;
            if (r.modele != "WOODENDUMMY" || r.mort) continue;
            const V3 v{r.p.x - j.pieds.x, 0, r.p.z - j.pieds.z};
            const bool vise = tient && norme(v) < 9 && scal(unite(v), j.avant) > 0.8f;
            if (vise && combat && combat->fils.size() < 8 && int(arcade_.tient * 30) % 3 == 0) combat->fils.push_back({j.pieds + V3{0, 1.3f, 0}, r.p + V3{0, 0.3f, 0}, 0.12f});
            for (const char* c : {"WEB_TRAP", "WEB_YANK", "DISARMED"}) r.variables[std::string(c) + ".IS_IN_SERVICE"] = vise && arcade_.tient > 0.35f ? 1 : 0;
        }
        j.pieds.x = arcade_.ou.x; j.pieds.z = arcade_.ou.z;
        m = Manette();
        return false;
    }
    const Entite* e = armes_.empty() ? nullptr : entite(*armes_.begin());
    if (!e) return false;
    const bool esquive = m.esquive;
    m = Manette();
    m.esquive = esquive;
    const V3 d{e->p.x - arcade_.ou.x, 0, e->p.z - arcade_.ou.z}, r{arcade_.ou.x - j.pieds.x, 0, arcade_.ou.z - j.pieds.z};
    if (scal(d, d) < 1) return false;
    j.avant = unite(d);
    j.pieds = j.pieds + r * std::min(1.f, 3 * dt);
    cap = std::atan2(d.x, d.z);
    return true;
}

Joueur::Permis Monde::permis() const {
    auto oui = [this](const char* n) { auto i = reglages.find(n); return i != reglages.end() && i->second != 0; };
    Joueur::Permis p;
    const bool frele = oui("PUNY_HUMAN");
    p.saut = !oui("DISABLE_JUMP"); p.course = !oui("DISABLE_SPRINT"); p.mur = !oui("DISABLE_CRAWL");
    p.fil = !oui("DISABLE_SWING"); p.coups = !frele && !porte_; p.bouger = !oui("LOCK_CONTROLS");
    p.atouts = magasin.atouts();
    return p;
}

std::string Monde::nom_salle(int n) const {
    if (n < 5100) return "";
    const auto deja = noms_salles_.find(n);                // demandé plusieurs fois par image par chaque porte
    if (deja != noms_salles_.end()) return deja->second;
    char s[16];
    if (n >= 5100 && n < 5900) { std::snprintf(s, sizeof s, "X%c%02d", 'A' + n / 100 % 10 - 1, n % 100); return s; }
    if (n < 10000) return "";
    std::snprintf(s, sizeof s, "%02dI%02d", (n - 10000) / 100, n % 100);
    for (const std::string& x : salles_) if (x.compare(1, std::string::npos, s) == 0) return noms_salles_[n] = x;
    return salles_.empty() ? "" : noms_salles_[n] = "";
}

int Monde::numero_quartier(V3 p) const {
    int n = 0;
    float mieux = 1e30f;
    for (const auto& q : poses_) {
        const std::string& x = q.first;
        const bool salle = est_salle(x);
        if (x.size() < 3 || !q.second.dedans(p, salle ? 1.f : 0.f)) continue;
        const V3 t = q.second.max - q.second.min;
        const float place = salle ? t.x * t.z * 1e-4f : t.x * t.z;          // une salle passe avant le quartier qui la contient
        if (place >= mieux) continue;
        mieux = place;
        const int k = std::atoi(x.c_str() + 1);
        n = x[0] == 'X' ? 5000 + (x[1] - 'A' + 1) * 100 + std::atoi(x.c_str() + 2) : salle && x.size() >= 6 ? 10000 + k * 100 + std::atoi(x.c_str() + 4) : k;
    }
    return n;
}

bool Monde::la(int n) const {
    if (n >= 1000) {
        const std::string s = nom_salle(n);
        if (s.empty() || poses_.count(s)) return true;
        const auto i = salles_attendues.find(s);
        return i != salles_attendues.end() && i->second > 12;
    }
    for (const auto& q : poses_) if (!est_salle(q.first) && std::atoi(q.first.c_str() + 1) == n) return true;
    return false;
}

bool Monde::dans_quartier(V3 p, int n) const {
    const std::string s = n >= 1000 ? nom_salle(n) : "";
    for (const auto& q : poses_) {
        if (n >= 1000 ? q.first == s : !est_salle(q.first) && std::atoi(q.first.c_str() + 1) == n)
            return n >= 1000 ? q.second.dedans(p, 1) : p.x > q.second.min.x && p.x < q.second.max.x && p.z > q.second.min.z && p.z < q.second.max.z;
    }
    return false;
}

void Monde::poser(const Quartier& q) {
    poses_[q.nom] = q.boite;
    acces_[q.nom] = q.acces;
    zones_[q.nom] = q.zones;
    if (q.sommaire) sommaires_.insert(q.nom); else sommaires_.erase(q.nom);
    if (q.missions) {
        retenir_defis(q.nom, *q.missions);
        std::vector<CasMission>& d = cas_delits_[q.nom];
        d.clear();
        for (const CasMission& c : *q.missions) for (const SorteDelit& x : DELITS) {
            if (majuscules(c.nom) != x.nom) continue;
            // Les braquages à l'intérieur d'une boutique (72 sur 333) attendent les repères nommés des intérieurs.
            if (!c.nombres.empty() && c.nombres[0] != 0 && !std::strcmp(x.nom, "VM_ROBBERY_01")) continue;
            d.push_back(c);
        }
        static const char* const SORTES[Combat::NB_SORTES] = {"sh_gang_war_00", "vm_fracas_00", "sh_store_mug_00", "sh_purse_snatch_00"};
        std::vector<Combat::Lieu>& l = delits_[q.nom];
        l.clear();
        for (const CasMission& c : *q.missions) for (int k = 0; k < Combat::NB_SORTES; k++) if (c.nom == SORTES[k]) l.push_back({c.ou, k});
    }
    poser_decors(q);
    if (!q.script || q.script->empty()) return;
    Script& s = scripts_[q.nom];
    s.octets = *q.script;
    s.x0 = q.boite.min.x; s.z0 = q.boite.min.z; s.x1 = q.boite.max.x; s.z1 = q.boite.max.z;
}

// Arrête un script et tout ce qu'il a créé.
void Monde::eteindre(const std::string& script) {
    machine.decharger(script);
    std::vector<uint32_t> l;
    for (auto& e : entites_) if (e.second.script == script) l.push_back(e.first);
    for (uint32_t n : l) supprimer(n);
    for (auto d = declencheurs_.begin(); d != declencheurs_.end();) {
        if (d->second.script == script) { machine.oublier(d->first); d = declencheurs_.erase(d); } else ++d;
    }
}

void Monde::retirer(const std::string& nom) {
    poses_.erase(nom);
    acces_.erase(nom);
    zones_.erase(nom);
    if (actifs_.erase(nom)) eteindre(nom);
    retirer_decors(nom);
    scripts_.erase(nom);
    delits_.erase(nom);
    cas_delits_.erase(nom);
    for (auto d = defis_.begin(); d != defis_.end();) {
        if (d->second.quartier == nom && d->first != defi_) { supprimer(d->second.marqueur); d = defis_.erase(d); } else ++d;
    }
}

// ------------------------------------------------------------------ défis

const CasMission* Monde::cas() const { if (conte_.phase == EN_COURS) return &conte_.cas; auto d = defis_.find(defi_); return d != defis_.end() ? &d->second.cas : phase_ == EN_COURS ? &delit_cas_ : nullptr; }
void Monde::jouer(uint32_t n, const std::string& geste, bool boucle) {
    if (n == heros_) { geste_heros.nom = geste; geste_heros.boucle = boucle; geste_heros.fini = geste.empty(); return; }
    Entite* e = entite(n);
    if (!e) return;
    if (e->acteur) e->acteur->jouer(geste, boucle);
    e->geste = geste; e->boucle = boucle; e->ordre = true;
}

void Monde::aller(uint32_t n, V3 but, bool court) {
    Entite* e = entite(n);
    if (!e) return;
    if (Vehicule* a = vehicules.trouver(n)) { vehicules.tout_droit(*a, but, terrain); return; }        // la voiture du deuxième apprentissage
    if (e->acteur) { e->acteur->va = true; e->acteur->court = court; e->acteur->but = but; }
    e->va = true; e->court = court; e->but = but; e->ordre = true;
}

void Monde::arreter(uint32_t n) {
    Entite* e = entite(n);
    if (!e) return;
    if (e->acteur) e->acteur->va = false;
    e->va = false; e->ordre = true;
}

// Une réplique : les voix se suivent sur une seule piste, comme les dialogues du jeu.
void Monde::mener_heros(Joueur& j, Manette& m, float& cap) {
    if (tourner_heros_) { tourner_heros_ = false; but_heros_ = true; const V3 d{vers_heros_.x - j.pieds.x, 0, vers_heros_.z - j.pieds.z}; if (scal(d, d) > 0.01f) j.avant = unite(d); }
    j.geste_script.clear();
    if (geste_heros.nom.empty()) return;
    // Rendu au joueur : dès qu'il bouge, le geste s'arrête.
    if (!fige && permis().bouger && scene.empty() && (std::fabs(m.x) + std::fabs(m.y) > 0.3f || m.saut || m.toile)) { geste_heros = GesteHeros(); return; }
    m = Manette();
    const std::string& g = geste_heros.nom;
    if (geste_heros.marche()) {
        m.y = g.find("WALK") != std::string::npos ? 0.5f : 1;
        if (but_heros_) {                                 // le script l'a tourné vers un point : il y va droit et s'y arrête (le jeu demande 25 cm)
            const V3 d{vers_heros_.x - j.pieds.x, 0, vers_heros_.z - j.pieds.z};
            if (norme(d) < 0.3f) {
                j.pieds.x = vers_heros_.x; j.pieds.z = vers_heros_.z; m.y = 0;
                // Au bord d'une marche, il a pu glisser plus bas que le point visé : le script l'attendrait sans fin. Une seconde, puis on l'y remet.
                if (std::fabs(j.pieds.y + 0.97f - vers_heros_.y) < 1) bute_ = temps_;
                else if (temps_ - bute_ > 1) { j.pieds.y = vers_heros_.y - 0.97f; bute_ = temps_; }
            }
            else {
                j.avant = unite(d); bute_ = temps_;
                // Une porte refermée, un meuble : le script l'attendrait sans fin. Deux secondes sans approcher, et il passe à travers.
                const float reste = norme(d), pas = std::max(0.f, std::min(0.1f, temps_ - marche_vu_));
                if (reste > marche_reste_ + 1 || temps_ - marche_vu_ > 1) traverse_ = false;
                if (!traverse_ && (reste < marche_reste_ - 0.05f || reste > marche_reste_ + 1 || temps_ - marche_vu_ > 1)) { marche_reste_ = reste; marche_t_ = temps_; }
                marche_vu_ = temps_;
                if (!traverse_ && temps_ - marche_t_ > 2) {
                    traverse_ = true;
                    for (const Fiche_& i : decors_) if (i.e && i.e->decor && i.e->modele == "DOOR_MEGA" && norme(i.e->p - j.pieds) < 5) for (size_t k = 0; k < i.e->parties.size(); k++) mur(*i.e, k, false);
                }
                if (traverse_) {
                    const V3 v = unite(d) * std::min(reste, 1.8f * pas);
                    j.pieds.x += v.x; j.pieds.z += v.z;
                    j.pieds.y += std::max(-1.8f * pas, std::min(1.8f * pas, vers_heros_.y - 0.97f - j.pieds.y));
                    marche_reste_ = reste;
                }
            }
        }
        cap = std::atan2(j.avant.x, j.avant.z);
    } else { but_heros_ = false; j.geste_script = g; j.geste_boucle = geste_heros.boucle; }
}

void Monde::regarder(uint32_t n, V3 v) {
    if (n == heros_) { tourner_heros_ = true; vers_heros_ = v; return; }
    Entite* e = entite(n);
    if (!e && piece(n)) {                                 // la flèche d'une poursuite vise en hauteur aussi
        e = entite(ENTITE + (n >> 5 & 0x7FFFF));
        const V3 vers = v - position(e->numero);
        if (scal(vers, vers) > 0.01f) { e->avant = unite(vers); e->haut = {0, 1, 0}; }
        return;
    }
    if (!e) return;
    const V3 d = v - position(n), q{d.x, 0, d.z};
    if (scal(q, q) < 0.01f) return;
    if (e->acteur) e->acteur->avant = unite(q);
    if (Vehicule* x = vehicules.trouver(n)) x->dir = unite(q);
    if (Adversaire* a = e->engage && combat ? combat->trouver(n) : nullptr) a->avant = unite(q);
}

bool Monde::geste_fini(uint32_t n) {
    if (n == heros_) return geste_heros.fini;
    Entite* e = entite(n);
    if (!e || e->geste.empty()) return true;
    if (e->acteur) return e->acteur->geste.empty() || (!e->acteur->boucle && e->acteur->anim.fini());
    const Adversaire* a = e->engage && combat ? combat->trouver(n) : nullptr;
    return !e->ordre && a && (a->fini || a->corps < 0 || a->geste.empty());
}

bool Monde::en_route(uint32_t n) { const Entite* e = entite(n); return e && (e->acteur ? e->acteur->va : e->va); }

V3 Monde::devant(uint32_t n) {
    if (n == heros_) return avant_;
    if (n >> 24 == PARTIE >> 24) return unite(place_partie(n).direction({0, 0, 1}));
    const Entite* e = entite(n);
    if (e && e->decor) return unite(place_de(*e).direction({0, 0, 1}));
    if (const Vehicule* v = vehicules.trouver(n)) return v->dir;
    if (e && e->acteur) return e->acteur->avant;
    const Adversaire* a = e && e->engage && combat ? combat->trouver(n) : nullptr;
    return a ? a->avant : V3{0, 0, 1};
}

const Repere3* Monde::repere(uint32_t n) const { const CasMission* c = cas(); return c && n >= REPERE && n - REPERE < c->reperes.size() ? &c->reperes[n - REPERE] : nullptr; }
Monde::Etat* Monde::piece(uint32_t n) {
    if (n >> 24 != PARTIE >> 24) return nullptr;
    Entite* e = entite(ENTITE + (n >> 5 & 0x7FFFF));
    if (!e || (n & 31) >= e->parties.size()) return nullptr;
    e->change = true;
    return &e->parties[n & 31];
}

void Monde::delits(V3 p, float rayon, std::vector<Combat::Lieu>& l) const {
    l.clear();
    for (const auto& q : delits_) for (const Combat::Lieu& x : q.second) if (std::fabs(x.ou.x - p.x) < rayon && std::fabs(x.ou.z - p.z) < rayon) l.push_back(x);
}

void Monde::recompenser(int n) {
    points += n;
    gain = gain_reste > 0 ? gain + n : n;
    gain_reste = 5;
    for (uint32_t place : {0x10ECu, 0x1DDCu}) {           // points de la liste en cours, points gagnés depuis le début
        const float v = machine.partagee(1, place) + float(n);
        std::memcpy(&machine.partage(1)[place], &v, 4);
    }
    if (bruiteur) bruiteur->bruit("FX_HEROPOINTS");
    a_garder = true;
}

int Monde::defis_battus(int rang) const {
    int n = 0;
    for (int k = 0; k < DEFIS; k++) n += battu(k) >= rang;
    return n;
}

// Remplace %d par un nombre et %s par un autre texte du jeu, dans l'ordre.
std::string Monde::composer_texte(int numero, const std::vector<float>& a) const {
    const std::string t = texte(numero);
    std::string r;
    size_t k = 0;
    for (size_t i = 0; i < t.size(); i++) {
        if (t[i] == '%' && i + 1 < t.size() && (t[i + 1] == 'd' || t[i + 1] == 's' || t[i + 1] == 'D' || t[i + 1] == 'S')) {
            const float v = k < a.size() ? a[k] : 0;
            k++;
            r += t[++i] == 'd' || t[i] == 'D' ? std::to_string(int(v)) : texte(int(v));
        } else r += t[i];
    }
    return r;
}

std::string Monde::fiche(int numero) const {
    const std::vector<float>& n = defis_.at(numero).cas.nombres;
    const float mien = machine.partagee(1, 0x15A0 + uint32_t(numero) * 4);
    std::string s = "COURSE " + std::to_string(numero + 1) + " : " + texte(int(n[4])) + ", " + texte(276 + int(n[3])) + " \\n ";
    s += battu(numero) ? "TON TEMPS " + temps(mien) + ", RECORD " + temps(n[7]) : "TEMPS A BATTRE " + temps(n[6]);
    return s + " \\n " T_CARRE " : COMMENCER";
}

void Monde::poser_defis() {
    for (auto& d : defis_) {
        Defi& x = d.second;
        if (x.marqueur && entite(x.marqueur)) continue;
        const V3 e = x.cas.ou - pieds_;
        if (e.x * e.x + e.z * e.z > 500 * 500) continue;
        x.marqueur = creer("itm_markgen_clone", "TRICK_" + std::to_string(d.first), x.quartier);
        Entite& m = entites_[x.marqueur];
        m.p = x.cas.ou;
        m.portee = 500;
        if (battu(d.first) > 1) machine.signaler(x.marqueur, "entity::GENERIC_SIGNAL_3");
    }
}

void Monde::lancer_defi(int numero) {
    if (!machine.charger(COURSE, Vue(script_defi_))) return;
    defi_ = numero;
    defi_fini_ = false;
    proche_ = -1;
    invite.clear();
    chrono = Chrono(); compteurs[0] = compteurs[1] = Compteur(); marques_visibles = coups_visibles = false; pizzas = etat_pizzas = 0;
    for (auto& d : defis_) if (Entite* e = entite(d.second.marqueur)) e->visible = false;
}

void Monde::finir_defi() {
    eteindre(COURSE);
    vecteurs_.clear();
    const int fini = defi_;
    defi_ = -1;
    cible_ = sortie_ = 0;
    fige = defi_fini_ = false;
    chrono = Chrono(); compteurs[0] = compteurs[1] = Compteur(); marques_visibles = coups_visibles = false; pizzas = etat_pizzas = 0;
    bulle_reste = 0;
    dialogue = Dialogue();
    consigne.clear();
    a_garder = true;
    supprimer(defis_[fini].marqueur);                     // il est refait dans son nouvel état
    defis_[fini].marqueur = 0;
    if (!scripts_.count(defis_[fini].quartier)) defis_.erase(fini);            // son quartier est parti entre-temps
    for (auto& d : defis_) if (Entite* e = entite(d.second.marqueur)) e->visible = true;
}

void Monde::abandonner() {
    if (defi_ < 0) return;
    if (sortie_) supprimer(sortie_);
    else defi_fini_ = true;
}

// ------------------------------------------------------------------ délits

// Un délit à la fois, choisi parmi les emplacements du quartier ; son script fait le reste, jusqu'à ce qu'il annonce la fin.
void Monde::delits(float dt) {
    if (phase_ == REPOS) {
        repos_ -= dt;
        if (histoire_active && debut_du_jeu()) return;          // rien ne vient déranger les premières missions
        // Le script de la porte a dit dans quel repaire entre le héros : ses occupants l'attendent, sans tirage ni délai.
        if (machine.partagee(0, 0x578) == 1 && machine.partagee(0, 0x574) != 0 && defi_ < 0 && conte_.phase == REPOS && lancer_delit("PERSISTENT_HIDEOUT_THUG", pieds_)) return;
        if (pieds_.y < -300) { repos_ = std::max(repos_, 10.f); return; }      // sous la ville, le script a coupé le monde du dessus
        if (!delits_actifs || reprise_de_ >= 0 || eau.phase || defi_ >= 0 || repos_ > 0 || !terrain || !invite.empty() || terrain->dans_une_salle(pieds_) || !demandee_.empty() || (combat && combat->restants())) return;
        repos_ = 2;
        std::vector<const CasMission*> l;
        for (const auto& q : cas_delits_) for (const CasMission& c : q.second) {
            const float d = std::hypot(c.ou.x - pieds_.x, c.ou.z - pieds_.z);
            if (d > 60 && d < 160 && std::any_of(std::begin(DELITS), std::end(DELITS), [&](const SorteDelit& x) { return x.seul && majuscules(c.nom) == x.nom; })) l.push_back(&c);
        }
        if (l.empty()) return;
        const CasMission& c = *l[size_t(std::rand()) % l.size()];
        delit_cas_ = c;
        delit_script_ = majuscules(c.nom);
        delit_paquet_ = "PK_" + delit_script_;
        if (combat) coulisses.voyous = combat->modeles();
        coulisses.demander(delit_paquet_);
        attente_ = 0;
        phase_ = PREPARE;
        delit_avant_ = prochain_;
    } else if (phase_ == PREPARE) {
        attente_ += dt;
        const Coulisses::Colis* c = coulisses.colis(delit_paquet_);
        if (!c && attente_ < 20 && defi_ < 0) return;
        const Ressource* r = c && c->paquet && defi_ < 0 ? c->paquet->trouver(delit_script_, R_SCRIPT) : nullptr;
        phase_ = REPOS;
        repos_ = 20;
        if (!r) { coulisses.rendre(delit_paquet_); return; }
        for (const Ressource& x : c->paquet->ressources) if (x.type == R_MODELE && (!x.nom.compare(0, 4, "ITM_") || x.nom == "COP_PISTOL" || x.nom == "GRENLAUNCHER") && !gabarits_.count(x.nom)) gabarit(*c->paquet, x.nom);
        if (attaches_.count("ITM_MARKDEST") == 0) if (const Ressource* q = c->paquet->trouver("ITM_MARKDEST", R_SCRIPT)) if (machine.charger("ITM_MARKDEST", c->paquet->vue(*q))) attaches_.insert("ITM_MARKDEST");      // la colonne du but : sa teinte, son anneau qui tourne
        if (!machine.charger(delit_script_, c->paquet->vue(*r))) return;
        phase_ = EN_COURS;
        delit_fini_ = false;
        points_avant_ = points;
        reussi_ = -1;
        sans_voyou_ = duree_delit_ = 0;
        prix_ = 0;
        if (combat) {
            combat->apprendre(c->mouvements);
            combat->oublier();
            combat->scripte = true;
            for (const SorteDelit& d : DELITS) if (delit_script_ == d.nom) combat->sorte = d.combat;
        }
    } else if (est_activite(delit_script_)) {
        if (delit_fini_ || defi_ >= 0 || conte_.phase == EN_COURS || !machine.charge(delit_script_)) finir_delit();
    } else {
        bool longue = delit_script_[0] == 'V';       // une mission qui voyage : sa distance se mesure à ce qu'elle suit
        float d = std::hypot(delit_cas_.ou.x - pieds_.x, delit_cas_.ou.z - pieds_.z);
        for (const auto& x : vehicules.liste()) { const Entite* e = entite(x.first); longue = longue || (e && e->script == delit_script_); }
        if (longue) for (const auto& e : entites_) if (e.second.script == delit_script_ && e.second.visible) { const V3 q = position(e.first); d = std::min(d, std::hypot(q.x - pieds_.x, q.z - pieds_.z)); }
        if (longue && machine.partagee(0, 0x2C) > 1) sans_voyou_ = std::max(sans_voyou_, 60.f);                  // jouée, gagnée ou perdue
        if (reussi_ < 0 && scene.empty() && permis().bouger) duree_delit_ += dt;
        if (reussi_ >= 0 && reussi_ < 1 && reussi_ + dt >= 1 && delit_script_[0] == 'V') { bilan.pret = true; bilan.temps = duree_delit_; bilan.gain = prix_ ? prix_ : points - points_avant_; }      // une mission de volontaire a son panneau, comme celles de l'histoire
        if (reussi_ >= 0) reussi_ += dt;       // les scripts attendent que tout le monde soit hors de vue ; pas nous
        const bool assez = reussi_ > 40 || (reussi_ > 4 && d > 60);
        bool vivants = false;                  // un délit manqué n'a plus personne à arrêter : on n'attend pas aussi loin
        for (const auto& e : entites_) vivants = vivants || (e.second.voyou && !e.second.mort);
        sans_voyou_ = vivants || delit_script_ == "SH_BALLOON_00" || (longue && machine.partagee(0, 0x2C) == 1) ? 0 : sans_voyou_ + dt;
        if (delit_fini_ || assez || sans_voyou_ > 90 || defi_ >= 0 || (d > (vivants || longue ? 400 : 150) && !(longue && machine.partagee(0, 0x2C) > 1)) || !machine.charge(delit_script_)) finir_delit();
    }
}

bool Monde::lancer_delit(const std::string& nom, V3 pres_de) {
    const CasMission* mieux = nullptr;
    float d = 1e30f;
    for (const auto& q : cas_delits_) for (const CasMission& c : q.second) if (majuscules(c.nom) == nom && norme(c.ou - pres_de) < d) { d = norme(c.ou - pres_de); mieux = &c; }
    CasMission ici;
    if (est_activite(nom)) { ici.nom = nom; ici.ou = pres_de; mieux = &ici; }        // leur table ne dit rien de plus
    if (!mieux || phase_ != REPOS) return false;
    delit_cas_ = *mieux;
    if (!nom.compare(0, 3, "VM_")) { if (!aide_.entite) aide_.entite = placer_passant(pres_de + V3{2, 0, 0}); aide_.prise = true; const uint32_t n = aide_.entite; std::memcpy(&machine.partage(0)[0x418], &n, 4); }
    delit_script_ = nom;
    delit_paquet_ = "PK_" + nom;
    if (combat) coulisses.voyous = combat->modeles();
    coulisses.demander(delit_paquet_);
    attente_ = 0;
    phase_ = PREPARE;
    delit_avant_ = prochain_;
    return true;
}

// Les objets de la ville (l'accueil de la pizzeria, le mot de Mary Jane) gardent les leurs : sans quoi leur repère ne revenait plus.
// Le travelling en cours ; et le retour à la caméra du jeu si le script a oublié de la rendre alors que le joueur a repris la main.
void Monde::filmer(float dt) {
    VueScript& c = marky_vue_;
    if (c.reste > 0) {
        const float pas = std::min(dt, c.reste);
        c.oeil = c.oeil + c.delta * (pas / c.duree);
        c.reste -= pas;
    }
    c.libre = c.active && permis().bouger && !fige && machine.partagee(0, 0x44) == 0 ? c.libre + dt : 0;
    if (c.libre > 1.5f) c.active = false;
}

float Monde::lenteur() const { return rythme * (combat ? combat->lenteur() : 1); }

bool Monde::affichage() const { return affichage_ && machine.partagee(0, 0x44) == 0; }
bool Monde::sans_jauges() const { const auto p = reglages.find("PUNY_HUMAN"); return p != reglages.end() && p->second != 0 && terrain && terrain->dans_une_salle(pieds_); }

void Monde::oublier_depuis(uint32_t premier) {
    affichage_ = true;
    marky_vue_.active = false;
    jauge_objet_ = 0;                                     // la barre du chef s'en va avec lui
    passer = false;
    for (auto l = listes_.begin(); l != listes_.end();) l = l->first >= LISTE + premier ? listes_.erase(l) : std::next(l);
    for (auto x = suivis_.begin(); x != suivis_.end();) x = x->first >= SUIVI + premier || !entites_.count(x->second.entite) ? suivis_.erase(x) : std::next(x);
}

void Monde::finir_delit() {
    phase_ = REPOS;
    repos_ = 25;
    delit_fini_ = false;
    eteindre(delit_script_);
    coulisses.vider();
    if (V3 ou; delit_script_ == "LM_PIZZA_DELIV") { std::string nom; if (rendez_vous(ou, nom) && nom == "PIZZERIA") ecrire_partagee(1, 0x10DC, 1); }      // la tâche du chapitre est faite
    delit_script_.clear();
    arcade_ = Arcade(); compter_arcade(); armes_.clear(); tirs_.clear(); tombees_.clear();
    cordes_.clear();
    os_.clear();
    oublier_depuis(delit_avant_);
    nombres_.clear();
    retards_.clear();
    monture_ = jauge_ = porte_ = 0;
    if (invite_porter_) { invite.clear(); invite_porter_ = false; }
    cible_ = 0;
    consigne.clear();
    a_garder = true;
    if (combat) { combat->scripte = false; combat->sorte = -1; combat->oublier(); }
}

void Monde::vivre(float dt) {
    coulisses.relever();
    rouler(dt);
    // Les intelligences écrites dans les scripts : mises en service, puis appelées à chaque image.
    std::vector<uint32_t> ordre;
    for (const auto& c : comportements_) ordre.push_back(c.first);
    for (uint32_t n : ordre) {
        Comportement& c = comportements_[n];
        if (!c.instance) continue;
        const bool sert = c.priorite > 0;
        if (sert != c.service) { c.service = sert; machine.appeler(c.instance, sert ? "going_into_service(" : "going_out_of_service("); }
        if (!sert) continue;
        uint32_t bits;
        std::memcpy(&bits, &dt, 4);
        machine.appeler(c.instance, "critical_processing(", {bits});
        machine.appeler(c.instance, "frame_advance(", {bits});
    }
    std::vector<std::pair<uint32_t, const char*>> signaux;
    if (!plans_joues_.empty() && plans_.empty() && scene.empty()) { for (auto& i : entites_) if (i.second.boss) i.second.boss->scene = plans_joues_; plans_joues_.clear(); }
    if (recensees_ != naissances_) recenser(0);
    for (size_t rang = 0; rang < gens_.size(); rang++) {
        const std::pair<uint32_t, Entite*> i{gens_[rang].n, gens_[rang].e};
        if (!i.second) continue;
        Entite& e = *i.second;
        if (e.rail || !e.rail_voulu.empty()) rouler(e, dt);
        if (!e.acteur && !e.voyou && e.variables.empty()) continue;            // un jeton, un marqueur : rien à faire vivre
        if (i.first == porte_ && e.acteur && e.acteur->modele) {              // sur l'épaule : le héros le place, voir accrocher()
            e.acteur->anim.jouer(e.acteur->modele->p.animation("VICMSMCARRY") ? "VICMSMCARRY" : e.acteur->modele->geste("IDLE").c_str(), true, 0.2f);
            e.acteur->anim.avancer(dt);
            continue;
        }
        if (e.voiture || (e.endormi && !e.visible)) {      // assis dans une voiture, ou écarté par son script
            if (e.engage && combat) combat->retirer(i.first);
            e.engage = false;
            if (const Vehicule* v = vehicules.trouver(e.voiture)) { e.p = v->siege(e.siege); if (e.acteur) e.acteur->pieds = e.p - V3{0, 1, 0}; }
            if (e.acteur && !e.acteur->modele && (e.acteur->modele = coulisses.modele(e.modele))) { e.acteur->corps = e.acteur->modele->p.nouveau_corps(0, e.variante % std::max(1, e.acteur->modele->p.variantes())); e.acteur->anim.preparer(e.acteur->modele->p); }
            continue;
        }
        if (e.acteur) {
            Acteur& a = *e.acteur;
            if (!a.modele && (a.modele = coulisses.modele(e.modele))) {
                a.corps = a.modele->p.nouveau_corps(0, e.variante % std::max(1, a.modele->p.variantes()));
                a.anim.preparer(a.modele->p);
            }
            if (e.sur) { a.pieds = place_sur(e.sur, e.place_sur) - V3{0, 1, 0}; a.pose = true; }
            if (a.suspendu != (e.endormi || e.sur)) { a.suspendu = e.endormi || e.sur; a.pose = false; }
            if (e.boss) mener(e, dt * lenteur(), signaux);
            else {
                descendre_de_voiture(e, nullptr, dt);
                // Loin ou caché, il vit à plus grands pas : personne ne voit la différence.
                const float loin = std::max(std::fabs(a.pieds.x - pieds_.x), std::fabs(a.pieds.z - pieds_.z));
                e.report += dt;
                if (e.report >= (!e.visible || loin > 90 ? 0.1f : loin > 45 ? 0.05f : loin > 20 ? 0.03f : 0.f)) {
                    a.avancer(terrain, a.suit && e.descente <= 0 ? position(a.suit) - V3{0, 1, 0} : V3(), e.report);
                    e.report = 0;
                }
            }
            e.p = a.pieds + V3{0, 1, 0};
        }
        if (e.voyou && combat && !e.mort) {
            if (!e.visible && !e.engage) continue;      // caché par le script : il n'est pas encore de la partie
            if (e.suspendu && e.chaines["AI_TEAM"] == "GOOD_1") {      // tombé dans une fosse : il rend sa place à ceux qui attendent
                if (e.engage) { combat->retirer(i.first); e.engage = false; e.visible = false; }
                continue;
            }
            if (!e.engage && (e.p.x || e.p.z)) e.engage = terrain && engager(e);
            Adversaire* a = e.engage ? combat->trouver(i.first) : nullptr;
            if (a && !a->vie_lue) { a->vie = vie_de(e); a->sante = e.sante > 0 ? e.sante : 100; a->vie_lue = true; }
            if (!a) {                      // pas de sol sous lui : à côté du lieu du délit, sinon il ne compte plus
                if (!e.p.x && !e.p.z) continue;
                if (combat->complet()) continue;     // il attend son tour
                e.sans_sol += dt;
                if (e.sans_sol > 1.5f && terrain) e.engage = combat->engager(i.first, e.modele, V3{delit_cas_.ou.x, e.p.y, delit_cas_.ou.z}, *terrain);
                if (e.sans_sol > 4) { e.mort = true; signaux.push_back({i.first, "entity::DESTROYED"}); }
                continue;
            }
            a->gele = e.suspendu || !e.visible;
            a->cache = !e.visible;
            a->camp = e.chaines["AI_TEAM"] == "EVIL_2" ? 2 : 1;
            { const auto g = e.chaines.find("GROUP_TACTIC"); if (g != e.chaines.end() && a->groupe != g->second) a->groupe = g->second; }
            auto priorite = [&](const char* n, float sinon) { auto p = e.priorites.find(n); return p == e.priorites.end() ? sinon : p->second; };
            a->passif = priorite("COMMANDO_MELEE", 1) <= 0;
            suivre_armes(e, *a);
            a->fuit = priorite("REPEL", 0) > 0 && e.variables["REPEL.REPELLER0_ENABLED"] > 0;
            a->erre = priorite("CHICKEN_RUN", 0) > 0;
            if (a->erre) {
                a->piquet = {e.variables["TETHER.TETHER_POINT_X"], e.variables["TETHER.TETHER_POINT_Y"], e.variables["TETHER.TETHER_POINT_Z"]};
                a->laisse = std::max(5.f, e.variables.count("TETHER.TETHER_DISTANCE") ? e.variables["TETHER.TETHER_DISTANCE"] : 30.f);
            }
            if (e.ordre) { if (a->geste != e.geste || a->boucle != e.boucle) a->fini = false; a->geste = e.geste; a->boucle = e.boucle; a->va = e.va; a->court = e.court; if (!a->fuit) a->but = e.but; e.ordre = false; }
            else e.va = a->va;
            descendre_de_voiture(e, a, dt * lenteur());
            const bool rival = e.variables["RIVAL"] != 0;
            if (a->rival != rival) a->rival = rival;
            if (a->sante < e.sante - 0.5f) signaux.push_back({i.first, "entity::DAMAGED"});
            if (a->etat == Adversaire::ENGLUE && e.etat != Adversaire::ENGLUE) signaux.push_back({i.first, "entity::BEING_WEBBED"});
            if (a->etat == Adversaire::HORS_COMBAT) { e.mort = true; signaux.push_back({i.first, "entity::DESTROYED"}); }
            e.sante = a->sante;
            e.etat = a->etat;
            e.p = a->pieds + V3{0, 1, 0};
        }
        // Ce qui flotte : poussée vers GRAVITY_VECTOR, freinée par l'air.
        auto g = e.champs.find("GRAVITY_VECTOR");
        if (!e.tient && e.variables["ENABLED"] != 0 && (g != e.champs.end() || e.variables["GRAVITY"] != 0)) {
            const float d = dt * rythme;
            const float force = e.variables.count("GRAVITY_MULTIPLIER") ? e.variables["GRAVITY_MULTIPLIER"] : 1, frein = e.variables.count("DRAG_COEFFICIENT") ? e.variables["DRAG_COEFFICIENT"] : 1;
            e.elan = (e.elan + (g != e.champs.end() ? g->second : V3{0, -1, 0}) * (9.8f * force * d)) * std::exp(-frein * d);
            Impact sol;
            if (e.elan.y < 0 && terrain && terrain->sol(e.p + V3{0, 1, 0}, 1.25f - e.elan.y * d, sol) && e.p.y + e.elan.y * d < sol.point.y + 0.15f) {
                e.p.y = sol.point.y + 0.15f;     // posé par terre
                e.elan = {};
                if (e.rebond) { e.rebond = false; e.vitesse = 0; signaux.push_back({i.first, "entity::BOUNCED"}); }
            }
            e.p = e.p + e.elan * d;
        }
    }
    lancer_tirs(dt * rythme);          // (les réflexes y sont comptés à part)
    for (const auto& x : signaux) machine.signaler(x.first, x.second);
    cordes_.clear(); rubans_.clear();
    for (const Fiche_& i : rares_) if (i.e && i.e->boss && i.e->boss->filin) cordes_.push_back({i.e->boss->bouts[0], i.e->boss->bouts[1]});
    for (const Fiche_& i : rares_) {
        if (!i.e) continue;
        const Entite& e = *i.e;
        if (e.modele != "CORDE" || !e.visible) continue;
        if (e.suivi && e.fil.size() > 2) {                // une courbe par ses points : la traînée de la Chatte noire, les faisceaux qui ondulent
            const size_t n = e.fil.size();
            const auto la = [&](size_t i) { return std::fabs(e.fil[i].x) + std::fabs(e.fil[i].z) > 0.01f; };
            Ruban r;
            r.epais = e.tube == Entite::RUBAN ? e.epais : 2 * e.epais; r.teinte = e.teinte; r.opaque = e.opaque;
            for (size_t i = 0; i + 1 < n; i++) {
                const V3 p1 = e.fil[i], p2 = e.fil[i + 1], p0 = i && la(i - 1) ? e.fil[i - 1] : p1, p3 = i + 2 < n && la(i + 2) ? e.fil[i + 2] : p2;
                if (!la(i) || !la(i + 1) || norme(p2 - p1) > 60 || norme(p2 - p1) < 0.05f) continue;
                if (r.points.empty()) r.points.push_back(p1);
                for (int k = 1; k <= 6; k++) {
                    const float t = float(k) / 6, t2 = t * t, t3 = t2 * t;
                    r.points.push_back((p1 * 2 + (p2 - p0) * t + (p0 * 2 - p1 * 5 + p2 * 4 - p3) * t2 + (p1 * 3 - p0 - p2 * 3 + p3) * t3) * 0.5f);
                }
            }
            if (r.points.size() > 1) rubans_.push_back(std::move(r));
            continue;
        }
        const V3 a = e.noeuds[0] ? tenue(e.noeuds[0]) : e.bouts[0], b = e.noeuds[1] ? tenue(e.noeuds[1]) : e.bouts[1], d = b - a;
        if (scal(d, d) > 0.0001f && scal(d, d) < (e.tube ? 40000 : 400)) cordes_.push_back({a, b, e.tube, e.epais, e.teinte, e.opaque});
    }
}

// Les gestes que le script attend, lus dans l'état du héros. Boucle, cercle et tournoiement n'existent pas encore chez nous :
// se balancer tout près du marqueur les remplace.
void Monde::gestes(float dt) {
    if (etat_avant_ == Joueur::MUR && etat_ == Joueur::AIR) machine.signaler(heros_, "ai_signaller::TD_WALL_JUMP");
    etat_avant_ = etat_;
    V3 c;
    const bool la = etat_ == Joueur::FIL && cible(c) && norme(c - pieds_) < 14;
    geste_ = la ? geste_ + dt : 0;
    if (geste_ < 0.35f) return;
    geste_ = 0;
    for (const char* s : {"ai_signaller::TD_POLE_SWINGING", "ai_signaller::TD_LOOP", "ai_signaller::TD_ORBIT"}) machine.signaler(heros_, s);
}

// ------------------------------------------------------------------ entités

uint32_t Monde::creer(const std::string& chemin, const std::string& nom, const std::string& script) {
    const uint32_t n = ENTITE + prochain_++;
    Entite& e = entites_[n];
    naissances_++;
    e.numero = n;
    e.nom = majuscules(nom);
    e.modele = modele_de(chemin);
    if (est_figurant(e.modele)) {
        e.acteur = std::make_shared<Acteur>();
        if (!coulisses.modele(e.modele) && (!e.modele.compare(0, 4, "PED_") || e.modele == "COP" || est_principal(e.modele))) coulisses.demander(e.modele);
    }
    if (const FicheBoss* f = fiche_boss(e.modele)) { e.acteur = std::make_shared<Acteur>(); e.boss = std::make_shared<Boss>(); e.boss->fiche = f; }
    e.voyou = !e.modele.compare(0, 5, "THUG_") || squelette_de_voleur(e.modele);
    // Ceux qui n'ont ni fiche ni squelette connus sont joués par nos voyous.
    if (!e.boss) for (const char* x : {"SHOCKER_THUG", "DOC_OCK_THUG", "MYSTLILROBOT", "ARMORED_THUG", "JEWEL_THIEFA", "JEWEL_THIEFB", "MINION_LIZARD"}) e.voyou = e.voyou || e.modele == x;
    if (est_vehicule(e.modele)) {
        vehicules.ajouter(n, e.modele);
        if (!vehicules.gabarits.count(e.modele)) coulisses.demander(!e.modele.compare(0, 6, "V_CITY") ? e.modele : "MULTICAR_PACK");
    }
    e.script = script;
    auto g = gabarits_.find(e.modele);
    if (g != gabarits_.end()) { e.gabarit = &g->second; e.parties.resize(g->second.parties.size()); }
    if (attaches_.count(e.modele) && !e.boss) {
        e.instance = machine.instancier(e.modele, "ENX_MASTER_OBJECT", {n});
        if (e.modele == "ITM_MARKDEST") { e.naissant = true; e.visible = false; }
    }
    return n;
}

void Monde::supprimer(uint32_t n) {
    auto i = entites_.find(n);
    if (i == entites_.end()) return;
    //     machine.signaler(n, "entity::DESTROYED");
    if (porte_ == n) porte_ = 0;
    if (i->second.instance) machine.detruire(i->second.instance);
    if (i->second.engage && combat) combat->retirer(n);
    if (Vehicule* v = vehicules.trouver(n)) {
        if (monture_ == n) descendre();
        for (uint32_t x : v->sieges) if (Entite* e = entite(x)) e->voiture = 0;
        vehicules.retirer(n);
    } else if (Vehicule* w = vehicules.trouver(i->second.voiture)) w->sieges[i->second.siege] = 0;
    for (auto c = comportements_.begin(); c != comportements_.end();) {
        if (c->second.entite == n) { machine.detruire(c->second.instance); c = comportements_.erase(c); } else ++c;
    }
    for (auto x = suivis_.begin(); x != suivis_.end();) x = x->second.entite == n ? suivis_.erase(x) : std::next(x);
    for (auto d = declencheurs_.begin(); d != declencheurs_.end();) {
        if (d->second.entite == n) { machine.oublier(d->first); d = declencheurs_.erase(d); } else ++d;
    }
    if (i->second.boss && i->second.instance) {           // ses effets partent avec lui
        machine.detruire(i->second.instance);
        i->second.instance = 0;
        std::vector<uint32_t> l;
        for (const auto& x : entites_) if (x.second.script == i->second.modele && est_effet(x.second.modele)) l.push_back(x.first);
        for (uint32_t x : l) supprimer(x);
    }
    machine.oublier(n);
    for (auto* l : {&gens_, &objets_du_monde_, &decors_, &rares_}) for (Fiche_& x : *l) if (x.n == n) x.e = nullptr;
    entites_.erase(i);
}

Monde::Etat* Monde::partie(uint32_t n, const std::string& nom, Entite** quelle) {
    Entite* e = entite(n);
    if (e && e->decor) {
        for (size_t k = 0; k < e->parties.size(); k++) if (e->decor->objet.parties[k].nom == nom) { if (quelle) *quelle = e; return &e->parties[k]; }
        return nullptr;
    }
    if (!e || !e->gabarit) return nullptr;
    for (size_t k = 0; k < e->parties.size(); k++) if (e->gabarit->parties[k].nom == nom) { if (quelle) *quelle = e; return &e->parties[k]; }
    return nullptr;
}

V3 Monde::tourner(uint32_t n, V3 v, bool inverse) const {
    V3 d;
    if (n == heros_) d = avant_;
    else if (const Vehicule* x = vehicules.trouver(n)) d = x->dir;
    else {
        auto i = entites_.find(n);
        const Adversaire* a = i != entites_.end() && i->second.engage && combat ? combat->trouver(n) : nullptr;
        if (i != entites_.end() && i->second.acteur) d = i->second.acteur->avant; else if (a) d = a->avant; else return v;
    }
    d.y = 0;
    if (scal(d, d) < 0.01f) return v;
    d = unite(d);
    if (inverse) d.x = -d.x;
    return {v.x * d.z + v.z * d.x, v.y, v.z * d.z - v.x * d.x};
}

// Un ballon tire vers le haut (« GRAVITY_VECTOR » 0, 1, 0) ; une mallette pend au bout du bras.
template <class E> static bool vers_le_ciel(const E& e) { const auto g = e.champs.find("GRAVITY_VECTOR"); return g != e.champs.end() && g->second.y > 0; }

V3 Monde::position(uint32_t n) const {
    V3 p;
    auto tourne = [&](uint32_t m) { return p.x || p.y || p.z ? tourner(m, p) : p; };      // rien à tourner au premier maillon
    for (int k = 0; k < 8 && n; k++) {
        if (n == heros_) return tourne(n) + pieds_ + V3{0, 1, 0};
        if (n == CAMERA || n == marky_) return oeil_ + axes_[0] * p.x + axes_[1] * p.y + axes_[2] * p.z;
        if (n >> 24 == OS >> 24) { M4 m; return repere_os(n, m) ? m.point(p) : p + tenue(n); }
        if (n >> 24 == PARTIE >> 24) return p + point_partie(n);
        if (n >> 24 == PIECE >> 24) return tourne(ENTITE + (n >> 6 & 0x3FFFF)) + place_piece(n);
        auto i = entites_.find(n);
        if (i == entites_.end()) break;
        const Entite& e = i->second;
        if (e.acteur) return tourne(n) + e.acteur->pieds + V3{0, e.boss ? 0.95f : 1.f, 0};
        if (e.engage && combat) if (const Adversaire* a = combat->trouver(n)) return tourne(n) + a->pieds + V3{0, 1, 0};
        if (e.tient) return p + tenue(e.tient) + V3{0, vers_le_ciel(e) ? 1.15f : 0.f, 0};      // au bout de sa ficelle
        p = tourne(n) + i->second.p;
        n = i->second.parent;
    }
    return p;
}

bool Monde::repere_os(uint32_t n, M4& m) const {
    const size_t k = n - OS;
    if (n >> 24 != OS >> 24 || k >= os_.size()) return false;
    return repere_de(os_[k].first, os_[k].second, m);
}

bool Monde::repere_de(uint32_t n, const std::string& os_voulu, M4& m) const {
    std::string nom = os_voulu;
    for (char& c : nom) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    auto prendre = [&](const Squelette& s, const std::vector<M4>& os, const M4& place) {
        const int i = s.trouver(nom);
        if (i < 0 || size_t(i) >= os.size()) return false;
        m = composer(os[size_t(i)], place);
        return true;
    };
    if (n == heros_) return corps_heros.squelette && corps_heros.os && prendre(*corps_heros.squelette, *corps_heros.os, corps_heros.place);
    const auto e = entites_.find(n);
    if (e == entites_.end()) return false;
    if (const Acteur* a = e->second.acteur.get()) return a->modele && prendre(a->modele->p.squelette, a->corps.os, a->repere);
    const Adversaire* a = e->second.engage && combat ? combat->trouver(e->first) : nullptr;
    const Corps* c = a ? combat->corps(*a) : nullptr;
    return c && prendre(combat->personnage(*a)->squelette, c->os, a->repere);
}

V3 Monde::tenue(uint32_t n) const {
    if (n >> 24 != OS >> 24) return position(n);
    if (M4 m; repere_os(n, m)) return {m.m[3][0], m.m[3][1], m.m[3][2]};
    const size_t k = n - OS;
    if (k >= os_.size()) return {};
    const std::string& os = os_[k].second;
    if (os_[k].first == heros_) {
        const std::string g = majuscules(os);
        return g.find(" L HAND") != std::string::npos ? mains[0] : g.find(" R HAND") != std::string::npos ? mains[1] : pieds_ + V3{0, 1.6f, 0};
    }
    auto e = entites_.find(os_[k].first);
    if (e == entites_.end()) return {};
    if (e->second.acteur) return e->second.acteur->os(os);
    const Adversaire* a = e->second.engage && combat ? combat->trouver(e->first) : nullptr;
    return a ? combat->os(*a, os) : position(e->first);
}

std::vector<Monde::Poi> Monde::pois() const {
    std::vector<Poi> l;
    for (const auto& s : suivis_) {
        const auto e = entites_.find(s.second.entite);
        if (e != entites_.end() && position(s.second.entite).y < -900) continue;      // rangé hors du monde (le repère « rond » de CITY : le nôtre le remplace)
        if (!s.second.visible || e == entites_.end() || (conte_.phase == EN_COURS && s.first < suivis_avant_ && e->second.script == "CITY")) continue;      // pendant une mission, pas les buts d'avant elle
        l.push_back({position(s.second.entite) + s.second.ecart, s.second.icone, s.second.plan, s.second.metres, s.second.eclair, s.second.pose});
    }
    V3 etape;
    if (defi_ >= 0 && cible(etape)) {                    // l'étape suivante de la course : un seul symbole, de la couleur de ses anneaux
        l.erase(std::remove_if(l.begin(), l.end(), [&](const Poi& p) { return norme(p.ou - etape) < 4; }), l.end());
        l.push_back({etape, 6, true, true});
    }
    return l;
}

void Monde::points_du_plan(float rayon, std::vector<Point>& l, bool tout) const {
    l.clear();
    if (tout) for (const auto& i : entites_) {
        const Entite& e = i.second;
        const bool jeton = e.modele == "ITM_MARKBONUS";
        if (!e.visible || e.parties.empty() || !e.parties[0].visible || (!jeton && e.modele != "ITM_MARKGEN")) continue;
        if (std::fabs(e.p.x - pieds_.x) > rayon || std::fabs(e.p.z - pieds_.z) > rayon) continue;
        l.push_back({e.p, jeton ? M_JETON : e.nom.find("TRICK") != std::string::npos ? M_COURSE : M_ASTUCE});
    }
    for (const Poi& p : pois()) if (p.plan) l.push_back({p.ou, M_DELIT, p.icone});
    for (const auto& s : suivis_) {                       // montrés sur la boussole seulement
        const auto e = entites_.find(s.second.entite);
        if (!s.second.visible && s.second.plan && s.second.icone < 10 && e != entites_.end() && position(s.second.entite).y > -900 && !(conte_.phase == EN_COURS && s.first < suivis_avant_ && e->second.script == "CITY")) l.push_back({position(s.second.entite), M_DELIT, s.second.icone});
    }
    for (V3 qui : appels()) l.push_back({qui, M_DELIT, 0});
    if (cible_ && entites_.count(cible_)) l.push_back({position(cible_), M_CIBLE});
    V3 ou;
    std::string nom;
    if (phase_ != EN_COURS && rendez_vous(ou, nom)) l.push_back({ou, M_CIBLE, 9});      // les missions l'éteignent le temps qu'elles durent
    const std::vector<V3> comptoirs = magasin.places();
    if (tout) for (const V3& p : comptoirs) l.push_back({p, M_MAGASIN});
    if (!comptoirs.empty() && !achat_attendu().empty())   // un achat fait partie de la liste : le magasin le plus proche
        l.push_back({*std::min_element(comptoirs.begin(), comptoirs.end(), [&](V3 a, V3 b) { return norme(a - pieds_) < norme(b - pieds_); }), M_CIBLE});
}

// Les districts tiennent dans une grille de 150 m, du nord (x négatif) au sud de l'île ; une lettre par case. Limites mesurées sur le jeu,
// à une demi-case près le long des quelques bords en biais.
const char* Monde::district(V3 p) {
    static const char* const CASES[13] = {
        ".......YYYYYYYYYYYY....MMJJJJ.............", "...................PPPPMMJJJJ.............", "...................PPPPMMJJHH......CCCC...",
        "...1111XXXXSSSSSSSSPPPPMMJJHHEEEEEECCCC...", "...1111XXXXSSSSSSSSPPPPLLIIHHEEEEEE.......", "...1111XXXXRRRRRRRRPPPPLLIIGGGEEEEE.......",
        "2221111XXXXRRRRRRRROOOOLLIIGGGEEEEE.......", "222000WWWWWWWRRRRRROOOOLLIFFFEDDDEE.......", "222000WWWWWWWUUUUQQNNNNKKFFFFDDDD.........",
        "222000WWWWWWWUUUUQQNNNNKKFFFF..........AA.", "222ZZZZVVVVTTTTQQQQNNNNKK..........BBBBAA.", "222ZZZZVVVVTTTTQQQQNNNN............BBBB...",
        "222ZZZZVVVVTTTTQQQQNNNN..................."};
    static const char* const NOMS[29] = {"LIBERTY ISLAND", "ELLIS ISLAND", "GOVERNORS ISLAND", "FC", "FINANCIAL DISTRICT", "TRIBECA", "CIVIC CENTER", "CHINATOWN", "SOHO", "LOWER EAST SIDE",
        "WEST VILLAGE", "GREENWICH VILLAGE", "EAST VILLAGE", "CHELSEA", "FLAT IRON", "GRAMERCY", "GARMENT DISTRICT", "MIDTOWN", "TUDOR CITY", "LOWER WEST SIDE", "THEATER DISTRICT",
        "UPPER WEST SIDE", "CENTRAL PARK", "UPPER EAST SIDE", "ROOSEVELT ISLAND", "MORNINGSIDE", "MANHATTAN VILLAGE", "EL BARRIO", "HARLEM"};
    const int c = int(std::floor((p.x + 2250) / 150)), r = int(std::floor((1200 - p.z) / 150));
    if (c < 0 || c >= 42 || r < 0 || r >= 13) return nullptr;
    const char k = CASES[r][c];
    return k == '.' ? nullptr : NOMS[k >= 'A' ? k - 'A' : 26 + k - '0'];
}

int Monde::quartier(V3 p) const {
    float mieux = 1e30f;
    int n = 0;
    for (const auto& s : scripts_) {
        if (s.first[0] == 'Z') continue;                  // la mer : partout, donc nulle part
        const float dx = std::max({s.second.x0 - p.x, p.x - s.second.x1, 0.f}), dz = std::max({s.second.z0 - p.z, p.z - s.second.z1, 0.f});
        // À l'intérieur de plusieurs boîtes : celle dont le centre est le plus proche.
        const float cx = p.x - (s.second.x0 + s.second.x1) / 2, cz = p.z - (s.second.z0 + s.second.z1) / 2;
        const float d = std::hypot(dx, dz) * 1000 + std::hypot(cx, cz);
        if (d < mieux) { mieux = d; n = std::atoi(s.first.c_str() + 1); }
    }
    return n;
}

// ------------------------------------------------------------------ une image

bool Monde::avancer(V3 pieds, bool action, float dt) {
    dt = std::min(dt, 0.1f);
    // Transporté par un script, le héros n'a pas parcouru le chemin : ne pas compter les déclencheurs entre les deux.
    if (transport) apres_transport_ = 5;
    if (apres_transport_ > 0) { apres_transport_--; pieds_ = pieds; }
    const V3 trajet = pieds - pieds_;
    const float long_ = norme(trajet);
    const int pas = long_ < 30 ? std::min(8, 1 + int(long_ / 0.8f)) : 1;       // à grande vitesse, un jeton ne passe pas entre deux images
    const V3 depart = pas > 1 ? pieds_ : pieds;
    pieds_ = pieds;
    temps_ += dt;
    particules.avancer(dt * lenteur());
    bulle_reste = std::max(0.f, bulle_reste - dt);
    gain_reste = std::max(0.f, gain_reste - dt);
    consigne_reste = std::max(0.f, consigne_reste - dt);
    conseiller(dt);
    if (consigne_finie_ && consigne_reste <= 0) { consigne.clear(); consigne_finie_ = false; }
    for (auto& s : sons_) {
        s.second.reste = std::max(0.f, s.second.reste - dt);
        if (s.second.boucle && s.second.voix >= 0 && s.second.entite && s.second.entite != heros_ && bruiteur) bruiteur->suivre(s.second.voix, position(s.second.entite), s.second.volume);
    }
    if (!musicien_ && machine.charge("CITY")) musicien_ = machine.instancier("CITY", "music_manager", {});      // il écoute les signaux des missions
    // Un script arrêté en route n'éteint pas sa musique : elle s'en va deux secondes après lui.
    const bool calme = phase_ == REPOS && conte_.phase == REPOS && defi_ < 0 && scene.empty();
    calme_ = calme ? calme_ + dt : 0;
    if (calme && calme_ > 2 && calme_ - dt <= 2) {
        if (const auto s = sons_.find(musique_); s != sons_.end() && s->second.script != "CITY") { if (bruiteur) bruiteur->taire_musique(2); musique_ = 0; }
        uint32_t n;
        std::memcpy(&n, &machine.partage(0)[0x758], 4);
        machine.signaler(n, "entity::GENERIC_SIGNAL_2");
    }

    // Scripts des quartiers proches. Un seul par image : leur mise en route crée beaucoup d'objets.
    std::vector<std::string> loin;
    bool lance = false;
    for (auto& s : scripts_) {
        const float d = std::hypot(std::max({s.second.x0 - pieds.x, pieds.x - s.second.x1, 0.f}), std::max({s.second.z0 - pieds.z, pieds.z - s.second.z1, 0.f}));
        if (!actifs_.count(s.first)) {
            if (d < PRES && !lance && !sommaires_.count(s.first)) { lance = true; if (machine.charger(s.first, Vue(s.second.octets))) actifs_.insert(s.first); }
        } else if (d > OUBLI) loin.push_back(s.first);
    }
    for (const std::string& n : loin) { actifs_.erase(n); eteindre(n); }

    // Le héros entre ou sort.
    std::vector<std::pair<uint32_t, bool>> passages;
    for (auto& d : declencheurs_) {
        const V3 c = d.second.entite ? position(d.second.entite) : d.second.p;
        bool dedans = false;
        // Le script vient de le reposer ailleurs, parfois sur le héros qu'il a lui-même déplacé : c'est une arrivée, pas une suite.
        if (d.second.dedans && d.second.zone.vide() && norme(c - d.second.avant) > 2 * d.second.rayon + 4) d.second.dedans = false;
        d.second.avant = c;
        if (!d.second.actif) continue;
        if (!d.second.zone.vide()) dedans = dans(d.second, depart, pieds);
        else for (int k = 1; k <= pas && !dedans; k++) dedans = vers_segment(depart + (pieds - depart) * (float(k) / float(pas)), 1.8f, c) <= d.second.rayon;
        if (dedans != d.second.dedans) { d.second.dedans = dedans; d.second.entendu = false; passages.push_back({d.first, dedans}); }
        else if (dedans && !d.second.entendu && conte_.phase == EN_COURS && conte_.script[0] == 'T') passages.push_back({d.first, true});      // arrivé avant que le script n'écoute
    }
    // Les adversaires aussi, là où le script le demande : ceux qu'on jette dans une fosse. Un seul à la fois par zone, comme « qui l'a franchi » le veut.
    for (auto& d : declencheurs_) {
        if (d.second.dedans) d.second.qui = 0;
        if (!d.second.tous || !d.second.actif || d.second.dedans) continue;
        if (d.second.relit > 0) { d.second.relit--; continue; }       // le script lit le nom de l'entrant aux images suivantes
        bool pris = false;
        for (const Fiche_& f : gens_) {
            if (!f.e || !f.e->voyou || !f.e->visible) continue;
            const std::pair<uint32_t, const Entite&> e{f.n, *f.e};
            const V3 q = position(e.first), c = d.second.entite ? position(d.second.entite) : d.second.p;
            const bool dedans = !d.second.zone.vide() ? dans(d.second, q, q) : norme(q - c) <= d.second.rayon;
            if (!dedans) d.second.autres.erase(e.first);
            else if (!pris && d.second.autres.insert(e.first).second) { pris = true; d.second.relit = 3; d.second.qui = e.first; passages.push_back({d.first, true}); }
        }
    }
    for (const auto& p : passages) {
        const bool oui = machine.signaler(p.first, p.second ? "trigger::ENTER" : "trigger::LEAVE");
        if (auto d = declencheurs_.find(p.first); d != declencheurs_.end()) d->second.entendu = oui;
    }

    grand_reste = std::max(0.f, grand_reste - dt);
    for (size_t i = 0; i < drapeaux_.size();) { if ((drapeaux_[i].reste -= dt) > 0) { i++; continue; } ecrire_partagee(0, drapeaux_[i].gv, 0); drapeaux_.erase(drapeaux_.begin() + long(i)); }
    // On vient d'entrer dans un district, et on y reste : son nom s'affiche, une fois.
    pancarte.t = std::min(PANCARTE, pancarte.t + dt);
    if (scene.empty() && voile < 0.1f && !bandeau.chapitre) {
        const char* ici = terrain && terrain->dans_une_salle(pieds_) ? district_vu_ : district(pieds_);
        if (ici != district_) { district_ = ici; district_t_ = 0; }
        if (ici && ici != district_vu_ && (district_t_ += dt) > 0.5f) { district_vu_ = ici; pancarte.nom = ici; pancarte.t = 0; }
    }
    if (chrono.marche && !chrono.gele) chrono.t = chrono.rebours ? std::max(0.f, chrono.t - dt) : chrono.t + dt;
    gestes(dt);
    bouger(dt);
    parole_ = std::max(0.f, parole_ - dt);
    if (defi_ < 0) {
        poser_defis();
        proche_ = -1;
        for (auto& d : defis_) if (d.second.marqueur && vers_segment(pieds, 1.8f, d.second.cas.ou) < 2.5f) proche_ = d.first;
        if (proche_ >= 0 && (phase_ == EN_COURS || conte_.phase == EN_COURS)) { proche_ = -1; invite = "COURSE : " + texte(215); }
        else if (proche_ >= 0) invite = fiche(proche_);
        else if (!invite.compare(0, 7, "COURSE ")) invite.clear();
    }

    // Aucun ralenti du jeu ne dure : un script coupé en route ne doit pas laisser le héros figé.
    lent_ = rythme < 0.99f ? lent_ + dt : 0;
    if (lent_ > 10) rythme = std::min(1.f, rythme + dt);
    magasin.avancer(dt);
    conter(dt);
    if (conte_.phase == REPOS || phase_ != REPOS) delits(dt);
    vivre(dt);

    // Le bouton : fermer un texte, sinon actionner l'interrupteur le plus proche.
    bool pris = false;
    if (action && bulle_reste > 0) { bulle_reste = 0; pris = true; }
    else if (action && !permis().bouger) pris = true;        // commandes verrouillées : une scène se joue
    else if (action && proche_ >= 0 && defi_ < 0) { lancer_defi(proche_); pris = true; }
    else if (action && aide_.proche && ecoute_les_passants()) { accepter_aide(); pris = true; }
    else if (action && bouton_) {
        const uint32_t n = bouton_;
        const bool marche = allumes_[n] = !allumes_[n], seul = !machine.ecoute(n, "switch_obj::SWITCH_TOGGLE");
        const bool allume = (marche || seul) && machine.signaler(n, "switch_obj::SWITCH_ON"), bascule = machine.signaler(n, "switch_obj::SWITCH_TOGGLE");
        pris = allume || bascule;
    } else if (action && (!invite.empty() || !consigne.empty())) {        // l'invite d'une borne d'arcade est écrite comme une consigne
        uint32_t mieux = 0;
        float d = 3.5f;
        for (auto& e : entites_) if (e.second.modele == "SWITCH") { const float x = vers_segment(pieds, 1.8f, position(e.first)); if (x < d) { d = x; mieux = e.first; } }
        if (mieux) { machine.signaler(mieux, "switch_obj::SWITCH_TOGGLE"); pris = true; }
        else pris = (invite_porter_ && prendre_ou_poser()) || appuyer("SQUARE");
    } else if (action) pris = prendre_ou_poser() || appuyer("SQUARE");
    {
        const bool avant = bouton_ != 0;
        bouton_ = 0;
        float d = 3.2f;
        for (auto n = interrupteurs_.begin(); n != interrupteurs_.end();) {
            if (!piece(*n) && !entite(*n)) { n = interrupteurs_.erase(n); continue; }
            if (!piece(*n) && machine.ecoute(*n, "switch_obj::SWITCH_TOGGLE")) { ++n; continue; }      // un objet à bascule : son script tient l'invite
            const float x = vers_segment(pieds, 1.8f, position(*n));
            if (x < d && (machine.ecoute(*n, "switch_obj::SWITCH_ON") || machine.ecoute(*n, "switch_obj::SWITCH_TOGGLE"))) { d = x; bouton_ = *n; }
            ++n;
        }
        if (bouton_ && !avant && invite.empty() && consigne.empty()) invite = T_CARRE " : " + texte(223);
        else if (!bouton_ && avant) invite.clear();
    }
    if (invite.empty() && !porte_ && a_porter()) { invite = boutons("~counter") + " : PORTER"; invite_porter_ = true; }
    else if (invite_porter_ && (porte_ || !a_porter())) { invite.clear(); invite_porter_ = false; }

    recenser(dt);
    machine.avancer(dt);
    if (defi_ >= 0 && (defi_fini_ || !machine.charge(COURSE))) finir_defi();
    return pris;
}

// ------------------------------------------------------------------ affichage

void Monde::lots(const Entite& e, std::vector<Lot>& l) const {
    l.clear();
    const Gabarit& g = *e.gabarit;
    const float ca = std::cos(e.tour), sa = std::sin(e.tour);
    const V3 soleil = unite(lumiere.soleil);
    for (size_t k = 0; k < g.parties.size(); k++) {
        if (!e.parties[k].visible || g.parties[k].emetteur) continue;
        const float* t = e.parties[k].couleur;
        for (size_t i = 0; i < g.parties[k].lots.size(); i++) {
            if (lumiere.soir < 0.5f && g.parties[k].lots[i].texture.find("LAMPLITE") != std::string::npos) continue;      // les projecteurs d'un panneau, la nuit seulement
            Lot x = g.parties[k].lots[i];
            if (t[3] < 1 && x.melange < Melange::TRANSPARENT) x.melange = Melange::TRANSPARENT;
            const bool verre = x.melange == Melange::TRANSPARENT || x.melange == Melange::ADDITIF;
            const float taille = e.parties[k].echelle;
            if (taille != 1) for (SommetRendu& q : x.sommets) { q.x *= taille; q.y *= taille; q.z *= taille; }
            if (const V3 d = e.parties[k].ecart; d.x || d.y || d.z) for (SommetRendu& q : x.sommets) { q.x += d.x; q.y += d.y; q.z += d.z; }
            for (size_t s = 0; s < x.sommets.size(); s++) {
                const V3 n = g.parties[k].normales[i][s], r{n.x * ca + n.z * sa, n.y, n.z * ca - n.x * sa};
                V3 c;
                if (g.flotte) c = lumiere.direct * std::max(0.f, scal(r, soleil)) + lumiere.ambiant * 0.6f;
                else {                                    // les jetons luisent d'eux-mêmes, de jour comme de nuit
                    const float eclat = std::max(0.f, scal(r, soleil));
                    const float v = e.modele == "ITM_BILLBOARD_MJ" ? (1.35f - 0.45f * lumiere.soir) :            // aussi clair que le panneau de la ville qu'il remplace
                                    e.parent == marky_ ? 1.9f :                         // les titres du film, clairs de jour comme de nuit
                                    0.62f + 0.3f * std::fabs(r.y) + 0.35f * eclat + 0.8f * eclat * eclat * eclat * eclat;
                    c = !e.modele.compare(0, 3, "FX_") ? V3{1, 1, 1} : V3{v, v, v};
                }
                uint8_t* q = x.sommets[s].c;
                for (int j = 0; j < 3; j++) q[j] = uint8_t(borner(float(q[j]) * (&c.x)[j] * t[j], 0, 255));
                if (verre) q[3] = uint8_t(borner(float(q[3]) * t[3], 0, 255));
            }
            l.push_back(std::move(x));
        }
    }
}

void Monde::ranger_roles(const std::vector<Tenu>& l) {
    roles_en_scene.clear();
    for (const Tenu& r : l) {
        V3 p = r.pieds;
        Impact i;
        if (terrain && terrain->sol(p + V3{0, 1.2f, 0}, 3, i)) p = i.point;
        else if (norme(p) < 1 || norme(p - pieds_) > 400) continue;            // jamais posé dans la ville
        if (r.nom == "HERO") {
            if (heros_montre && !transport && norme(p - pieds_) < 150) { heros_place = true; heros_pieds = p; heros_avant = r.avant; }
            continue;
        }
        for (auto& x : entites_) {
            Entite& e = x.second;
            if (e.nom != r.nom || e.script != conte_.script || (!e.acteur && !e.voyou)) continue;
            e.p = p + V3{0, 1, 0};
            if (e.acteur) { e.acteur->pieds = p; e.acteur->avant = r.avant; e.acteur->pose = false; e.acteur->va = false; }
            if (e.engage && combat) if (Adversaire* a = combat->trouver(x.first)) { a->pieds = a->sur = p; a->avant = r.avant; a->vitesse = {}; }
        }
    }
}

void Monde::montrer(V3 oeil, float cap) {
    oeil_ = oeil;
    objets_.clear();
    lueurs_.clear();
    ecran_[0] = {};
    const V3 avant = marky_vue_.active ? V3() : V3{std::sin(cap), 0, std::cos(cap)};       // la caméra d'une scène regarde parfois droit vers le bas : ne rien écarter
    std::vector<std::pair<float, uint32_t>> l;
    int acteurs = 0;
    // L'explosion verte du canon : un éclair, puis un nuage qui s'étale et se dissipe.
    for (const Souffle& q : souffles_) for (int k = 0; k < 18 && q.t < 5; k++) {
        const float g = float(k) * 2.4f, r = 0.6f + 0.28f * float(k), loin = (1 - std::exp(-2.2f * q.t)) * r, vie = std::max(0.f, 1 - q.t / 5), eclat = std::max(0.f, 1 - q.t * 3);
        const V3 p = q.p + V3{std::sin(g) * loin, 0.4f + 0.35f * loin * float(k % 3) * 0.6f + 0.5f * q.t * float(k % 2), std::cos(g) * loin};
        lueurs_.push_back({p, 1.1f + 1.7f * std::min(1.f, q.t * 1.5f) + 2.5f * eclat, {uint8_t(70 + 170 * eclat), uint8_t(150 + 105 * eclat), uint8_t(60 + 150 * eclat), uint8_t(150 * vie * vie + 90 * eclat)}});
    }
    relayer_effets();
    for (const Tir& q : tirs_) {
        if (*q.vol) if (const auto s = effet(q.vol)) {
            const V3 z = unite(q.v), x = unite(vect(std::fabs(z.y) > 0.95f ? V3{1, 0, 0} : V3{0, 1, 0}, z)), y = vect(z, x);
            particules.montrer(uint64_t(3) << 60 | q.n, s, M4{{{x.x, x.y, x.z, 0}, {y.x, y.y, y.z, 0}, {z.x, z.y, z.z, 0}, {q.p.x, q.p.y, q.p.z, 1}}});
            continue;
        }
        lueurs_.push_back({q.p, q.rayon, {q.couleur[0], q.couleur[1], q.couleur[2], q.couleur[3]}});
    }
    for (const Fiche_& f : objets_du_monde_) {
        if (!f.e) continue;
        const std::pair<uint32_t, Entite&> i{f.n, *f.e};
        Entite& e = *f.e;
        if (e.voiture || (e.boss && scene_a_l_image)) continue;
        if (scene_a_l_image && !e.nom.empty() && roles_en_scene.count(e.nom)) continue;
        if (e.acteur && e.visible && e.acteur->modele && e.acteur->pose && acteurs < ACTEURS && (e.p.x || e.p.z)) {
            Acteur& a = *e.acteur;
            const V3 d = a.pieds - oeil;
            if (scal(d, d) > 120 * 120 || scal(d, avant) < -4) continue;
            if (e.boss && montrer_boss(e)) continue;
            a.habiller(lumiere);
            if (e.boss && !e.boss->arme && e.modele == "RHINO") montrer_arme(e);
            Objet o;
            o.nom = "ACTEUR" + std::to_string(acteurs++);
            o.lots = &a.corps.lots; o.images = &a.modele->p.images;
            o.boite.ajouter(a.pieds - V3{1.5f, 0.5f, 1.5f}); o.boite.ajouter(a.pieds + V3{1.5f, 2.5f, 1.5f});
            o.modele = i.first & 0xFFFFFF; o.version = ++version_;
            acteurs_.push_back(o);
            continue;
        }
        if (!e.gabarit && e.visible && !e.modele.compare(0, 3, "PS_")) {              // un effet que le script a posé là
            const V3 p = position(i.first), d = p - oeil;
            if (norme(d) > std::min(e.portee, 150.f)) continue;
            M4 m;
            if (scal(e.avant, e.avant) > 0.1f && scal(e.haut, e.haut) > 0.1f) { const V3 z = unite(e.avant), x = unite(vect(e.haut, z)), y = vect(z, x); m = M4{{{x.x, x.y, x.z, 0}, {y.x, y.y, y.z, 0}, {z.x, z.y, z.z, 0}, {0, 0, 0, 1}}}; }
            for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) m.m[a][b] *= e.echelle;
            m.m[3][0] = p.x; m.m[3][1] = p.y; m.m[3][2] = p.z;
            particules.montrer(uint64_t(e.relances & 0xFFFF) << 40 | uint64_t(i.first) << 8 | 0xFF, effet(e.modele, e.script), m, 1, nullptr, e.coupe);
            continue;
        }
        if (e.gabarit && (e.modele == "FX_WHITESCREEN" || e.modele == "FX_BLACKSCREEN")) {
            if (e.visible && !e.parties.empty()) { float& o = e.modele == "FX_WHITESCREEN" ? ecran_[0].x : ecran_[0].y; o = std::max(o, e.parties[0].couleur[3]); }
            continue;
        }
        if (!e.gabarit || !e.visible) continue;
        const V3 p = position(i.first), d = p - oeil;
        const float loin = norme(d);
        const bool forme = !e.modele.compare(0, 3, "FX_");            // une sphère qui grandit peut nous contenir
        if (loin > e.portee || (!forme && scal(d, avant) < -12)) continue;
        if (e.modele == "ITM_MARKSKILL") e.tour = std::atan2(-d.x, -d.z);          // le pictogramme regarde le joueur
        // Émetteurs de particules : une lueur de la couleur que le script leur donne, sinon celle de l'objet.
        bool montre = false;
        for (size_t k = 0; k < e.parties.size(); k++) {
            const Morceau_& m = e.gabarit->parties[k];
            const Etat& q = e.parties[k];
            if (!q.visible) continue;
            if (!m.emetteur) { montre = montre || !m.lots.empty(); continue; }
            const bool eclair = m.nom == "PS_ON" || m.nom == "PS_OFF";
            const float* c = q.couleur;
            for (int vue = 1; vue >= 0; vue--)
                for (size_t j = 0; j < e.parties.size() && c[0] + c[1] + c[2] > 2.99f; j++) if (e.parties[j].visible || !vue) c = e.parties[j].couleur;
            const float force = eclair ? 0.8f - q.age : m.nom == "PS_DISABLE" ? 0.15f : 0.34f + 0.06f * std::sin(temps_ * 3 + p.x);
            if (force <= 0) continue;
            if (!m.systeme.empty() && loin < 100) if (const auto s = effet(m.systeme, e.script)) {
                M4 ici = M4();
                for (int j = 0; j < 3; j++) ici.m[j][j] = e.echelle;
                const float ct = std::cos(e.tour), st = std::sin(e.tour);
                ici = composer(ici, M4{{{ct, 0, -st, 0}, {0, 1, 0, 0}, {st, 0, ct, 0}, {p.x, p.y, p.z, 1}}});
                const float teinte[3] = {c[0], c[1], c[2]};
                particules.montrer(uint64_t(i.first) << 8 | k, s, composer(m.pose, ici), 1, teinte);
                continue;
            }
            const float r = (eclair ? 2.4f : 1.35f) * e.echelle + loin * 0.011f;      // de loin, un point brillant
            lueurs_.push_back({p, r, {uint8_t(c[0] * 128), uint8_t(c[1] * 128), uint8_t(c[2] * 128), uint8_t(255 * force)}});
        }
        if (montre) l.push_back({forme ? 0 : loin, i.first});
    }
    ecran_[1] = ecran_[0];
    std::sort(l.begin(), l.end());
    if (l.size() > size_t(PLACES)) l.resize(size_t(PLACES));

    std::set<uint32_t> voulues;
    for (const auto& x : l) voulues.insert(x.second);
    for (Place& p : places_) if (p.entite && !voulues.count(p.entite)) { if (Entite* e = entite(p.entite)) e->place = -1; p.entite = 0; }
    for (const auto& x : l) {
        Entite& e = *entite(x.second);
        if (e.place >= 0) continue;
        for (int k = 0; k < PLACES; k++) if (!places_[k].entite) { places_[k].entite = x.second; e.place = k; e.refaire = true; break; }
    }
    for (int k = 0; k < PLACES; k++) {
        Place& p = places_[k];
        Objet o;
        o.nom = "ENTITE" + std::to_string(k);
        if (p.entite) {
            Entite& e = *entite(p.entite);
            const V3 c = position(p.entite) + (e.gabarit->flotte ? V3{0, 0.12f * std::sin(temps_ * 1.1f + e.p.x), 0} : V3{});
            const bool proche = e.vitesse && norme(c - oeil) < 30;                 // de près, l'éclat suit la rotation
            if (e.refaire) { lots(e, p.lots); p.modele = modele_suivant_++; }
            else if (e.change || proche) { lots(e, p.lots); p.version++; }
            e.refaire = e.change = false;
            const float s = e.echelle, ca = std::cos(e.tour) * s, sa = std::sin(e.tour) * s;
            o.place = M4{{{ca, 0, -sa, 0}, {0, s, 0, 0}, {sa, 0, ca, 0}, {c.x, c.y, c.z, 1}}};
            if (scal(e.avant, e.avant) > 0.1f && scal(e.haut, e.haut) > 0.1f) {
                V3 z = unite(e.avant), x = unite(vect(e.haut, z)), y = vect(z, x);
                if (e.parent == marky_ || e.parent == CAMERA) for (V3* k : {&x, &y, &z}) *k = axes_[0] * k->x + axes_[1] * k->y + axes_[2] * k->z;
                o.place = M4{{{x.x * s, x.y * s, x.z * s, 0}, {y.x * s, y.y * s, y.z * s, 0}, {z.x * s, z.y * s, z.z * s, 0}, {c.x, c.y, c.z, 1}}};
            }
            const bool forme = !e.modele.compare(0, 3, "FX_");
            if (forme) for (int k = 0; k < 3; k++) { o.place.m[0][k] *= e.etire.x; o.place.m[1][k] *= e.etire.y; o.place.m[2][k] *= e.etire.z; }
            if (M4 os; !forme && repere_os(e.parent, os)) {         // porté par un os : sac à pizzas, boîte du client
                o.place.m[3][0] = e.p.x; o.place.m[3][1] = e.p.y; o.place.m[3][2] = e.p.z;
                o.place = composer(o.place, os);
            } else if (e.tient && !vers_le_ciel(e) && e.tient >> 24 == OS >> 24 && e.tient - OS < os_.size()) {      // pendu à une main : la mallette, dans le sens de la marche
                const V3 z = tourner(os_[e.tient - OS].first, {0, 0, 1}), x = unite(vect(V3{0, 1, 0}, z));
                o.place = M4{{{x.x * s, 0, x.z * s, 0}, {0, s, 0, 0}, {z.x * s, 0, z.z * s, 0}, {c.x, c.y, c.z, 1}}};
            }
            if (e.gabarit->flotte) {                      // un peu de gîte
                const float g = 0.05f * std::sin(temps_ * 0.8f + e.p.z);
                M4 r;
                r.m[0][0] = r.m[1][1] = std::cos(g); r.m[0][1] = std::sin(g); r.m[1][0] = -std::sin(g);
                o.place = composer(r, o.place);
            }
            float r = e.gabarit->rayon * s * (forme ? std::max(e.etire.x, std::max(e.etire.y, e.etire.z)) : 1);
            for (const Etat& q : e.parties) r = std::max(r, e.gabarit->rayon * s * q.echelle);
            o.boite.ajouter(c - V3{r, r, r}); o.boite.ajouter(c + V3{r, r, r});
            const uint32_t main = e.parent >> 24 == OS >> 24 ? e.parent : e.tient;
            const bool cache = corps_heros.cache && main >> 24 == OS >> 24 && main - OS < os_.size() && os_[main - OS].first == heros_;
            if (!p.lots.empty() && !cache) { o.lots = &p.lots; o.images = &e.gabarit->images; }
            o.modele = p.modele; o.version = p.version;
        }
        objets_.push_back(o);
    }
    montrer_decors(oeil, avant);
    for (auto& i : entites_) if (!i.second.armes.empty() && i.second.visible) montrer_armes(i.second, oeil);
    montrer_tombees(oeil);
    for (V3 qui : appels()) if (norme(qui - oeil) < 160) { const float r = 0.3f + 0.05f * std::sin(temps_ * 4) + norme(qui - oeil) * 0.004f; lueurs_.push_back({qui + V3{0, 1.45f, 0}, r, {255, 210, 60, 210}}); }
    vehicules.montrer(oeil, avant, objets_);
    for (const Objet& o : acteurs_) objets_.push_back(o);
    for (int k = acteurs; k < ACTEURS; k++) { Objet o; o.nom = "ACTEUR" + std::to_string(k); objets_.push_back(o); }
    acteurs_.clear();
    ranger_pantins();
}

// ------------------------------------------------------------------ partie

int Monde::jetons(Jeton j) const { return int(machine.partagee(1, PLACE_JETONS[j])); }

std::vector<Monde::Repere> Monde::liste() const {
    std::vector<Repere> r;
    for (const auto& e : entites_) r.push_back({e.second.nom, e.second.modele, position(e.first), e.second.visible});
    return r;
}

namespace { constexpr uint32_t MARQUE = 0x31504D53; }     // « SMP1 »

bool Monde::garder(const std::string& chemin) {
    // Écrite à côté puis renommée : une coupure ne perd pas la partie précédente.
    const std::string neuf = chemin + ".neuf";
    FILE* f = std::fopen(neuf.c_str(), "wb");
    if (!f) return false;
    const Octets& v = machine.partage(1);
    uint32_t somme = 0;
    for (uint8_t o : v) somme = somme * 31 + o;
    const uint32_t entete[4] = {MARQUE, uint32_t(v.size()), uint32_t(points), somme};
    bool ok = std::fwrite(entete, 4, 4, f) == 4 && std::fwrite(v.data(), 1, v.size(), f) == v.size();
    ok = !std::fclose(f) && ok;
    if (ok) { std::remove(chemin.c_str()); ok = !std::rename(neuf.c_str(), chemin.c_str()); }
    if (ok) a_garder = false;
    return ok;
}

bool Monde::reprendre(const std::string& chemin) {
    for (const std::string& c : {chemin, chemin + ".neuf"}) {
        FILE* f = std::fopen(c.c_str(), "rb");
        if (!f) continue;
        uint32_t e[4] = {}, somme = 0;
        Octets v(machine.partage(1).size());
        const bool ok = std::fread(e, 4, 4, f) == 4 && e[0] == MARQUE && e[1] == v.size() && std::fread(v.data(), 1, v.size(), f) == v.size();
        std::fclose(f);
        for (uint8_t o : v) somme = somme * 31 + o;
        if (!ok || somme != e[3]) continue;
        machine.partage(1) = v;
        points = int(e[2]);
        return true;
    }
    return false;
}

}  // namespace sm2
