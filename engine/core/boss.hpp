// Les personnages à part des missions d'histoire : la Chatte noire qui fuit de toit en toit, Rhino, Shocker, les robots de Mysterio,
// Octopus... Du disque viennent les trajets nommés, les animations, la table qui relie les gestes généraux aux animations, et les ordres
// des scripts (vie, services en marche, destinations). Le cerveau de combat est le nôtre : aucune règle du jeu d'origine n'est reprise.
#pragma once
#include "acteurs.hpp"

namespace sm2 {

constexpr uint8_t R_CHEMIN = 0x26;

// Un trajet nommé (« bc_jump_swing_path ») ou une zone (« shocker_arena_3 »).
struct Chemin {
    // Genres lus à la fin de la ressource. COURSE : au sol jusqu'à ce point ; SAUT et FIL : point de passage en l'air, atteint en `duree`
    // secondes ; POSE : retombée ; GRIMPE : arrivée sous un bord, puis rétablissement ; ANGLE et COIN : contour d'une zone.
    enum Genre { GRIMPE = 0, SAUT = 1, FIL = 2, POSE = 4, ANGLE = 5, COIN = 6, COURSE = 11 };
    struct Noeud { V3 p; int genre = COURSE; float duree = 0; };       // 0 : à calculer
    std::string nom;
    std::vector<Noeud> noeuds;
    bool lire(Vue v);
    bool zone() const { return !noeuds.empty() && (noeuds[0].genre == ANGLE || noeuds[0].genre == COIN); }
    bool dans(V3 p) const;                                             // pour une zone, vue de dessus
    V3 milieu() const;
    bool boucle() const;
    float longueur() const;                                            // tour compris si elle est fermée
    V3 a(float s, V3* vers = nullptr) const;                           // le point à cette distance du départ, et le sens de la marche
    float pres(V3 p) const;                                            // la distance du départ du point le plus proche
};

// Quelqu'un sur un trajet. La position ne dépend que des points : elle reste juste quand le quartier n'est pas encore chargé.
struct Cavale {
    enum Allure { ARRET, COURT, SAUTE, VOLE, FIL, RETOMBE, GRIMPE };
    std::shared_ptr<const Chemin> chemin;
    size_t rang = 0;                                                    // le point visé
    float t = 0, duree = 0, reprise = 0;                                // `reprise` : secondes à genoux après une retombée
    V3 de, vers, elan0, elan1;
    Allure allure = ARRET;
    V3 ancre;                                                           // où tient le filin
    void partir(std::shared_ptr<const Chemin> c, V3 ou, float vitesse);
    bool en_cours() const { return chemin && rang < chemin->noeuds.size(); }
    void avancer(V3& p, V3& avant, const Terrain* t, float vitesse, float dt);

private:
    void etape(V3 ou, float vitesse);
};

// Où le rôle finit un plan de scène.
bool fin_de_plan(const std::string& nom, Vue plan, const std::string& role, const Squelette& s, V3& ou, V3& avant);

// Table « geste général -> animations » de la fiche d'un personnage (ressource 3) : RUN, IDLE, TAUNT, WEAK_BLAST...
std::map<std::string, std::vector<std::string>> lire_gestes(Vue fiche);

// Une façon d'attaquer : elle s'annonce, frappe, puis laisse un temps pour riposter. Les noms sont ceux des animations du disque.
struct Attaque {
    enum Genre { MELEE, CHARGE, TIR, ONDE, BOND, PHARE, CONE, ZERO };       // ONDE : au sol, on l'évite en sautant ; BOND : il retombe sur le joueur
    // PHARE, CONE, ZERO : les attaques de Shocker, que son propre script dessine (faisceau qui suit, souffle devant lui, explosion).
    Genre genre;
    const char *annonce, *geste, *fin;
    float de, a;                                          // distance du joueur, mètres
    float vitesse;                                        // de la course ou du projectile
    float portee, degats;
    bool projette;
    float etourdi;                                        // secondes à la merci du joueur : après l'attaque, ou contre un mur pour une course
    float repos;
    int tirs;
};

// Ce que nous savons d'un adversaire à part. Animations, vitesses au sol et instants des coups : du disque. Le reste est le nôtre,
// *hypothèse* sauf la vie quand un script la donne (Shocker 700, Rhino 1000).
struct FicheBoss {
    const char* modele;
    const char* service;                                  // l'intelligence que les scripts mettent en marche ou arrêtent
    float vie, rayon, marche, course;
    float garde = 0;                                      // distance qu'il aime tenir
    float armure = 1;                                     // moins de 1 : les coups ne l'arrêtent pas, la toile ne le prend pas
    const char *debout = "", *pas = "", *vertige = "", *touche = "", *mort = "";
    std::vector<Attaque> attaques;
    uint8_t feu[4] = {255, 200, 80, 255};                 // ses projectiles
    bool allie = false;                                   // se bat avec le joueur
    float vol = 0;                                        // flotte à cette hauteur
};
const FicheBoss* fiche_boss(const std::string& modele);
// Voleurs et prisonniers se battent comme les voyous de la rue et partagent leurs animations : rend leur squelette, sinon nul.
const char* squelette_de_voleur(const std::string& modele);
std::shared_ptr<const ModeleActeur> charger_boss(Archive& a, const Paquet& p, const std::string& nom);      // fil de chargement

struct Boss {
    enum Etat { ATTEND, APPROCHE, ANNONCE, ATTAQUE, RECUPERE, ETOURDI, TOUCHE, MORT };
    const FicheBoss* fiche = nullptr;
    Etat etat = ATTEND;
    float depuis = 0, attente = 1.5f, duree = 0;
    int choix = 0, faits = 0;                             // attaque en cours ; tirs partis
    bool porte = false, combat = false;                   // le coup a touché ou manqué ; il a commencé à se battre
    V3 vise, depart, chute;
    float cumul = 0;                                      // dégâts depuis qu'il est étourdi
    int cote = 1;
    int sert = 0;                                         // attaque que son script est en train de montrer : Attaque::PHARE, CONE ou ZERO
    float recharge = 6, brulure = 0;                      // avant de pouvoir refaire son explosion ; avant que le faisceau morde encore
    bool dedans = false;                                  // le joueur est dans le faisceau
    V3 axe;                                               // où il vise
    unsigned graine = 1;
    Cavale cavale;
    std::vector<std::string> scene;                       // plans d'une scène qui vient de finir : il se place comme à sa dernière image
    bool place = false;                                   // posé par le script depuis
    std::string attend;                                   // trajet demandé, dont le paquet n'est pas encore là
    float rythme = 1;
    std::vector<M4> pieces;                               // place de chaque pièce d'un corps rigide
    std::unique_ptr<Acteur> second;                       // les bras d'Octopus
    std::vector<M4> pieces2;
    std::vector<Lot> fils;                                // les bras souples, tendus à chaque image
    unsigned version_fils = 0;
    bool filin = false;
    uint32_t arme = 0;                                    // ce que le script lui a pris des mains : il ne le tient plus
    V3 bouts[2];                                          // le filin, à dessiner
};

struct Tir { V3 p, v; float reste, rayon, degats; bool projette; uint32_t de; uint8_t couleur[4]; const char *vol = "", *impact = ""; uint32_t n = 0; };

}  // namespace sm2
