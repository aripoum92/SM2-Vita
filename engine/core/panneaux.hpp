// Panneaux d'interface du disque (type 0x0E du paquet GAME) : PM_ALL (menu pause), MAIN_MAP (carte), MC_ALL (fin de mission),
// CHAPTER_TITLES... Des quadrilatères nommés et des places de textes, dans un écran de 640 x 480, y vers le bas.
#pragma once
#include "base.hpp"

namespace sm2 {

struct Piece {
    struct Point { float x, y, u, v; uint8_t c[4]; } p[4];     // haut gauche, bas gauche, haut droit, bas droit ; 255 = plein
    float fond = 0;                                             // le plus grand se dessine en premier
    bool texturee = false;                                      // l'image n'est pas nommée dans le fichier
};

struct Panneau {
    std::string nom;
    bool visible = true;
    std::vector<Piece> pieces;
    // Une jauge ronde : un secteur d'ellipse, de l'angle `debut` à `fin` (x vers la droite, y vers le bas), pris au même angle dans l'image.
    struct Rond { bool oui = false; float x = 0, y = 0, u = 0, v = 0, debut = 0, fin = 0, rx = 0, ry = 0, ru = 0, rv = 0; } rond;
    float fond() const { return pieces.empty() ? 0 : pieces[0].fond; }
};

struct PlaceTexte {
    std::string nom;
    float x = 0, y = 0, echelle = 1, fond = 0;
    uint8_t c[4] = {255, 255, 255, 255};       // rouge, vert, bleu, alpha
};

struct Panneaux {
    std::vector<Panneau> elements;
    std::vector<PlaceTexte> textes;

    // Garde ce qui a pu être lu ; faux si rien n'est lisible ou si le fichier s'arrête avant la fin.
    bool lire(Vue v);
    const Panneau* trouver(const std::string& nom) const;
    const PlaceTexte* place(const std::string& nom) const;
};

}  // namespace sm2
