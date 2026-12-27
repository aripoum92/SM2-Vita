// Table des missions d'un quartier (ressource 0x15) : pour chaque mission, ses emplacements possibles et leurs réglages.
#pragma once
#include "base.hpp"
#include <memory>

namespace sm2 {

struct Repere3 { V3 p, avant, haut; };

struct Plan3 { V3 cible, oeil; };          // un plan de caméra : ce qu'elle regarde, puis où elle est

struct Ancrage { V3 p, q, avant, haut; };  // place d'un personnage pour une scène ; seul p est lu par les scripts, le sens du reste est déduit des valeurs

// Une mission n'est proposée que si toutes ses conditions sont vraies : une variable du jeu comparée à un nombre ou à une autre variable.
struct Condition {
    uint32_t variable = 0, genre = 0;      // place en octets ; genre : 1 dans les bits bas = égalité, les autres comparaisons ne sont pas établies
    float valeur = 0;                      // sans objet si `autre` est vrai
    uint32_t place = 0;                    // de la variable comparée, si `autre` est vrai
    bool partie = false, autre = false, autre_partie = false;   // variable de la partie (sauvée) ou commune
    bool egalite() const { return (genre & 0x3F) == 1 && !autre; }
};

struct CasMission {
    std::string nom;                       // le script à lancer : « city_trick_race », « sh_purse_snatch_00 »...
    V3 ou;                                 // le point de départ
    std::vector<V3> positions;
    std::vector<Repere3> reperes;
    std::vector<float> nombres;            // sens propre à chaque script
    std::vector<std::string> textes;
    std::vector<Plan3> plans;              // ces deux listes ne servent qu'à la table de l'histoire (paquet CITY)
    std::vector<Ancrage> ancrages;
    std::shared_ptr<const std::vector<Condition>> conditions;   // les mêmes pour tous les cas d'une mission ; jamais nul après lecture
};

// Faux si la table n'a pas la forme attendue.
bool lire_missions(Vue v, std::vector<CasMission>& cas);

// Numéro d'histoire demandé par la mission (variable de la partie 0xD6C), -1 si elle n'en demande pas.
int numero_histoire(const CasMission& c);

}  // namespace sm2
