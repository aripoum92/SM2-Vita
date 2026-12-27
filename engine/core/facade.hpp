// Bas d'immeubles laissés ouverts par le jeu : d'ordinaire une devanture, un voisin ou le terrain les ferme.
#pragma once
#include "ville.hpp"

namespace sm2 {

bool dans_emprise(const Immeuble& b, V3 p);       // vu du dessus

// Ferme par un mur invisible le bas ouvert de l'immeuble i, case par case, là où ni image déjà présente dans `s`, ni
// autre immeuble, ni terrain ne le ferme. À appeler avant Solide::ranger. Rend le nombre de cases murées.
// `pans` : leurs quatre coins (bas gauche, bas droit, haut gauche, haut droit), pour les montrer.
int boucher_bas(Solide& s, const std::vector<Immeuble>& immeubles, size_t rang, Solide* vers = nullptr, std::vector<V3>* pans = nullptr);

}  // namespace sm2
