// L'affichage du jeu pendant la partie, tel que le disque le décrit : IGO_GAUGE (vie, élan, jauge de héros, chronomètre, cadre des textes),
// IGO_GAUGE_BOSS et IGO_CAR_HEALTH_METER. Ce fichier rend des triangles ; le dessin est dans plateformes/commun/jauges_rendu.hpp.
#pragma once
#include "archive.hpp"
#include "panneaux.hpp"
#include "police.hpp"
#include "texture.hpp"
#include <map>

namespace sm2 {

// Un repère à l'écran (« poi_icon_* » d'IGO_GAUGE) : en points de l'écran ; hors champ, tenu au bord avec sa flèche.
struct Indice {
    enum { PARLER, AIDER, BANDIT, OBJECTIF, HISTOIRE, VOLONTAIRE, DEFI, URGENCE, CAMERA, ROND, SORTES };      // ordre de l'exécutable (0x372000)
    int icone = HISTOIRE;
    float x = 0, y = 0;
    bool dehors = false, derriere = false;
    bool cache = false;                    // quelque chose le masque : son cercle est en pointillés
    float perdu = 0;                       // d'un bandit : la vie déjà ôtée, de 0 à 1 ; son cercle jaunit d'autant depuis le haut
    float metres = -1;                     // écrits au-dessus ; négatif : rien
    float angle = 0;                       // vers où il est, quand il est dehors ; 0 : à droite, sens des aiguilles
};
// Teintes relevées sur une vidéo du jeu : vert qui appelle, rouge le bandit, jaune où aller et qui secourir, bleu l'histoire, blanc le lieu de la tâche.
const uint8_t* teinte_indice(int icone);

// Ce qu'il y a à montrer. Une valeur négative : rien.
struct EtatJauges {
    float sante = 1;                       // 0 à 1
    float elan = 0;                        // saut chargé, 0 à 1
    float heros = 0;                       // points de la jauge de héros
    bool reflexes = false;                 // elle se vide : réflexes d'araignée en marche
    float boss = -1, voiture = -1;
    float poursuite = -1;                  // l'avance de celle qu'on poursuit, 0 à 1
    float mysterio = -1;                   // sa barre de vie démesurée, 0 à 3 couches
    std::string icone;                     // « rhino », « shocker », « doc_ock », « mysterio », ou rien
    float compte = -1;                     // barre sous le chronomètre
    float chrono = -1;                     // secondes affichées ; négatif : rien
    int teinte = 0;                        // du chronomètre : 0 vert, 1 jaune, 2 rouge, 3 rouge qui clignote
    int pizzas = 0, etat_pizzas = 0;       // à livrer, et leur état, de 0 (parfait) à 4
    int compteur = 0;                      // 1 : appareil photo, 2 : écrans à détruire, dans le même cadre que les pizzas
    enum Cadre { SANS, COMPTE, MARQUES, COUPS } cadre_vert = SANS;      // en haut à droite : « journalistes sauvés 0/6 », les deux marques, les trois coups
    int coups = 0;                         // déjà pris, sur trois
    bool invite = false;                   // le cartouche vert « bouton, mot », en haut au milieu
    int bonus = -1;                        // jeton ramassé : numéro de son dessin
    std::vector<Indice> indices;
    float bandeau = -1;                    // ouverture d'un chapitre : de 0 (invisible) à 1 (en place)
    bool nu = false;                           // ni vie, ni jauge bleue
    bool cadre = false;                    // le cadre des textes, en bas à gauche
};

class Jauges {
public:
    float temps() const { return temps_; }
    struct Point { float x, y, u, v; uint8_t c[4]; };
    struct Trace { std::string image; std::vector<Point> p; };      // des triangles ; image vide : un aplat
    static constexpr float PALIERS[3] = {2000, 6000, 14000};          // HERO_METER_LEVEL_1 à 3, posés par le script CITY

    // Faux si l'affichage du disque manque ; `images` reçoit les textures à envoyer.
    bool preparer(Archive& a, std::map<std::string, Image>& images);
    bool pret() const { return !base_.elements.empty(); }
    void avancer(const EtatJauges& e, float dt);      // traîne de la vie perdue, clignotement
    // Écran de L x H points. Les cercles du disque (640 x 480) restent ronds : une seule échelle, chaque groupe tenu à son bord.
    void dialogue(int L, int H, std::vector<Trace>& l) const;      // le fond et le cadre du panneau de message
    void composer(const EtatJauges& e, int L, int H, std::vector<Trace>& l) const;
    const PlaceTexte* place(const std::string& n) const { return base_.place(n); }

private:
    enum Bord { GAUCHE, CENTRE, DROITE };
    struct Pose { float k, ox, oy; };
    static Pose pose(Bord b, int L, int H);
    static void secteur(const Panneau& p, float debut, float fin, const uint8_t c[4], const Pose& q, std::vector<Trace>& l, const std::string& image);
    static void droit(const Panneau& p, const Pose& q, std::vector<Trace>& l, const std::string& image, const uint8_t* c = nullptr, float part = 1);
    Panneaux chapitre_;
    void chiffres(std::vector<Trace>& l, const std::string& s, float x, float bas, float k, const uint8_t c[4]) const;
    Police zeros_;
    int zeros_l_ = 1, zeros_h_ = 1;
    Panneaux base_, boss_, voiture_, mysterio_, compteur_, bonus_;
    float traine_ = 1, traine_boss_ = 1, temps_ = 0;
};

}  // namespace sm2
