// Textures dessinées par nous, pour les 61 images du disque dont le format n'est pas lu (types 8 et 9).
#pragma once
#include "texture.hpp"
#include <string>

namespace sm2 {
// Une matière choisie d'après le nom (moquette, carrelage, bois, métal...) ; faux si rien ne convient.
bool refaire_texture(const std::string& nom, Image& image);
}
