// Obstacles qui bougent : boîtes posées au sol et orientées. Refaites à chaque image, elles ne touchent pas à la
// grille des collisions fixes. Peu nombreuses (autour du joueur seulement), elles se parcourent une à une.
#pragma once
#include "collision.hpp"
#include <algorithm>

namespace sm2 {

struct Bloc {
    V3 centre, avant{0, 0, 1};             // milieu de la face du dessous ; direction de la longueur
    float demi_largeur = 0, demi_longueur = 0, hauteur = 0;
    V3 vitesse;
};

struct Blocs {
    std::vector<Bloc> liste;

    // Premier dessus de boîte sous un point : on peut s'y poser.
    bool dessous(V3 o, float longueur, Impact& i) const {
        bool touche = false;
        for (const Bloc& b : liste) {
            float x, z;
            local(b, o, x, z);
            const float d = o.y - (b.centre.y + b.hauteur);
            if (std::fabs(x) > b.demi_largeur || std::fabs(z) > b.demi_longueur || d < 0 || d > longueur) continue;
            longueur = d;
            i.distance = d; i.point = o - V3{0, d, 0}; i.normale = {0, 1, 0};
            touche = true;
        }
        return touche;
    }
    // Repousse une boule hors des boîtes, par la face la plus proche ; rend le nombre de contacts.
    int repousser(V3& c, float rayon, V3& normale) const {
        int contacts = 0;
        for (const Bloc& b : liste) {
            float x, z;
            local(b, c, x, z);
            const float y = c.y - b.centre.y;
            const V3 droite{b.avant.z, 0, -b.avant.x};
            const float px = std::max(-b.demi_largeur, std::min(b.demi_largeur, x)), pz = std::max(-b.demi_longueur, std::min(b.demi_longueur, z)),
                        py = std::max(0.f, std::min(b.hauteur, y));
            V3 e{x - px, y - py, z - pz};
            float l = std::sqrt(scal(e, e)), pousse;
            if (l >= rayon) continue;
            if (l > 1e-4f) { e = e * (1 / l); pousse = rayon - l; }
            else {                         // centre à l'intérieur : la sortie la plus courte, jamais par le dessous
                const float dx = b.demi_largeur - std::fabs(x), dz = b.demi_longueur - std::fabs(z), dy = b.hauteur - y;
                if (dy < dx && dy < dz) { e = {0, 1, 0}; pousse = dy + rayon; }
                else if (dx < dz) { e = {x < 0 ? -1.f : 1.f, 0, 0}; pousse = dx + rayon; }
                else { e = {0, 0, z < 0 ? -1.f : 1.f}; pousse = dz + rayon; }
            }
            normale = droite * e.x + V3{0, e.y, 0} + b.avant * e.z;
            c = c + normale * pousse;
            contacts++;
        }
        return contacts;
    }
    // Vitesse de la boîte sur laquelle on se tient, nulle ailleurs.
    V3 portage(V3 pieds) const {
        Impact i;
        for (const Bloc& b : liste) {
            float x, z;
            local(b, pieds, x, z);
            if (std::fabs(x) <= b.demi_largeur && std::fabs(z) <= b.demi_longueur && std::fabs(pieds.y - b.centre.y - b.hauteur) < 0.15f) return b.vitesse;
        }
        return {};
    }

private:
    static void local(const Bloc& b, V3 p, float& x, float& z) {
        const V3 d = p - b.centre;
        x = d.x * b.avant.z - d.z * b.avant.x;
        z = d.x * b.avant.x + d.z * b.avant.z;
    }
};

}  // namespace sm2
