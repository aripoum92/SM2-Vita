// Petits textes à l'écran : police 5 x 7 dessinée pour ce projet (majuscules, chiffres, ponctuation).
#pragma once
#include "../../core/police.hpp"
#include "../../core/texture.hpp"
#include <string>

namespace sm2 {
class Texte {
public:
    void preparer();
    // Police du jeu et son image, après preparer(). La 5 x 7 reste le secours, caractère par caractère.
    bool employer(const Police& p, const Image& image);
    void boutons(const Police& p, const Image& image);         // dessins des boutons ; sans eux, leurs noms en lettres
    float largeur(float taille, const std::string& s) const;   // place que prendra ecrire()
    void debut(int largeur, int hauteur);           // repère en points, origine en haut à gauche
    void ecrire(float x, float y, float taille, const std::string& s, const float couleur[4]);
    void panneau(float x, float y, float l, float h, const float couleur[4]);   // rectangle uni, entre debut() et fin()
    void fin();

private:
    const Glyphe* du_jeu(uint32_t& code) const;
    unsigned texture_ = 0, texture_jeu_ = 0, texture_boutons_ = 0;
    Police police_, boutons_;
    float boutons_l_ = 1, boutons_h_ = 1;
    float image_l_ = 1, image_h_ = 1, capitale_ = 12;
    int haut_ = 0;
};
}  // namespace sm2
