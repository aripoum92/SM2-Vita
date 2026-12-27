// AMALGA.PAK : une table de paquets, chacun contenant des ressources nommées et typées.
#pragma once
#include <mutex>
#include "base.hpp"
#include <cstdio>
#include <map>
#include <memory>

namespace sm2 {

enum TypeRessource : uint8_t {
    R_ANIMATION = 0x01, R_SQUELETTE = 0x02, R_ENTITE = 0x03, R_TEXTURE = 0x04, R_TEXTURE_MULTI = 0x05, R_LISTE = 0x06,
    R_ENTITES = 0x08, R_VOIES = 0x09, R_SCRIPT = 0x0C, R_POLICE = 0x0D, R_MODELE = 0x11, R_COLLISION = 0x12, R_MISSIONS = 0x15, R_SYSTEME = 0x1B, R_TRAJECTOIRES = 0x1C, R_TEXTES = 0x27,
};

struct Ressource {
    std::string nom;
    uint8_t type = 0;
    uint32_t debut = 0, taille = 0;
};

struct Paquet {
    std::string nom;
    Octets octets;
    std::vector<Ressource> ressources;
    const Ressource* trouver(const std::string& nom, uint8_t type) const;
    Vue vue(const Ressource& r) const { return Vue(octets).sous(r.debut, r.taille); }
};

class Archive {
public:
    ~Archive();
    bool ouvrir(const std::string& chemin);
    bool existe(const std::string& nom) const { return table_.count(nom) != 0; }
    std::vector<std::string> noms() const;
    bool charger(const std::string& nom, Paquet& p);
    // Le même paquet pour tous ceux qui le lisent en même temps, tous fils confondus ; rendu à la mémoire quand plus personne ne le tient. Nul s'il manque.
    std::shared_ptr<const Paquet> partage(const std::string& nom);
    const std::string& erreur() const { return erreur_; }

private:
    struct Entree { uint32_t debut, taille; };
    FILE* f_ = nullptr;
    std::mutex lecture_;                   // se placer puis lire : un seul fil à la fois
    std::map<std::string, Entree> table_;
    std::string erreur_, chemin_;
};

}  // namespace sm2
