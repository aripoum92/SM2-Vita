// Ce que chacun sait dire : voir voix.cpp.
#pragma once
#include "archive.hpp"
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace sm2 {

struct FicheVoix {
    std::map<std::string, std::vector<std::string>> groupes;              // « TAUNT » -> TJAIV014, TJAIV015…
    std::array<float, 8> nombres{};                                        // SD_NUM_1 à SD_NUM_8 : le 2 est ce qu'il rapporte, le 5 le numéro de sa voix
    bool vide() const { return groupes.empty(); }
};
FicheVoix lire_voix(Vue entite);
std::string prefixe_voix(const FicheVoix& g);                              // « TJ » : les deux premières lettres de ses propres répliques

}  // namespace sm2
