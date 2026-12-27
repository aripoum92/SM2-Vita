// Le monde vu par les scripts du jeu : entités, déclencheurs, messages, points de héros, partie gardée.
// Les scripts décident où sont les jetons et les marqueurs, ce qu'ils valent et ce qu'ils disent ; ce fichier leur fournit les
// fonctions qu'ils appellent (numéros et arguments relevés dans l'exécutable). Lueurs, balancement des bouées et mise en page : les nôtres.
#pragma once
#include "acteurs.hpp"
#include "boss.hpp"
#include "bruiteur.hpp"
#include "composes.hpp"
#include "foule.hpp"
#include "blocs.hpp"
#include "machine.hpp"
#include "magasin.hpp"
#include <set>

namespace sm2 {

struct Lueur { V3 centre; float rayon; uint8_t couleur[4]; };   // tache claire face à la caméra

class Monde {
public:
    static constexpr int PLACES = 24;                     // entités affichées en même temps
    Monde();
    Monde(const Monde&) = delete;
    // Scripts communs, textes de la langue et modèles des jetons. `langue` : FRENCH, ENGLISH, GERMAN, ITALIAN, SPANISH.
    bool preparer(Archive& a, const std::string& langue = "FRENCH");
    // Un quartier affiché apporte son script ; il tourne quand le héros approche.
    void poser(const Quartier& q);
    bool appuyer(const char* bouton);                     // CROSS s'écrit X ; ROND prend aussi quelqu'un sur l'épaule
    // Ce que les scripts font faire au héros : gestes, marche, demi-tours. À appeler après `avancer`, avant le joueur.
    struct GesteHeros {
        std::string nom; bool boucle = false, fini = false;
        bool marche() const { return nom.find("WALK") != std::string::npos || nom.find("RUN") != std::string::npos || nom.find("SPRINT") != std::string::npos; }
    } geste_heros;
    void mener_heros(Joueur& j, Manette& m, float& cap);
    void geste_joue(const Joueur& j, bool fini) { if (!j.geste_script.empty() && fini) { geste_heros.fini = true; if (!geste_heros.boucle) geste_heros.nom.clear(); } }
    void appliquer_murs(Terrain& t);                      // à appeler quand personne d'autre ne lit le terrain
    // Fin d'une scène : chacun reste où elle l'a laissé, le héros compris (`heros_place` : à lire et à effacer par l'application).
    struct Tenu { std::string nom; V3 pieds, avant; };
    void ranger_roles(const std::vector<Tenu>& l);
    bool heros_place = false;
    V3 heros_pieds, heros_avant;
    std::set<std::string> roles_en_scene;                 // leurs entités ne se montrent pas en double
    bool heros_montre = true;                             // les scripts le cachent quand Peter Parker tient son rôle dans une scène
    bool scene_a_l_image = false;                         // posé par l'application : les adversaires à part y ont déjà leur rôle
    void changer_lumiere(const Lumiere& l);               // l'heure tourne : les décors animés se repeignent avec la ville
    float recul = 1;                                      // la caméra se rapproche dans les intérieurs
    std::string costume;                                  // tenue demandée par les scripts : « peter_parker », « spidey_unmasked »...
    std::map<std::string, float> reglages;                // DISABLE_JUMP, LOCK_CONTROLS... posés sur le héros
    Joueur::Permis permis() const;                        // ce que le héros a le droit de faire ici
    std::map<std::string, float> salles_attendues;       // depuis combien de secondes ; un chargement raté ne bloque pas un script plus de douze secondes
    std::set<std::string> salles_voulues;                 // intérieurs demandés par les scripts, à charger par la boucle principale
    bool la_salle(const std::string& nom) const { return poses_.count(nom) != 0; }
    bool la(int n) const;                                 // quartier ou intérieur chargé
    bool dans_quartier(V3 p, int n) const;
    std::string nom_salle(int n) const;
    mutable std::map<int, std::string> noms_salles_;
    // La chute dans l'eau, comme spidey_sinks() du script CITY : la gerbe, le noir, puis il ressort en grimpant au quai le plus proche.
    const char *district_ = nullptr, *district_vu_ = nullptr;
    float district_t_ = 0;
    float libre_depuis = 0;                    // le joueur tient vraiment son héros : ni scène, ni écran noir, ni commandes bloquées
    struct Eau { int phase = 0; float t = 0; V3 ou, quai, mur; bool vue = false, relayee = false; } eau;
    bool couler(Joueur& j, Manette& p, float dt);         // après les commandes, avant Joueur::avancer ; vrai : la caméra ne bouge pas
    bool points_de_sortie(V3 pres, V3& point, V3& normale);
    // Un panneau du jeu à fermer ou une question ; le programme l'affiche, appelle repondre(), et tient le monde arrêté pendant ce temps.
    struct Dialogue { bool ouvert = false, question = false; int choix = 0, reponse = 0; std::string titre, texte; } dialogue;
    bool dialogues = false;                    // quelqu'un les montre ; sinon le texte passe seul et la réponse est oui
    void repondre(int r) { dialogue.reponse = r; dialogue.ouvert = false; }
    bool passer = false;                       // l'invite « POUR PASSER » que le script demande
    bool affichage() const;                    // faux pendant les scènes jouées dans le décor : ni jauges, ni carte, ni repères
    bool sans_jauges() const;                  // Peter à l'intérieur : seuls les repères et les invites restent
    struct Bilan { bool attendu = false, pret = false; float temps = 0; int gain = 0, avant = 0; } bilan;      // le panneau « mission terminée »
    float poursuite = -1;                      // la jauge d'une poursuite : 0 tout près, 1 semé ; négative : cachée
    int numero_quartier(V3 p) const;           // l'inverse : 14 pour B14, 11401 pour B14I01, 5401 pour XD01 ; 0 si rien n'est chargé là
    void retirer(const std::string& quartier);
    // Une image. `action` : le bouton vient d'être enfoncé. Rend vrai si un marqueur l'a pris.
    bool avancer(V3 pieds, bool action, float dt);
    void observer(const Joueur& j) { etat_ = j.etat; allure_ = norme(j.vitesse); avant_ = j.avant; }   // avant avancer() : les défis demandent des gestes
    void montrer(V3 oeil, float cap);                     // remplit objets() et lueurs()
    bool jour_file() const { return allure_jour_ > 100 && conte_.script == "STORY_00"; }      // le survol d'ouverture fait défiler les heures
    void cadrer(V3 droite, V3 haut, V3 avant) { axes_[0] = droite; axes_[1] = haut; axes_[2] = avant; }      // à dire avant : des titres sont accrochés à la caméra
    const std::vector<Objet>& objets() const { return objets_; }
    const std::vector<Lueur>& lueurs() const { return lueurs_; }
    Particules particules;
    // Un effet du disque ; nul tant qu'il n'est pas arrivé. `indice` : la salle ou le script qui le demande.
    std::shared_ptr<const Systeme> effet(const std::string& nom, const std::string& indice = "");
    bool eclater(const std::string& nom, V3 ou, V3 vers = {0, 0, 1}, float pendant = 0, float age = 0);                    // faux s'il n'est pas encore là, ou pas sur le disque
    std::string bilan_effets() const;
    float ecran_blanc() const { return ecran_[1].x; }     // FX_WHITESCREEN et FX_BLACKSCREEN, collés à la caméra par un script
    float ecran_noir() const { return ecran_[1].y; }

