// Écrans du jeu hors de la ville : avertissement, titre, menu principal, emplacements, options, menu pause, objectifs, état, carte.
// Aucun affichage ici : la classe reçoit les boutons, rend ce que le programme doit faire, et décrit l'image dans un écran
// de 640 x 480 (y vers le bas), celui des panneaux du disque. Le dessin est dans plateformes/commun/ecrans_rendu.
#pragma once
#include "partie.hpp"
#include <functional>

namespace sm2 {

struct Reglages {
    int musique = 10, effets = 10;             // 0 à 10
    int cadence = 30;                          // 30 (régulière) ou 60 au plus
    bool inverser_haut_bas = false, inverser_cotes = false;
    bool balancement_facile = true;            // R tenu ; sinon une pression lance la toile et Croix la lâche
    bool aide = true;                          // rappel des boutons pendant le jeu
    bool mesures = false;                      // images par seconde, place, triangles
    int costume = 0;                           // dans la garde-robe ; 0 : celui du disque

    bool lire(const std::string& chemin);      // lignes « nom=valeur » ; ce qui est faux ou absent garde sa valeur
    bool ecrire(const std::string& chemin) const;
};

enum Bouton : uint32_t { B_HAUT = 1, B_BAS = 2, B_GAUCHE = 4, B_DROITE = 8, B_VALIDER = 16, B_RETOUR = 32, B_START = 64, B_L = 128, B_R = 256, B_CARRE = 512, B_SELECT = 1024, B_TRIANGLE = 2048 };

struct Entrees {
    uint32_t boutons = 0;                      // enfoncés en ce moment
    float x = 0, y = 0;                        // manche gauche, -1 à 1, y vers le haut : bouge la carte
    float zoom = 0;                            // manche droit, vers le haut = plus près
};

// Ce que le programme doit faire après avancer().
enum class Demande { RIEN, NOUVELLE, CHARGER, SAUVER, EFFACER, VISITE_LIBRE, REPRENDRE, REGLAGES, TITRE, QUITTER, ABANDONNER, REESSAYER, PASSER, LIEU, HEURE, DEMO, ACHETER };

// Ce que le programme dit du jeu en cours ; à tenir à jour avant d'ouvrir le menu pause.
struct InfosJeu {
    int points = 0, chapitre = 0;
    double temps = 0;
    std::string lieu, heure;                   // « SUD DE MANHATTAN », « 14 H 30 »
    bool mission = false, essai = false;       // mission de l'histoire en cours ; que l'on peut passer
    bool visite = false, defi = false;         // caméra libre ; défi à abandonner
    std::vector<std::string> objectifs;        // le premier est la mission en cours
    std::vector<bool> faits;                   // même ordre
    std::vector<std::pair<std::string, std::string>> etat;     // « GRATTE-CIEL », « 3/150 »
    float carte_x = 0, carte_z = 0;            // où est le joueur
    // Le comptoir du magasin. `etat` : 0 bloqué, 1 en vente, 2 acheté ; `pret` : faux si l'effet manque au portage.
    struct Offre { std::string nom, details; int prix = 0, etat = 1; bool pret = true; };
    std::vector<Offre> offres;
    float bilan_temps = 0;                     // la mission qui vient de finir
    int bilan_gain = 0;
};

struct Affiche {
    enum Police { NEUE, TITRE, BOUTONS };
    struct Libelle { float x, y, k; int cote; uint8_t c[4]; Police police; std::string s; };       // y : milieu de la ligne ; cote -1 gauche, 0 milieu, 1 droite
    struct Aplat { float x, y, l, h; uint8_t c[4]; };
    struct Icone { const char* image; float x, y, l, h, alpha; };                                   // image du paquet GAME ; milieu et taille
    const char* fond = nullptr;                // image du disque sur tout l'écran, sous le reste
    float noir = 0;                            // voile sur le jeu, 0 à 1
    bool araignee = false;
    bool carte = false;
    float carte_x = 0, carte_z = 0, carte_portee = 1000;       // milieu, et mètres du milieu au bord haut
    std::vector<std::string> panneaux, panneaux_carte;         // débuts des noms à montrer, dans PM_ALL et MAIN_MAP
    std::vector<Aplat> aplats;
    std::vector<Icone> icones;
    std::vector<Aplat> voiles;                 // par-dessus les icônes
    std::vector<Libelle> libelles;
};

class Ecrans {
public:
    enum Page { JEU, LEGAL, TITRE, PRINCIPAL, PAUSE, CARTE, MISSIONS, STATUT, OPTIONS, EMPLACEMENTS, QUESTION, MESSAGE, COMPTOIR, NOM, BALANCEMENT, COSTUMES, BILAN };

