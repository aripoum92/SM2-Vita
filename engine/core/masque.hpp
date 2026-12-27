// Ce que les immeubles cachent. Autour de l'œil, 1 024 directions : pour chacune, la pente au-dessous de laquelle un immeuble
// arrête le regard, retenue par paliers de distance. Une boîte plus basse que ce profil dans toutes ses directions est cachée.
#pragma once
#include "ville.hpp"

namespace sm2 {

class Masque {
public:
    static constexpr int DIRECTIONS = 512, PALIERS = 14;
    void preparer(V3 oeil);
    void poser(const Immeuble& b);
    void fermer();                                        // après le dernier immeuble
    // Ce que l'on voit d'un groupe de choses voisines : au-dessous de `creux`, rien, dans aucune de ses directions.
    struct Regard { float creux = -1e9f, pres = 0, loin = 0; };
    Regard sonder(const Boite& b) const;
    bool cache(const Regard& r, float y_haut) const {     // vaut pour toute boîte comprise dans celle du regard
        const float h = y_haut - oeil_.y;
        return r.pres > 0 && h < r.creux * (h > 0 ? r.pres : r.loin);
    }
    bool cache(const Boite& b) const { return cache(sonder(b), b.max.y); }
    int poses() const { return poses_; }
private:
    static float palier(int k);
    V3 oeil_;
    int poses_ = 0;
    std::vector<float> pente_ = std::vector<float>(size_t(DIRECTIONS * PALIERS));    // rangées par palier
    std::vector<V3> sens_;
};

// Range les triangles d'un lot par cases, pour n'en dessiner que les cases visibles.
void trancher(Lot& l);

}  // namespace sm2
