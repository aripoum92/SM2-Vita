// Mini-carte : les modèles MINIMAP_<quartier>, mis à plat (x, z) en un petit maillage par quartier.
// Aucun affichage ici : la classe charge, garde et découpe en rond.
#pragma once
#include "modele.hpp"
#include <map>
#include <memory>

namespace sm2 {

struct SommetCarte {
    float x, z;          // coordonnées de la ville
    uint8_t c[4];        // couleur à l'écran, 255 = pleine intensité
};

struct TuileCarte {
    std::string quartier;
    float x0 = 0, z0 = 0, x1 = 0, z1 = 0;
    std::vector<SommetCarte> sommets;
    std::vector<uint16_t> indices;     // triangles dans l'ordre de dessin, du plus bas au plus haut
};

// Met à plat un modèle MINIMAP_ ; à faire dans le fil de chargement, avec le reste du quartier.
bool fabriquer_tuile(const std::string& quartier, const Modele& m, TuileCarte& t);

class Carte {
public:
    static constexpr int COTES = 24;

    // Les tuiles arrivent avec les quartiers et restent : la ville entière tient en 550 Ko.
    void poser(const std::shared_ptr<const TuileCarte>& t) { if (t && !tuiles_.count(t->quartier)) tuiles_[t->quartier] = t; }
    bool ajouter(const std::string& quartier, const Modele& m);

    int nombre() const { return int(tuiles_.size()); }
    size_t octets() const;

    // Couleur du jeu (128 = pleine intensité) vers couleur affichée.
    static void teindre(const uint8_t jeu[4], uint8_t ecran[4]);
    // Triangles (trois sommets chacun) compris dans le polygone régulier à COTES côtés inscrit dans le cercle
    // de centre (x, z) ; `angle` oriente son premier sommet. Les triangles sont ajoutés à `sortie`.
    void decouper(float x, float z, float rayon, float angle, std::vector<SommetCarte>& sortie) const;

private:
    std::map<std::string, std::shared_ptr<const TuileCarte>> tuiles_;
};

}  // namespace sm2
