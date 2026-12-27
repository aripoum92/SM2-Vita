// Montre une scène : caméra et acteurs.
#pragma once
#include "../../core/projection.hpp"
#include "rendu.hpp"

namespace sm2 {

inline Camera camera_de(const Projection& p, float ratio) {
    Camera c;
    c.oeil = p.vision().oeil;
    p.vision().angles(c.cap, c.pente, c.roulis);
    c.champ = p.vision().champ_vertical(ratio) * 57.29578f;
    c.proche = 0.1f;
    return c;
}

inline void montrer(Rendu& r, Projection& p) {
    for (size_t k = 0; k < p.troupe().size(); k++) {
        Projection::Acteur& x = p.troupe()[k];
        const std::string cle = "SCENE" + std::to_string(k);
        if (x.objet) {
            for (size_t i = 0; i < x.objet->pieces.size(); i++) {
                const Marionnette::Piece& m = x.objet->pieces[i];
                Objet y;
                y.nom = cle + "/" + std::to_string(i);
                if (x.present) y.lots = &m.lots;
                y.images = &x.objet->images;
                y.place = m.place;
                y.modele = 0x5CE00000u + unsigned(k * 64 + i);
                const V3 ou{m.place.m[3][0], m.place.m[3][1], m.place.m[3][2]}, g{m.rayon, m.rayon, m.rayon};
                y.boite.ajouter(ou - g); y.boite.ajouter(ou + g);
                r.objet(y);
            }
            if (!x.objet->tubes.empty()) {
                Objet y;
                y.nom = cle + "/tubes";
                if (x.present && !x.objet->fils.empty()) y.lots = &x.objet->fils;
                y.images = &x.objet->images;
                y.modele = 0x5CEF0000u + unsigned(k);
                y.version = x.objet->version;
                for (const Lot& l : x.objet->fils) for (size_t i = 0; i < l.sommets.size(); i += 7) y.boite.ajouter({l.sommets[i].x, l.sommets[i].y, l.sommets[i].z});
                r.objet(y);
            }
        } else if (x.corps) {
            if (!x.present) { r.oublier(cle); continue; }
            Boite b;
            for (const Lot& l : x.corps->lots) for (size_t i = 0; i < l.sommets.size(); i += 16) b.ajouter({l.sommets[i].x, l.sommets[i].y, l.sommets[i].z});
            if (b.vide()) continue;
            b.min = b.min - V3{0.5f, 0.5f, 0.5f}; b.max = b.max + V3{0.5f, 0.5f, 0.5f};
            r.mobile(cle, x.corps->lots, x.corps->images, b);
        }
    }
}

// Après la scène : ses acteurs quittent la puce.
inline void ranger_scene(Rendu& r) { r.oublier_tout("SCENE"); }

}  // namespace sm2
