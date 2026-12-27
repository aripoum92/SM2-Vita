// Repères de temps rangés dans une animation (canaux « signal ») : instants où un coup porte, où un pied se pose...
// Lecture à part : le lecteur d'animations saute ces canaux et n'est pas modifié.
#pragma once
#include "animation.hpp"

namespace sm2 {

struct Reperes {
    std::vector<std::vector<float>> temps;   // par canal de signal du squelette, en secondes
    // Premier instant du canal, ou `defaut` s'il est vide.
    float premier(size_t canal, float defaut = -1) const { return canal < temps.size() && !temps[canal].empty() ? temps[canal][0] : defaut; }
};

// Faux si le fichier ne suit pas la forme attendue (nombre, puis autant d'instants croissants compris dans la durée).
bool lire_reperes(Vue fichier, const Squelette& s, Reperes& r);

}  // namespace sm2