    // À l'écran.
    float consigne_reste = 0;                             // le temps de la lire, même si le script l'efface plus tôt
    std::string consigne;                                 // « TRICK SUIVANT : SPRINTER SUR UN MUR »
    // Le bandeau d'ouverture d'un chapitre (CHAPTER_TITLES) : numéro, titre, une ou deux tâches. Le héros pose devant la caméra.
    struct Bandeau { int chapitre = 0; float t = 0; std::string titre, taches[2]; } bandeau;
    static constexpr float BANDEAU = 5.5f;
    void annoncer_chapitre(int n);
    bool balancement_facile = true;                      // le choix du joueur, que les scripts demandent
    std::string conseil;                                 // ce que la voix du jeu disait et que rien n'écrit : où aller, quoi faire
    bool objectif(V3& ou) const;                         // pendant l'apprentissage : la voiture à suivre, puis la bagarre
    std::string annonce, invite, bulle;                   // « GRATTE-CIEL 3/150 », « CARRE : ACTIVER », texte d'un marqueur
    float bulle_reste = 0;                                // secondes
    int points = 0;
    struct Bonus { int icone = -1; std::string nom; int n = 0, total = 0; } bonus;      // jeton ramassé, tant que son annonce dure
    int marques[2] = {0, 0};                              // le jeu de Quentin Beck : Spider-Man, lui (0.206, 0.207)
    bool marques_visibles = false, coups_visibles = false;      // 0.281, 0.278
    int coups_encaisses() const { float n[3] = {0, 0, 0}; return coups_visibles && machine.statique("STORY_10", 0x6E4, n, 3) ? int(n[0]) : 0; }
    int pizzas = 0, etat_pizzas = 0;                      // à livrer (0.201), et combien elles ont souffert, 0 à 4 (0.202)
    // Le nom du district où l'on entre, écrit en haut de l'écran.
    static constexpr float PANCARTE = 2.3f;
    struct Pancarte { std::string nom; float t = PANCARTE; } pancarte;
    static const char* district(V3 p);                    // nullptr : aucun
    float gain_reste = 0;                                 // le compteur de points s'affiche tant que c'est positif
    int gain = 0;
    void fermer_bulle() { bulle_reste = 0; }
    std::string grand;                                    // « A VOS MARQUES ! »
    float grand_reste = 0;
    struct Compteur { bool visible = false; std::string texte, nom; } compteurs[2];      // « 3 / 7 » (0.190, 0.191), ce qu'il reste (0.200, 0.279)
    struct Chrono { bool marche = false, visible = false, rebours = false, gele = false; float t = 0; int teinte = 0; float plein = 0; } chrono;      // teinte : 0 vert, 1 jaune, 2 rouge, 3 clignotant ; caché (30.4), il ne court plus

    // Défis (courses) : leurs marqueurs viennent de la table des missions, leur déroulement du script du jeu.
    static constexpr int DEFIS = 150;
    bool defi_en_cours() const { return defi_ >= 0; }
    int defi() const { return defi_; }                    // numéro, -1 sinon
    float defi_objectif() const { return defi_ >= 0 && defis_.at(defi_).cas.nombres.size() > 7 ? defis_.at(defi_).cas.nombres[size_t(battu(defi_) ? 7 : 6)] : 0; }
    int defis_battus(int rang) const;                     // rang 1 : meilleur temps ; 2 : record
    void abandonner();                                    // le script le remarque et range tout
    float sante = 100;                                    // du héros, pour les scripts
    bool fige = false;                                    // le script tient le héros immobile (départ, résultats)
    bool cible(V3& ou) const { if (!cible_ || cible_ == porte_ || !entites_.count(cible_)) return false; ou = position(cible_); return true; }

    // Emplacements des délits de rue du jeu à moins de `rayon` mètres.
    void delits(V3 p, float rayon, std::vector<Combat::Lieu>& l) const;
    void recompenser(int n);                              // comme award_points() des scripts

