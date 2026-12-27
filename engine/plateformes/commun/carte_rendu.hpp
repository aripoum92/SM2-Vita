// La mini-carte à l'écran : un disque en bas à gauche, tourné comme la caméra. Un seul appel d'affichage.
#pragma once
#include "../../core/carte.hpp"
#include "../../core/texture.hpp"

namespace sm2 {

struct ReperCarte {
    V3 ou;
    uint8_t couleur[4];
    bool au_bord;          // trop loin : ramené au bord du disque (sinon il est caché)
};

class CarteRendu {
public:
    bool dedans = false;                       // dans une pièce : un disque uni, sans les rues
    float portee = 200;    // mètres visibles du centre au bord
    float taille = 1;      // du disque
    // Select, « le zoom de la carte » du jeu : de près, puis agrandie avec tout le voisinage, puis comme d'ordinaire.
    void zoomer() { cran_ = (cran_ + 1) % 3; }
    int cran() const { return cran_; }
    void avancer(float dt);
    // Où écrire l'heure, sous le disque agrandi ; faux tant qu'il ne l'est pas.
    bool place(int L, int H, float& x, float& y) const;

    void preparer();
    void nord(const Image& n);     // facultatif : le « N » du jeu (I_MINIMAP_N), posé sur le bord (nord supposé = +z)
    void dessiner(const Carte& carte, V3 joueur, float cap_joueur, float cap_camera, const std::vector<ReperCarte>& reperes, int L, int H);

    int appels = 0;                // de la dernière image
    size_t sommets() const { return v_.size(); }

private:
    struct SommetEcran { float x, y, z; uint8_t c[4]; };
    void point(float x, float y, const uint8_t c[4]) { v_.push_back({x, y, 0, {c[0], c[1], c[2], c[3]}}); }
    void triangle(float ax, float ay, float bx, float by, float cx, float cy, const uint8_t c[4]) { point(ax, ay, c); point(bx, by, c); point(cx, cy, c); }
    std::vector<SommetEcran> v_;
    std::vector<SommetCarte> plan_;
    Image nord_;
    float vu_x_ = 1e9f, vu_z_ = 1e9f;      // centre et nombre de tuiles de la dernière découpe
    float vu_portee_ = 0;
    int vues_ = 0, cran_ = 0;
    unsigned tampon_ = 0;                  // le plan découpé, en mètres autour de ce centre
};

}  // namespace sm2
