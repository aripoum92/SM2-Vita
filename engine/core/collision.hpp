// Collisions avec les triangles réellement affichés. Chaque quartier apporte son maillage solide,
// rangé dans une grille au sol ; il est préparé par le fil de chargement avec le reste du quartier.
#pragma once
#include "base.hpp"
#include <map>
#include <memory>

namespace sm2 {

class Solide {
public:
    void ajouter(V3 a, V3 b, V3 c);        // triangle ; les dégénérés sont écartés
    void ranger();                         // à appeler une fois tous les triangles ajoutés
    size_t triangles() const { return t_.size() / 9; }
    size_t octets() const { return t_.capacity() * 2 + debut_.capacity() * 4 + liste_.capacity() * 4; }
    const std::vector<V3>& avant_rangement() const { return brut_; }   // trois points par triangle
    Boite boite;

private:
    friend class Collision;
    static constexpr float CASE = 6;       // mètres
    V3 lire(size_t i) const { return {boite.min.x + float(t_[i]) * pas_, boite.min.y + float(t_[i + 1]) * pas_, boite.min.z + float(t_[i + 2]) * pas_}; }
    std::vector<V3> brut_;                 // avant rangement
    std::vector<uint16_t> t_;              // 9 coordonnées par triangle, au pas de la boîte
    float pas_ = 0;
    int nx_ = 0, nz_ = 0;
    std::vector<uint32_t> debut_, liste_;  // cases -> triangles
};

struct Impact {
    float distance = 0;
    V3 point, normale;                     // normale tournée vers l'origine du rayon
};

class Collision {
public:
    void poser(const std::string& quartier, std::shared_ptr<const Solide> s);
    void retirer(const std::string& quartier) { quartiers_.erase(quartier); }
    bool rayon(V3 origine, V3 direction, float longueur, Impact& i) const;
    // Repousse une boule hors des murs ; rend le nombre de contacts et la normale du plus profond.
    int repousser(V3& centre, float rayon, V3& normale) const;
    size_t octets() const;
    size_t nombre() const { return quartiers_.size(); }

private:
    std::map<std::string, std::shared_ptr<const Solide>> quartiers_;
};

}  // namespace sm2