    // Délits menés par les scripts du jeu : un ballon à rattraper, une guerre des gangs.
    const Terrain* terrain = nullptr;                     // tous trois donnés par l'application
    Combat* combat = nullptr;
    // Le corps du héros à cette image : ce qu'un script lui accroche (sac à pizzas, mallette) suit l'os, et non sa seule place.
    struct { const Squelette* squelette = nullptr; const std::vector<M4>* os = nullptr; M4 place; bool cache = false; } corps_heros;      // caché : la caméra est dans son dos, on ne voit ni lui ni ce qu'il porte
    V3 mains[2];                                          // gauche, droite, dans la ville
    Coulisses coulisses;
    bool delits_actifs = true;
    bool debut_du_jeu() const;
    bool mission_attendue() const { return conte_.phase == PREPARE; }      // son paquet se lit
    bool en_mission() const { return conte_.phase == EN_COURS; }
    bool delit_en_cours() const { return phase_ == EN_COURS; }
    const std::string& delit() const { return delit_script_; }
    bool aide_demandee(V3& ou) const { if (!aide_.entite || aide_.prise) return false; ou = position(aide_.entite); return true; }
    // Un passant ne peut confier sa mission que si rien d'autre n'occupe le héros. Un délit de rue resté loin de lui ne compte pas : il cède la place.
    bool ecoute_les_passants() const;
    std::vector<V3> appels() const { std::vector<V3> l; if (ecoute_les_passants()) for (const Aide* a : {&aide_, &autre_}) if (a->entite && !a->prise) l.push_back(position(a->entite)); return l; }
    bool demande_en_ville(V3& ou) const { return ecoute_les_passants() && aide_demandee(ou); }
    bool lancer_delit(const std::string& nom, V3 pres_de);        // le plus proche de ce nom ; pour les essais
    struct Corde { enum { FICELLE, FOUDRE, FAISCEAU }; V3 a, b; int genre = FICELLE; float epais = 0; V3 teinte; float opaque = 1; };      // `genre` : ficelle, arc électrique, faisceau
    const std::vector<Corde>& cordes() const { return cordes_; }
    struct Ruban { std::vector<V3> points; float epais = 1; V3 teinte; float opaque = 1; };      // la traînée de la Chatte noire, les faisceaux qui ondulent
    const std::vector<Ruban>& rubans() const { return rubans_; }
    struct Poi { V3 ou; int icone; bool plan = true, metres = false, eclair = false, pose = false; };      // `pose` : le script a dit à quelle hauteur
    std::vector<Poi> pois() const;                        // ce que les scripts montrent sur le plan
    enum Marque { M_JETON, M_ASTUCE, M_COURSE, M_DELIT, M_CIBLE, M_MAGASIN };
    struct Point { V3 ou; Marque marque; int icone = -1; };      // icone : celle du repère à l'écran, dont la carte prend la couleur
    void points_du_plan(float rayon, std::vector<Point>& l, bool tout = true) const;      // `tout` : faux, la boussole de l'écran, sans jetons ni magasins
    int reussis = 0;                                      // délits menés à bien depuis le lancement

    // Véhicules des scripts (rue.cpp). `foule` : pour le modèle des voitures et pour dégager la rue.
    Vehicules vehicules;
    Foule* foule = nullptr;
    void tenir(Joueur& j, Manette& m, float cap);         // accroché à une voiture ; à appeler avant Joueur::avancer
    void accrocher(Joueur& j);                      // et après
    bool porte_quelqu_un() const { return porte_ != 0; }
    bool sur_vehicule() const { return monture_ != 0; }
    void frapper_objets();                                // un coup du héros sur ce qui se casse
    uint32_t jauge_objet_ = 0; int jauge_genre_ = -1;     // 0.275 : l'adversaire dont le script montre la vie
    float grande_vie = -1, grande_vie_pas = 0;            // la barre de Mysterio, trois couches : 0 à 3, et couches par seconde ; -1 : cachée
    float jauge_boss(std::string& icone) const;           // vie de l'adversaire à part qu'on affronte, 0 à 1 ; -1 : aucun
    float jauge_vehicule() const;                         // ce qu'il lui reste avant de s'arrêter, 0 à 1 ; -1 : ne pas montrer

    // L'histoire : missions menées par les scripts du disque, une à une, selon la liste de tâches du chapitre.
    enum Depart { AUSSITOT, HEURE, POINTS, LISTE_FINIE, ARRIVEE };
    bool histoire_active = false;                         // faux : la ville seule
    void commencer_histoire(Archive& a);                  // lit la table des missions ; à appeler après preparer
    void poser_taches();                                  // après une partie neuve ou reprise : les listes de tâches des chapitres
    bool lancer_histoire(int numero);
    // Une épreuve de l'arène : 0 chronométrée, 1 contre un chef, 2 d'endurance ; vrai si son script est en route.
    bool lancer_arene(int genre, int rang);
    bool dans_l_arene() const { return conte_.numero >= ARENES; }
    static constexpr int ARENES = 100;
    bool en_histoire() const { return conte_.phase == EN_COURS; }
    const std::string& mission() const { return conte_.script; }
    int prochaine_mission() const;
    bool position_gardee(V3& p) const;                    // où la partie s'est arrêtée
    int chapitre() const;                                 // à partir de 1
    std::string objectif() const;                         // ce qui reste à faire, une tâche par ligne
    std::string achat_attendu() const;                    // nom de l'amélioration que réclame le chapitre, vide sinon
    bool rendez_vous(V3& ou, std::string& nom) const;     // le lieu où l'histoire attend le joueur
    // Ce que les scripts demandent à l'application, qui efface la demande une fois servie.
    bool transport = false;                               // poser le héros ailleurs
    V3 transport_ou;
    std::string film, scene;                              // à jouer ; vides quand c'est fini
    std::vector<std::string> plans_scene;                 // ceux de `scene`, dans l'ordre
    // Les missions que nos essais automatiques ne savent pas finir se jouent quand même : le joueur peut les reprendre ou les passer.
    bool mission_a_l_essai() const;
    void reessayer_mission() { if (conte_.phase == EN_COURS) conte_.rate = true; }
    void passer_mission();
    std::map<std::string, std::string> distribution() const;      // nom d'entité -> modèle, pour les rôles d'une scène
    const std::string& paquet_mission() const { return conte_.paquet; }
    bool joue_films = false, joue_scenes = false;         // faux : l'application ne sait pas, le script continue
    float voile = 0;                                      // fondu au noir, 0 à 1
    float rythme = 1;                                     // ralenti demandé par les scripts, jusqu'à 1/50
    float lenteur() const;                                // du reste du monde : celui des scripts et celui des réflexes
    float ralenti() const { return std::max(0.3f, rythme); }      // celui du héros : plus lent, il resterait pendu en l'air sans point d'accroche
    float heure = 13 * 3600;                              // secondes depuis minuit

