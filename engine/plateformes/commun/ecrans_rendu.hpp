// Dessin des écrans : les panneaux, les images et les polices du disque quand ils existent, sinon des aplats et la petite police.
#pragma once
#include "../../core/ecrans.hpp"
#include "../../core/panneaux.hpp"
#include "../../core/plan.hpp"
#include "carte_rendu.hpp"
#include "texte.hpp"
#include <map>

namespace sm2 {

class EcransRendu {
public:
    // Lit le paquet GAME ; faux s'il manque quelque chose (les écrans restent utilisables).
    bool preparer(Archive& a);
    void carte(const PlanVille& p);            // à rappeler quand le plan s'est agrandi
    // `reperes` et `joueur` ne servent qu'à la grande carte. Le jeu est déjà dessiné dessous.
    void dessiner(const Affiche& a, V3 joueur, float cap, const std::vector<ReperCarte>& reperes, int L, int H);
    void fournir(const std::string& nom, const Image* i);      // remplace une image désignée par une icône ; nul : la retire
    int appels = 0;

private:
    struct Point { float x, y, z, u, v; uint8_t c[4]; };
    struct Lot { unsigned texture; std::vector<Point> v; };
    struct Img { unsigned texture = 0; float l = 1, h = 1; };
    void quad(unsigned texture, const Point& a, const Point& b, const Point& c, const Point& d);      // haut gauche, bas gauche, haut droit, bas droit
    void aplat(float x, float y, float l, float h, const uint8_t c[4]);
    void panneaux(const Panneaux& p, const std::vector<std::string>& debuts);
    void vider();
    unsigned image(const std::string& nom) const { auto i = images_.find(nom); return i == images_.end() ? 0 : i->second.texture; }
    std::string image_de(const std::string& panneau) const;

    Texte polices_[3];
    float montee_[3] = {7, 7, 7};              // hauteur d'une capitale, en points de l'écran 640 x 480
    bool police_[3] = {};
    std::map<std::string, Img> images_;
    Panneaux pause_, carte_, araignee_;
    std::vector<Lot> lots_;
    float ex_ = 1, ey_ = 1;
    unsigned tampon_ = 0;
    int sommets_carte_ = 0;
};

}  // namespace sm2
