// La carte de toute la ville : les modèles MINIMAP_ des quartiers, bout à bout. Il faut ouvrir chaque paquet pour les lire :
// c'est fait une fois, un paquet par appel, puis gardé dans un petit fichier.
#pragma once
#include "archive.hpp"
#include "carte.hpp"

namespace sm2 {

struct PlanVille {
    std::vector<SommetCarte> sommets;          // trois par triangle, dans l'ordre de dessin
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;

    bool complet() const { return prochain_ >= noms_.size() && commence_; }
    int fait() const { return int(prochain_); }
    int total() const { return int(noms_.size()); }

    void commencer(const std::vector<std::string>& quartiers) { *this = PlanVille(); noms_ = quartiers; commence_ = true; }
    bool etape(Archive& a);                    // un quartier de plus ; faux quand il n'y en a plus
    bool ecrire(const std::string& chemin) const;
    bool lire(const std::string& chemin);      // faux si le fichier manque, est coupé ou abîmé

private:
    void ajouter(const TuileCarte& t);
    void mesurer();
    std::vector<std::string> noms_;
    size_t prochain_ = 0;
    bool commence_ = false;
};

}  // namespace sm2