    Magasin magasin;                                      // améliorations à acheter, et ce qu'elles changent

    // Partie : variables du jeu et points. `a_garder` passe à vrai quand un script demande une sauvegarde.
    bool a_garder = false;
    bool garder(const std::string& chemin);
    bool reprendre(const std::string& chemin);

    Bruiteur* bruiteur = nullptr;                         // facultatif
    Lumiere lumiere;

    // Pour les contrôles.
    enum Jeton { SECRET, GRATTE_CIEL, CACHETTE, BOUEE, PHOTO, NB_JETONS };
    int jetons(Jeton j) const;                            // trouvés
    size_t nombre_entites() const { return entites_.size(); }
    size_t nombre_declencheurs() const { return declencheurs_.size(); }
    size_t scripts_actifs() const { return actifs_.size(); }
    struct Repere { std::string nom, modele; V3 ou; bool visible; };
    std::vector<Repere> liste() const;
    // Une partie d'arcade où l'on ne se déplace pas : le héros fait face au tireur, revient à sa place, et ne garde que l'esquive. Rend le cap de la caméra.
    void jongler(Joueur& j, float dt);
    void annoncer_coup(const Joueur& j);                  // le coup parti et sa cible, comme les scripts d'arcade les attendent
    void mannequins(Joueur& j);                                  // pendant la leçon : immobiles, ils encaissent les vrais coups
    void drapeau(uint32_t gv, uint32_t cible);            // un coup part : le script le voit pendant quelques images
    struct Drapeau { uint32_t gv; float reste; };
    std::vector<Drapeau> drapeaux_;
    bool tenir_arcade(Joueur& j, Manette& m, float dt, float& cap);
    bool invite_courte() const { return !invite.empty() && invite.size() < 30 && invite.find('\n') == std::string::npos && !(bulle_reste > 0 && !bulle.empty()); }      // un bouton, un mot : le cartouche vert
    bool arcade() const { return arcade_.visible; }
    V3 pieds() const { return pieds_; }
    // La caméra que le script place lui-même (« MARKY_CAM ») : coupes, travellings et panoramiques des scènes jouées dans le décor.
    bool camera_script(V3& oeil, V3& cible) const { oeil = marky_vue_.oeil; cible = marky_vue_.vers; return marky_vue_.active && !arcade_.visible; }
    bool camera_arcade(V3& oeil, V3& cible) const { oeil = arcade_.oeil; cible = arcade_.ou + V3{0, 0.8f, 0}; return arcade_.visible && arcade_.camera && arcade_.place && delit_script_ == "AG_WEB_ATTACK"; }
    void wagons(V3 pres, std::vector<Bloc>& l) const;     // les voitures du métro à moins de 150 m : on s'y pose, elles emportent le héros
    std::string texte(int numero) const;                  // numéro employé par les scripts
    Machine machine;

private:
    friend struct EssaiMonde;                             // les contrôles de tests/jauges.inc
    friend struct NativesMonde;
    friend class Magasin;
    enum : uint32_t { ENTITE = 0x50000000, DECLENCHEUR = 0x51000000, SON = 0x52000000, LISTE = 0x53000000, PARTIE = 0x54000000, VECTEURS = 0x55000000, MISSION = 0x56000000, REPERE = 0x57000000, CHRONO = 0x58000000, OS = 0x59000000, IA = 0x5A000000, SUIVI = 0x5B000000, CAMERA = 0x5C000000, PLAN = 0x5D000000, PIECE = 0x5E000000, NOMBRES = 0x5F000000, RAYON = 0x60000000, REPLIQUE = 0x61000000, ECHANGE = 0x62000000 };
    struct Morceau_ { std::string nom; bool emetteur = false; std::vector<Lot> lots; std::vector<std::vector<V3>> normales; V3 place; std::string systeme; M4 pose; };      // `systeme` : l'effet que montre un émetteur
    struct Gabarit { std::vector<Morceau_> parties; Images images; float rayon = 1; bool flotte = false; Boite boite; };
    struct Fondu { float couleur[4], cible[4]; float reste = 0; };
    // teints : les lots d'une pièce du décor recoloriée par un script (« SET_COLOR »), et la teinte qu'ils ont reçue.
    struct Etat { M4 locale; bool visible = true; float couleur[4] = {1, 1, 1, 1}, age = 0, echelle = 1; Fondu fondu; V3 ecart; mutable std::shared_ptr<std::vector<Lot>> teints; mutable float teinte[4] = {1, 1, 1, 1}; mutable unsigned version = 0; };   // age : secondes depuis qu'elle est visible ; ecart : objets légers, locale : décor
    struct Defi { CasMission cas; std::string quartier; uint32_t marqueur = 0; };
    struct Entite {
        uint32_t numero = 0;
        bool intouchable = false;                          // 6.128
        std::vector<std::string> armes;                    // 6.6 : emplacements garnis, « R_PISTOL »
        float tir = 1;                                     // avant le prochain coup de feu d'un policier
        bool partiel = false;                              // caché, puis une seule pièce rappelée : les autres reviennent avec le tout
        bool naissant = false;                             // son propre script n'a pas encore commencé
        std::string prefixe, derniere;                     // 6.142 : sa voix ; et sa dernière réplique, pour ne pas la répéter
        bool degaine = false;                              // 3.6 : son script la lui fait prendre en main
        std::string nom, modele, script;                  // `script` : celui qui l'a créée
        V3 p, axe{0, 1, 0};
        V3 angles;                                        // degrés
        V3 avant, haut;                                   // orientation imposée, sinon nulle
        float tour = 0, vitesse = 0, portee = 300, echelle = 1;
        V3 etire{1, 1, 1};                                // 6.140 sur un objet d'effet (« FX_... ») : chaque axe a sa taille
        float coupe[2] = {1e9f, 1e9f};                    // 6.97 : le long de son axe, un effet s'efface de l'un à l'autre
        uint32_t relances = 0;                            // un effet qu'on remontre repart de son début
        uint32_t parent = 0, instance = 0;
        bool visible = true, change = true, refaire = true;
        const Gabarit* gabarit = nullptr;
        std::vector<Etat> parties;
        std::shared_ptr<const Decor> decor;               // objet du décor : ses parties ont chacune leur place
        M4 repos;                                         // son orientation d'origine
        std::string quartier;                             // d'où il vient
        std::map<std::string, float> variables;
        std::map<std::string, std::string> chaines;
        std::map<std::string, V3> champs;                 // variables à trois nombres, comme GRAVITY_VECTOR
        std::shared_ptr<Acteur> acteur;
        std::shared_ptr<Boss> boss;                       // personnage à part, ou chose qui suit un trajet nommé (boss.cpp)
        int variante = 0;
        uint32_t tient = 0;                               // accrochée à un os
        bool rebond = false;                              // prévenir le script quand il touche terre
        V3 elan;                                          // vitesse, pour ce qui flotte
        float sans_sol = 0, report = 0;             // report : le temps qu'il doit encore vivre, quand il est loin
        std::map<std::string, float> priorites;           // ce que les scripts disent de ses intelligences : « COMMANDO_MELEE » 0, il ne se bat pas
        std::string geste;
        bool boucle = false, va = false, court = false, ordre = false;       // `ordre` : à transmettre au combat
        V3 but;
        bool voyou = false, engage = false, mort = false; // mené par le combat
        bool suspendu = false;                            // par le script : ni geste, ni pas
        float sante = 100;                                // à l'image précédente
        int etat = 0;
        V3 bouts[2];                                      // une corde
        enum Tube : uint8_t { FICELLE, FOUDRE, FAISCEAU, RUBAN } tube = FICELLE;     // d'après l'image que le script lui donne
        float epais = 0, opaque = 1;
        bool suivi = false;                               // le script en déplace les points un par un
        std::vector<V3> fil;                              // ses points, quand il en a plus de deux
        V3 teinte{1, 1, 1};
        uint32_t voiture = 0;                             // assis dedans, à la place `siege`
        float descente = 0;                               // en train d'en sortir : secondes restantes, repère du geste, puis où il pose le pied
        V3 descente_de, descente_dir, descente_ou;
        int siege = 0;
        uint32_t sur = 0;                                 // debout sur un objet qui bouge (nacelle, bateau), à cette place
        V3 place_sur;
        bool portable = false;                            // on peut le prendre sur l'épaule
        bool endormi = false;                             // ni pesanteur ni intelligence ; invisible en plus : écarté du jeu
        uint32_t noeuds[2] = {0, 0};
        std::shared_ptr<const Chemin> rail;               // une machine sur son trajet (métro aérien, hélicoptère), à cette distance du départ
        std::string rail_voulu;
        float rail_s = 0, rail_vitesse = -1;              // -1 : l'allure du jeu
        uint32_t locomotive = 0;                          // wagon : suit celui-ci (6.22)
        int place = -1;
    };
    struct Declencheur { std::string script; V3 p; float rayon = 1; uint32_t entite = 0; bool dedans = false; Boite zone; bool actif = true, entendu = false, tous = false; V3 avant; uint32_t qui = 0; int relit = 0; std::set<uint32_t> autres = {}; std::shared_ptr<const std::array<float, 24>> plans = nullptr; };      // plans : une boîte tournée      // zone : la boîte d'une partie (0.107)
    struct Mouvement { uint32_t n; V3 vers, axe; float angle, duree, t; M4 depart; V3 ou; bool tourne = false; V3 pivot; };
    struct Mur { std::string nom; std::shared_ptr<const Solide> solide; };
    struct Bruit { std::string nom, script; float reste = 0, volume = 1, hauteur = 1; uint32_t entite = 0; bool boucle = false, parle = false; int voix = -1; };
    struct Comportement { uint32_t entite = 0, instance = 0; std::string nom; bool service = false; float priorite = 1; };
    struct Suivi_ { uint32_t entite = 0; bool visible = true; int icone = 0; bool plan = true, metres = false, eclair = false, bord = false, pose = false; V3 ecart; };
    struct Place { uint32_t entite = 0; std::vector<Lot> lots; unsigned modele = 0, version = 0; };

