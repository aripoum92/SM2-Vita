// La garde-robe : deux costumes de notre invention, peints par calcul sur le corps du héros, et des réglages de couleur appliqués, sur la
// console seulement, à l'image que le joueur a sur son disque. Aucune image du jeu ici.
#pragma once
#include "modele.hpp"
#include "texture.hpp"
#include <memory>

namespace sm2 {

struct Tenue { const char *nom, *texte; uint8_t teintes[3][4]; };      // trois couleurs pour le menu

constexpr int NB_PEINTES = 3, NB_TENUES = 6;                             // au-delà des peintes : la tenue du disque, reteinte
const Tenue& tenue(int n);                                              // 0 : celle du disque

// L'image d'un costume, de la taille voulue, pour ces maillages (posés bras écartés, y vers le haut, visage vers +z). Vide pour la tenue 0.
std::shared_ptr<const Image> peindre_tenue(int n, const std::vector<Morceau>& corps, int l, int h);

// La même image, ses rouges et ses bleus remplacés par les deux couleurs de la tenue ; ombres, coutures et yeux restent. Vide si `n` se peint.
std::shared_ptr<const Image> reteindre(int n, const Image& disque);

}  // namespace sm2
