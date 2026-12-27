// Scripts compilés du jeu (ressources 0x0C) : objets, fonctions nommées, textes, instructions. Même lecture que tools/scripts.py.
// La machine qui les exécute viendra par-dessus ; ici, rien que la lecture.
#pragma once
#include "base.hpp"

namespace sm2 {

struct CodeScript {
    struct Fonction { std::string signature; uint32_t parametres = 0, debut = 0, mots = 0; bool methode = false; };
    // Rangés par numéro, comme le code les appelle. `statique` : octets communs ; `taille` : octets de chaque instance.
    struct Objet { std::string nom; uint32_t statique = 0, taille = 0, annoncees = 0; std::vector<Fonction> fonctions; };
    // Variable de départ de l'objet global : un nombre (genre -3), ou une instance (-2, ou -1 si un bout de code donne ses arguments).
    struct Variable { uint32_t place = 0; int genre = 0; uint32_t valeur = 0; int objet = 0; std::string nom; uint32_t debut = 0, mots = 0; };
    struct Instruction { uint32_t place = 0, suite = 0; uint8_t op = 0, genre = 0, taille = 0; uint16_t a = 0, b = 0; };
    std::string nom;
    Octets code;
    std::vector<Objet> objets;
    std::vector<std::string> textes;
    std::vector<Variable> variables;
    int global = -1;                                                         // l'objet qui porte le nom du script

    bool lire(Vue v);
    // Rend faux si l'instruction est inconnue ou sort de la fonction qui finit à `fin`.
    bool instruction(uint32_t place, uint32_t fin, Instruction& i) const;
    const Fonction* fonction(uint16_t objet, uint16_t numero) const;
};

}  // namespace sm2