    // La rue (rue.cpp).
    static constexpr float COUP_VOITURE = 40;             // cinq coups par endroit : choix du portage
    struct Retard { float reste; uint32_t entite; const char* signal; };
    std::vector<Retard> retards_;
    std::map<std::string, std::vector<Quartier::Acces>> acces_;         // accès aux toits, par quartier
    std::map<std::string, std::vector<Quartier::Zone>> zones_;
    uint32_t zone_nommee(const std::string& script, const std::string& nom, int quartier);      // -1 : le quartier du script d'abord, puis les autres
    std::set<std::string> sommaires_;                                  // quartiers posés sans leurs objets
    std::vector<std::string> noms_pieces_;
    std::map<uint32_t, std::vector<float>> nombres_;
    uint32_t monture_ = 0, jauge_ = 0;                    // la voiture où il est accroché ; celle dont on montre l'état
    int noeud_ = 1, coups_vus_ = 0;
    float refus_ = 0;
    bool change_ = false;
    Vehicule* piece_auto(uint32_t n, std::string& nom);
    uint32_t nommer_piece(uint32_t entite, const std::string& nom);
    void plus_tard(float delai, uint32_t entite, const char* signal);
    void monter(uint32_t entite, uint32_t vehicule, int place);
    static constexpr float SORTIE = 2.1f;                 // durée du geste
    void descendre_de_voiture(Entite& e, Adversaire* a, float dt);
    void sortir(uint32_t entite);
    void rouler(float dt);
    void descendre();
    bool prendre_ou_poser();
    uint32_t a_porter() const;
    void lacher();
    uint32_t porte_ = 0;                                  // la personne sur l'épaule du héros
    bool invite_porter_ = false, leve_dite_ = false;
    float leve_ = 0;                                      // depuis combien de temps
    void frapper_voiture();
    V3 tourner(uint32_t porteur, V3 v, bool inverse = false) const;      // du repère d'un personnage ou d'un véhicule à la ville
    V3 place_piece(uint32_t n) const;
    V3 place_sur(uint32_t porteur, V3 locale) const;
    V3 point_partie(uint32_t n, bool locale = false) const;

