// Textures TIM2 du jeu : palettes 4 et 8 bits, couleurs directes, dictionnaires (types 6 et 7), palettes multiples.
#pragma once
#include "base.hpp"

namespace sm2 {

struct Image {
    int l = 0, h = 0;
    Octets rgba;          // 4 octets par point ; alpha 255 = opaque
    bool double_lum = false;   // couleurs notées à la manière de la PS2 : 128 = pleine intensité
    bool transparente = false; // au moins un point d'alpha intermédiaire
    bool decoupee = false;     // au moins un point presque invisible
};

enum class Lecture { OK, NON_GERE, ERREUR };
Lecture lire_texture(Vue fichier, Image& image);
// Texture à palettes multiples (type 5) : une image par nom.
Lecture lire_texture_multi(Vue fichier, std::vector<std::pair<std::string, Image>>& images);

}  // namespace sm2