    Reglages reglages;
    InfosJeu infos;
    EntetePartie parties[Sauvegardes::NOMBRE];
    std::string nom_partie;                    // saisi au début d'une partie, ou repris de celle qu'on charge
    std::function<std::string(int)> texte;     // textes des menus du disque (0 à 213) ; facultatif

    Page page() const { return page_; }
    bool jeu() const { return page_ == JEU; }
    int emplacement() const { return emplacement_; }           // pour CHARGER et SAUVER
    const char* bruit() const { return bruit_; }               // à jouer après avancer(), ou nullptr

    void demarrer();                           // avertissement, puis titre
    void titre();
    void liste();                              // la pause, ouverte sur la liste des missions
    void pause();                              // depuis le jeu
    void bilan() { en_jeu_ = true; avant_ = 0xFFFFFFFF; bruit_ = nullptr; aller(BILAN); }       // « mission terminée », avec infos.bilan_*
    void comptoir(int choix = 0);              // le magasin, avec infos.offres ; offre() dit l'article quand on rend ACHETER
    void fermer();                             // retour au jeu
    void message(const std::string& s, Page apres);
    Demande avancer(const Entrees& e, float dt);
    void composer(Affiche& a) const;
    void attendre(Affiche& a, float part) const;               // écran de chargement du jeu, part de 0 à 1
    void borner_carte(float x0, float z0, float x1, float z1) { bornes_[0] = x0; bornes_[1] = z0; bornes_[2] = x1; bornes_[3] = z1; }

    static std::string duree(double s);        // « 2:05:33 »
    int choix() const { return choix_; }
    int offre() const { return offre_; }

private:
    struct Ligne { std::string nom, valeur; int code; bool actif; int niveau; };     // niveau 0 à 10 : une jauge ; -1 : aucune
    std::vector<Ligne> lignes() const;
    std::string t(int n, const char* secours) const;
    void aller(Page p, int choix = 0);
    void demander(const std::string& s, Demande d, Page non);
    void refuser();
    Demande valider(int code);
    void regler(int code, int sens);
    bool dans_pause() const { return page_ >= PAUSE && page_ <= EMPLACEMENTS && en_jeu_; }
    void libelle(Affiche& a, float x, float y, float k, int cote, const uint8_t* c, const std::string& s, Affiche::Police p = Affiche::NEUE) const;
    void aide(Affiche& a, const std::vector<std::pair<char, std::string>>& l) const;

    Page page_ = JEU, apres_ = JEU, page_non_ = JEU;
    Demande saisir(uint32_t appuis);
    std::string nom_;
    int ligne_ = 0, colonne_ = 0;              // le curseur du clavier
    bool neuve_ = false;                       // la page des emplacements choisit où ranger une partie neuve
    int choix_ = 0, emplacement_ = 0, offre_ = 0;
    bool en_jeu_ = false, sauver_ = false, regle_ = false;
    Demande question_ = Demande::RIEN;
    std::string phrase_;
    const char* bruit_ = nullptr;
    uint32_t avant_ = 0xFFFFFFFF;              // un bouton tenu à l'ouverture d'un écran ne compte pas
    float tenu_ = 0, temps_ = 0, inactif_ = 0;
    float carte_x_ = 0, carte_z_ = 0, portee_ = 700;
    float bornes_[4] = {-6000, -6000, 6000, 6000};
};

}  // namespace sm2