    struct Rayon { V3 a, b, touche, normale; };
    std::map<uint32_t, Rayon> rayons_;
    // Un passant qui demande de l'aide : lui parler lance sa mission. Où il se tient est un choix du portage.
    struct Aide { uint32_t entite = 0; CasMission cas; float attente = 8; bool proche = false, prise = false; } aide_, autre_;      // deux passants au plus appellent à la fois, comme dans le script ; `autre_` attend son tour
    void placer_aide(Aide& a, const Aide& voisin, float dt);
    void aider(float dt);
    void accepter_aide();
    // Pizzeria, mot de Mary Jane, jeux d'arcade, photos du Bugle, arènes : des missions qui se finissent d'elles-mêmes, où que l'on aille.
    static bool est_activite(const std::string& script) { return !script.compare(0, 3, "LM_") || !script.compare(0, 3, "AG_") || script.find("_ARENA_") != std::string::npos || script == "PERSISTENT_HIDEOUT_THUG"; }
    void recevoir();
    void rouler(Entite& e, float dt);                     // le long de son rail
    void metro();                                         // le métro aérien de la ville, trois voitures en boucle                                     // les rendez-vous que tient le script CITY
    uint32_t suivis_avant_ = 0;                          // premier repère posé par la mission en cours
    uint32_t delit_avant_ = 0;                            // numéros donnés avant le délit : ce qui les porte lui survit
    void oublier_depuis(uint32_t premier);                // les repères et les listes qu'une mission finie laisse derrière elle
    float pizzeria_ = 0;                                 // secondes passées devant sans qu'une livraison soit proposée
    uint32_t accueil_[2] = {};                           // les objets de CITY qui les tiennent
    std::set<uint32_t> interrupteurs_;                   // parties du décor dont un script a pris l'interrupteur (0.271)
    std::map<uint32_t, bool> allumes_;                   // état des interrupteurs (26.0, 26.1)
    std::shared_ptr<const Chemin> voie_;                 // la boucle du métro aérien
    uint32_t metro_ = 0;                                 // sa voiture de tête
    static constexpr float VOITURE_METRO = 19;           // mètres d'une voiture à l'autre (script du jeu)
    uint32_t bouton_ = 0;                                // celui qu'on a sous la main
    std::string demandee_;                               // mission lancée par un script (0.111)
    uint32_t placer_passant(V3 ou);
    void retenir_defis(const std::string& quartier, const std::vector<CasMission>& l);
    const CasMission* cas() const;                       // de la course ou du délit en cours
    // Ordres simples, les mêmes pour un passant et pour un voyou.
    uint32_t porteur(uint32_t ia) const { auto c = comportements_.find(ia); return c != comportements_.end() ? c->second.entite : ia == heros_ || entites_.count(ia) ? ia : 0u; }      // une fiche d'IA (0.136) est l'entité elle-même
    void jouer(uint32_t entite, const std::string& geste, bool boucle);
    void aller(uint32_t entite, V3 but, bool court);
    void arreter(uint32_t entite);
    void regarder(uint32_t entite, V3 point);
    bool geste_fini(uint32_t entite);
    bool en_route(uint32_t entite);
    V3 devant(uint32_t entite);
    std::shared_ptr<const Chemin> chemin(const std::string& nom);
    void suivre(uint32_t entite, const std::string& trajet);
    bool en_cavale(uint32_t entite);
    void bondir(uint32_t entite, V3 but);                 // d'un saut
    bool engager(Entite& e);                              // un voyou entre dans le combat, avec sa tenue
    using Signaux = std::vector<std::pair<uint32_t, const char*>>;
    void mener(Entite& e, float dt, Signaux& signaux);    // une image d'un personnage à part
    void combattre(Entite& e, float dt, Signaux& signaux);
    bool montrer_boss(Entite& e);                         // vrai s'il est fait de pièces rigides, déjà rangées dans les objets
    void montrer_pantin(const Entite& e, const std::string& nom, const ModeleActeur& m, const std::vector<M4>& places);
    void ranger_pantins();                                // retire ceux qu'on ne voit plus
    std::set<std::string> vus_, pantins_;                       // pièces montrées à l'image précédente
    void lancer_tirs(float dt);                           // les projectiles en vol
    std::vector<Tir> tirs_;
    uint32_t tirs_partis_ = 0, sorts_ = 0;
    struct Arcade { bool visible = false; int vies = 0, manche = 0, score = 0, record = 0; bool place = false; V3 ou; float stick = 0, tient = 0; bool triangle = false, camera = false; V3 oeil;
        int coups = 0, serie = 0; V3 elan; float pose = 0, tire = 0; bool la = false;                      // le mannequin qui jongle
        float temps = 0, meilleur = 0; bool compte = false; } arcade_;
    void compter_arcade();
    std::set<uint32_t> armes_;                            // mannequins qui ont leur arme en main
    int recus_vus_ = 0;                                   // coups reçus déjà signalés aux scripts
    std::vector<std::pair<uint32_t, float>> montees_;     // voleurs qui montent en voiture, et le temps qu'il leur reste
    const Repere3* repere(uint32_t n) const;
    Etat* piece(uint32_t n);
    bool gabarit(const Paquet& p, const std::string& nom);
    uint32_t creer(const std::string& modele, const std::string& nom, const std::string& script);
    void supprimer(uint32_t entite);
    Entite* entite(uint32_t n) { auto i = entites_.find(n); return i == entites_.end() ? nullptr : &i->second; }
    Etat* partie(uint32_t n, const std::string& nom, Entite** e = nullptr);
    V3 position(uint32_t n) const;
    void lots(const Entite& e, std::vector<Lot>& l) const;
    void lire_textes(Vue v);
    int quartier(V3 p) const;

