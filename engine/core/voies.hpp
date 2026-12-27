// Réseau de circulation d'un quartier : voies des voitures, voies des trottoirs, carrefours.
// Ressource de type 0x09 du jeu (« ai spline path »), déduite des données : voir notes/registre.md.
#pragma once
#include "base.hpp"

namespace sm2 {

struct Voie {
    int depuis = 0, vers = 0;              // carrefours de départ et d'arrivée, dans le même quartier
    float longueur = 0;
    uint32_t options = 0;                  // bit 2 : route ; les autres ne sont pas compris
    std::vector<V3> points;                // à un mètre au-dessus du trottoir
};

struct Carrefour {
    // Côté 0 : la rue arrive par +z ; 1 : par +x ; 2 : par -z ; 3 : par -x.
    struct Cote { std::vector<int> arrivees, departs; } cotes[4];   // rang + 1 ; positif : trottoir, négatif : route
    uint16_t bord = 0;                     // non nul : partagé avec le quartier voisin, qui a le même numéro
    std::string rues[4];                   // noms des rues, quand le fichier les donne
};

struct Voies {
    std::string quartier;
    std::vector<Voie> routes, trottoirs;
    std::vector<Carrefour> carrefours;
    Boite boite;
    bool lire(Vue fichier);
};

}  // namespace sm2
