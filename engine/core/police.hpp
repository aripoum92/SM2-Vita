// Polices du jeu (type 0x0D) : un fichier texte qui donne, caractère par caractère, son rectangle dans l'image
// de même nom et son avance. Les codes sont ceux de Latin-1.
#pragma once
#include "base.hpp"

namespace sm2 {

struct Glyphe {
    int x = 0, y = 0;          // coin du rectangle dans l'image
    int avance = 0;            // 0 : caractère absent
    int gx = 0, gy = 0;        // décalage à l'affichage, depuis la plume et le haut de la ligne
    int l = 0, h = 0;          // taille du rectangle
};

// Un bouton dans un texte : un seul octet, que l'affichage remplace par son dessin (police I_BUTTON_ICONS du disque).
#define T_CROIX "\x01"
#define T_CARRE "\x02"
#define T_TRIANGLE "\x03"
#define T_ROND "\x04"
#define T_FLECHE_HAUT "\x05"
#define T_MANCHE "\x06"
inline const char* bouton_en_lettres(uint32_t c) { static const char* const N[7] = {"", "CROIX", "CARRE", "TRIANGLE", "ROND", "HAUT", "MANCHE"}; return c < 7 ? N[c] : ""; }
inline char bouton_dessine(uint32_t c) { return c < 7 ? " \"#$%).!"[c] : ' '; }      // son caractère dans cette police

struct Police {
    int hauteur = 0, montee = 0, premier = 0;
    std::vector<Glyphe> glyphes;

    bool lire(Vue fichier);        // faux si le fichier est coupé ou incohérent ; la police est alors vide
    const Glyphe* glyphe(uint32_t code) const {
        if (code < uint32_t(premier) || code - uint32_t(premier) >= glyphes.size()) return nullptr;
        const Glyphe& g = glyphes[code - uint32_t(premier)];
        return g.avance > 0 ? &g : nullptr;
    }
};

// Caractère suivant d'un texte en UTF-8 ; un octet qui n'en fait pas partie est lu comme du Latin-1.
uint32_t caractere(const std::string& s, size_t& i);
uint32_t majuscule_latine(uint32_t c);
uint32_t sans_accent(uint32_t c);      // majuscule accentuée -> lettre de base

}  // namespace sm2
