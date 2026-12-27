// Un personnage : modèle déformé par son squelette, animations, lots prêts à afficher.
// `Personnage` porte ce qui se partage (modèle, textures, animations) ; `Corps` est un individu dans la ville.
#pragma once
#include "animation.hpp"
#include "ville.hpp"

namespace sm2 {

struct Corps {
    std::vector<M4> os;                    // dernière pose, repère du personnage
    std::vector<Lot> lots;
    int niveau = 0;                        // niveau de détail, 0 = le plus fin
    int variante = 0;                      // habits et visage : rang dans les listes de textures
    size_t triangles() const;
};

class Personnage : public Corps {          // le premier individu est compris, pour le héros
public:
    // Modèle dans le paquet donné ; squelette et textures cherchés là, puis dans GAME et CITY.
    // `squelette` : celui des animations. Vide = celui du modèle, qui porte son nom. Les bandits partagent thug_1 à
    // thug_3 et les passants ped_male_skel : les os sont alors reliés par leur nom.
    bool charger(Archive& a, const std::string& paquet, const std::string& modele, const std::string& squelette = "", const Squelette* donne = nullptr);      // `donne` : celui d'une scène, déjà lu
    // Range les animations de ce squelette présentes dans un paquet ; vide = toutes.
    int prendre_animations(Archive& a, const std::string& paquet, const std::vector<std::string>& noms = {});
    const Animation* animation(const std::string& nom) const;
    void apprendre(const std::map<std::string, Animation>& l) { for (const auto& x : l) animations_.insert(x); }
    const std::map<std::string, Animation>& toutes() const { return animations_; }
    int niveaux() const { return int(niveaux_.size()); }
    Corps nouveau_corps(int niveau = 0, int variante = 0) const;
    int variantes() const { return variantes_; }
    // Déforme le modèle : `trame` vient d'une animation, `place` met le personnage dans la ville.
    void habiller(const float* trame, const M4& place, const Lumiere& l) { habiller(trame, place, l, *this); }
    void habiller(const float* trame, const M4& place, const Lumiere& l, Corps& c) const;

    // Porte un costume de la garde-robe ; 0 : celui du disque. Vrai si l'image a changé.
    bool vetir(int tenue);

    Squelette squelette;
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
    std::vector<std::string> textures_absentes;

private:
    struct Niveau { std::vector<Morceau> morceaux; };
    std::vector<Niveau> niveaux_;
    std::map<std::string, std::vector<std::string>> listes_;   // texture à variantes -> images
    int variantes_ = 1;
    int tenue_ = 0;
    std::pair<std::string, std::shared_ptr<const Image>> origine_;      // l'image du disque, pour y revenir
    std::vector<int> suite_;               // os du modèle -> os du squelette
    std::vector<M4> inverse_;
    std::map<std::string, Animation> animations_;
};

}  // namespace sm2
