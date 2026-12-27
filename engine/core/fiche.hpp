// Ce que la fiche d'un personnage ou d'une arme (ressource 3) dit des combats : points de vie, dégâts de chaque geste, gestes de chaque action.
#pragma once
#include "base.hpp"
#include <map>
#include <string>
#include <vector>

namespace sm2 {

struct FicheCoup {
    int degats = 0;                        // en points de vie
    uint32_t drapeaux = 0;
    float lance = 0;                       // vitesse donnée à la victime, vers le haut le plus souvent ; 0 : aucune
    bool renverse() const { return drapeaux & 0x10; }
};

struct FicheCombat {
    int vie = 0;                           // 0 : la fiche n'en donne pas
    std::map<std::string, FicheCoup> coups;                       // par animation, ceux qui blessent
    // PUNCH, HEAVY_MELEE_ATTACK, USE_ITM_PIPE_R... : une même animation peut blesser plus ou moins selon l'action.
    std::map<std::string, std::vector<std::pair<std::string, FicheCoup>>> actions;
};
// Table « geste général -> animations » d'une fiche, avec la place de chaque enregistrement.
std::map<std::string, std::vector<std::pair<std::string, size_t>>> table_des_gestes(Vue entite);
FicheCombat lire_combat(Vue entite);

struct FicheTir { int degats = 0, chargeur = 0; float cadence = 0, ecart = 0; };      // secondes entre deux coups, écart en radians
FicheTir lire_tir(Vue arme);

}  // namespace sm2
