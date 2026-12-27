// Fiches des armes : voir armes.cpp.
#pragma once
#include "archive.hpp"
#include "base.hpp"
#include <map>
#include <string>

namespace sm2 {

// Une arme que la fiche d'un personnage sait tenir : l'objet du disque, l'os qui le porte et comment il s'y pose ; de même pour l'étui.
struct FicheArme {
    enum Feu { AUCUN, COUP, RAFALE, PRECISION };
    std::string objet, main, etui;
    V3 angles, ou, angles_etui, ou_etui;
    float portee = 30;
    Feu feu = AUCUN;
    bool baton = false;
};
std::map<std::string, FicheArme> lire_armes(Vue entite);             // par emplacement : « R_PISTOL »
M4 pose_arme(V3 degres, V3 ou);

}  // namespace sm2