    struct Script { Octets octets; float x0 = 0, z0 = 0, x1 = 0, z1 = 0; };
    std::map<std::string, Script> scripts_;
    std::set<std::string> actifs_, attaches_;             // scripts de quartier en route ; scripts d'entités chargés
    Images communes_;                                     // textures de la ville empruntées par les objets de mission
    std::map<std::string, Gabarit> gabarits_;
    bool affichage_ = true;
    // Armes données par les scripts : armes.cpp.
    struct Tombee { std::string objet; V3 p, v, avant; float age = 0; bool posee = false; float tour = 0; };
    std::vector<uint32_t> policiers_;                     // ceux qui ont une arme
    std::vector<Tombee> tombees_;                         // lâchées, au sol pour quelques secondes
    mutable std::map<std::string, std::map<std::string, FicheArme>> armes_lues_;      // par modèle, gardées après son départ
    const FicheArme* fiche_arme(const Entite& e, const std::string& place) const;
    void armer(Entite& e, const std::string& place, int nombre);
    void suivre_armes(Entite& e, Adversaire& a);
    void montrer_armes(Entite& e, V3 oeil);
    void poser_arme(const std::string& nom, const std::string& objet, const M4& place);
    void avancer_armes(float dt);
    void montrer_tombees(V3 oeil);
    bool repere_de(uint32_t entite, const std::string& os, M4& m) const;
    void montrer_arme(Entite& e);                         // le canon du Rhino, à son os
    struct Souffle { V3 p; float t = 0; };
    std::vector<Souffle> souffles_;                       // explosions en cours, relevées par recenser()
    std::map<uint32_t, Entite> entites_;
    // Les mêmes, triées une fois par image : chaque boucle ne visite que celles qui la concernent. Pointeur nul : supprimée depuis.
    struct Fiche_ { uint32_t n; Entite* e; };
    std::vector<Fiche_> gens_, objets_du_monde_, decors_, rares_;      // gens et ce qui a des réglages ; objets à dessiner ; décor ; boss, rames et cordes
    int recensees_ = -1, naissances_ = 0;
    void recenser(float dt);
    std::map<uint32_t, Declencheur> declencheurs_;
    std::map<uint32_t, Bruit> sons_;
    uint32_t musique_ = 0;                               // celui de ces sons qui tient la musique
    uint32_t musicien_ = 0;                              // l'objet « music_manager » de CITY
    float calme_ = 0;                                    // temps passé sans mission
    uint32_t prochain_ = 1, heros_ = 0;
    V3 pieds_, avant_;
    float temps_ = 0;
    static float norme(V3 v) { return std::sqrt(scal(v, v)); }
    int battu(int numero) const { return int(machine.partagee(1, 0x10F0 + uint32_t(numero) * 4)); }     // 0, 1 ou 2
    std::string composer_texte(int numero, const std::vector<float>& a) const;
    std::string fiche(int numero) const;                  // présentation d'un défi, avant de l'accepter
    void vivre(float dt);                                 // acteurs, voyous, objets qui flottent, intelligences des scripts
    void delits(float dt);
    void finir_delit();
    V3 tenue(uint32_t n) const;                           // un os, une entité ou le héros
    bool repere_os(uint32_t n, M4& m) const;              // l'os d'un personnage, avec son orientation, dans la ville
    enum Phase { REPOS, PREPARE, EN_COURS };
    Phase phase_ = REPOS;
    std::string delit_script_, delit_paquet_;
    CasMission delit_cas_;
    bool delit_fini_ = false;
    std::vector<std::string> salles_;                     // noms de tous les intérieurs du disque
    std::map<std::string, Boite> poses_;                  // quartiers et intérieurs chargés
    struct VueScript { bool active = false; V3 oeil, vers, delta; float duree = 0, reste = 0, libre = 0; } marky_vue_;
    void filmer(float dt);
    uint32_t marky_ = 0xFFFFFFFF;                         // la caméra, nommée par les scripts
    V3 oeil_, axes_[3]{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};   // la caméra, à la dernière image : sa place, sa droite, son haut, son regard
    uint32_t fuyard_ = 0;                                 // la voiture que l'apprentissage fait poursuivre
    bool bagarre_ = false;                                // elle a commencé : la voiture ne compte plus
    float balance_ = 0, sur_le_toit_ = 0, annonce_reste_ = 0; std::string annoncee_, derniere_;
    float egare_ = 0, etape_d_ = 0; uint32_t etape_vue_ = 0; int dit_course_ = 0;                // course : secondes passées loin de l'étape, ce qu'on a déjà annoncé
    void conseiller(float dt);
    struct Conte { int phase = REPOS, numero = -1; std::string script, paquet; CasMission cas; float attente = 0; bool fini = false, rate = false; float reprise = 0; } conte_;
    float poursuite_depuis_ = 0;
    int reprise_de_ = -1;                                 // mission ratée à reprendre à son dernier point de passage
    float reprise_ = 0;
    std::vector<std::string> plans_;
    std::vector<std::string> plans_joues_;                // ceux de la scène demandée, pour savoir où elle laisse chacun
    std::map<int, CasMission> histoire_;                  // par numéro
    float bute_ = 0;                                      // depuis quand le héros conduit par un script piétine sous son but
    bool traverse_ = false;
    float marche_reste_ = 1e9f, marche_t_ = 0, marche_vu_ = -9;      // la marche commandée : distance la plus courte atteinte, et quand
    float voile_but = 0, voile_vite = 0, allure_jour_ = 48;
    float lent_ = 0;                                      // depuis combien de temps on est au ralenti
    void conter(float dt);
    void finir_histoire();
    bool liste_finie() const;
    float tache(uint32_t place) const;
    void regler_heure(float secondes);
    void ecrire_partagee(int genre, uint32_t place, float v);
    V3 avant_mission_;                                    // où il était quand elle a commencé
    float repos_ = 12, attente_ = 0;
    int points_avant_ = 0;                                // au début du délit
    float sans_voyou_ = 0;
    float duree_delit_ = 0;
    int prix_ = 0;                                        // la dernière récompense donnée par le script du délit
    float reussi_ = -1;                                   // secondes depuis la réussite, -1 avant
    std::map<std::string, std::vector<CasMission>> cas_delits_;
    std::vector<std::pair<uint32_t, std::string>> os_;    // (entité, os) ; le rang fait le numéro
    std::map<uint32_t, std::vector<uint32_t>> listes_;
    std::map<uint32_t, Comportement> comportements_;
    std::map<uint32_t, Suivi_> suivis_;
    int apres_transport_ = 0;
    bool tourner_heros_ = false, but_heros_ = false;
    V3 vers_heros_;
    uint32_t parleur_ = 0;
    float parole_ = 0;                                    // ce qu'il reste de la réplique en cours
    void dire(uint32_t n, const std::string& nom);
    // Voix : voix.cpp.
    struct Replique { uint32_t qui = 0; std::string quoi; float tour = 0; };                   // tour : 2 le premier la dit, 4 le second
    struct Echange { uint32_t a = 0, b = 0; float seuil = 0, vie = 0, poids = 0, cumul = 0; int fois = 0, dits = 0; std::vector<uint32_t> lignes; };
    std::map<uint32_t, Replique> repliques_;
    std::map<uint32_t, Echange> echanges_;
    Echange* echange(uint32_t n) { auto i = echanges_.find(n); return i == echanges_.end() ? nullptr : &i->second; }
    FicheVoix voix_heros_, voix_passants_;
    mutable std::map<std::string, FicheVoix> voix_lues_;
    Entite heros_voix_;                                   // ce que les scripts ont dit de la voix du héros
    const FicheVoix* voix_de(const Entite& e) const;
    float vie_de(const Entite& e) const;                  // ses points de vie au complet : ceux du script, sinon ceux de sa fiche
    std::string replique_de(const Entite& e, const std::string& groupe);
    bool dire_groupe(uint32_t n, const std::string& groupe, bool presse);
    void brailler(float dt);
    float cri_ = 3;
    std::string dit_;                                     // dernière réplique lancée
    int dits_ = 0;
    bool provoque_ = false;
    std::vector<Mouvement> mouvements_;
    std::vector<Mur> murs_;                               // portes ouvertes ou refermées, à transmettre aux collisions
    std::set<std::string> decors_montres_;
    std::map<std::string, std::vector<Quartier::Effet>> effets_poses_;                 // par quartier
    V3 ecran_[2];                                         // opacités : x l'écran blanc, y le noir ; en attente puis montré
    bool armer(Entite& e);                                // donne à un chef l'objet de script de son paquet, avec ses effets
    void relayer_effets();                                // les coups, les tirs et l'eau : les effets du disque plutôt que les nôtres
    int recus_en_effet_ = 0;
    std::map<std::string, std::shared_ptr<const Systeme>> effets_;                     // nul : le disque ne l'a pas
    struct ReperePose { std::string quartier; M4 pose; };
    std::map<std::string, ReperePose> reperes_poses_;
    std::map<std::string, std::vector<std::pair<Quartier::Bouchon, bool>>> bouchons_;      // vrai : fermé
    uint32_t par_nom(const std::string& nom);
    void ouvrir_passage(V3 p, bool ferme);
    void poser_bouchon(const std::string& quartier, size_t k);
    M4 place_de(const Entite& e) const;                   // d'un objet du décor
    M4 place_partie(uint32_t n) const;
    void poser_decors(const Quartier& q);
    void retirer_decors(const std::string& quartier);
    void bouger(float dt);
    void mouvoir(uint32_t n, V3 vers, V3 axe, float angle, float duree, const V3* autour = nullptr);
    bool patienter(Fil& f, float duree) { if (!f.reprise) f.compte = 0; else f.compte += machine.dt; return f.compte >= duree - 1e-3f; }      // vrai quand le mouvement est fini
    bool de_decor(uint32_t n) const { auto i = entites_.find(n >> 24 == PARTIE >> 24 ? ENTITE + (n >> 5 & 0x7FFFF) : n); return i != entites_.end() && i->second.decor; }
    V3 repere_de(uint32_t n, V3 v) const;                 // vecteur du repère d'un objet, ramené à celui du monde
    void mur(const Entite& e, size_t k, bool present);
    void montrer_decors(V3 oeil, V3 avant);
    bool dans(const Declencheur& d, V3 a, V3 b) const;    // le segment a-b touche le déclencheur
    std::vector<Corde> cordes_;
    std::vector<Ruban> rubans_;
    unsigned version_ = 0;
    bool consigne_finie_ = false;
    void eteindre(const std::string& script);
    void poser_defis();
    void lancer_defi(int numero);
    void finir_defi();
    void gestes(float dt);
    std::map<std::string, std::vector<Combat::Lieu>> delits_;
    std::map<int, Defi> defis_;                           // ceux des quartiers présents
    Octets script_defi_;
    int defi_ = -1, proche_ = -1;
    bool defi_fini_ = false;
    int etat_ = 0, etat_avant_ = 0;
    float allure_ = 0, geste_ = 0;
    uint32_t cible_ = 0, sortie_ = 0;
    std::map<uint32_t, std::vector<V3>> vecteurs_;
    std::vector<std::string> textes_;
    int debut_textes_ = 0;                                // les textes de l'histoire suivent ceux des menus
    Place places_[PLACES];
    std::vector<Objet> objets_;
    std::vector<Lueur> lueurs_;
    std::vector<Objet> acteurs_;
    unsigned modele_suivant_ = 1;
};

}  // namespace sm2
