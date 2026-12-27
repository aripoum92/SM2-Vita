// Ciel, astres, nuages, océan, rives et circulation lointaine d'origine, et la lumière de chaque heure.
// Tout vient des paquets CITY et GAME ; si une partie manque, l'ancien ciel uni reste en place.
#pragma once
#include "ville.hpp"

namespace sm2 {

// Un maillage du décor lointain. Ses couleurs changent avec l'heure, sa géométrie jamais.
struct LotCiel {
    enum Nature : uint8_t { DOME, ETOILES, ASTRE, NUAGES, RAYONS, OCEAN, RIVE, FEUX, CIRCULATION };
    Nature nature = DOME;
    Lot lot;
    std::vector<Sommet> source;           // ce que dit le fichier, avant la lumière de l'heure
    Boite boite;
    float defile_u = 0, defile_v = 0;     // tours de texture par seconde
    bool visible = true;                  // faux : absent à cette heure
    bool suit() const { return nature <= RAYONS; }                                             // suit la caméra, derrière tout le reste
    bool additif() const { return nature == ETOILES || nature == ASTRE || nature == RAYONS || nature == FEUX; }
};

class Ciel {
public:
    // À appeler avant Ville::charger_horizon et avant de lancer le fil de chargement. Faux : rien de lisible.
    bool charger(Ville& v);
    // Heure de 0 à 24 : recalcule les couleurs des lots et la lumière. `version` change à chaque appel.
    void regler(float heure);
    float heure() const { return heure_; }
    // De combien la lumière à cette heure diffère de celle réglée (la plus changée de ses couleurs, 1 = plein jour). Sert à repeindre par petits pas
    // égaux à l'œil : souvent à l'aube et au crépuscule, presque jamais en plein midi.
    float ecart(float heure) const;
    // Couleur de l'horizon dans une direction (cap de la caméra), de 0 à 1 : c'est aussi celle de la brume.
    V3 brume(float cap) const;
    V3 vers_soleil() const { return soleil_; }

    std::vector<LotCiel> lots;
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
    Lumiere lumiere;
    unsigned version = 0;

    // Les heures proposées au joueur.
    struct Reglage { const char* nom; float heure; };
    static const std::vector<Reglage>& reglages();

    // Lecture des tables, à part pour les tests.
    struct Dome { int heures = 0, points = 0; std::vector<uint8_t> couleurs; std::vector<V3> places; };   // rouge, vert, bleu par point et par demi-heure
    static bool lire_dome(Vue entites, Dome& d);
    struct Lumieres { std::vector<V3> sens[4], couleur[4]; };                                               // 48 demi-heures
    static bool lire_lumieres(Vue fichier, Lumieres& l);
    struct Degrade { std::vector<V3> couleur[13]; };                                                        // 24 heures
    static bool lire_degrade(Vue fichier, Degrade& d);

private:
    void colorer_dome(LotCiel& l);
    Dome dome_;
    Lumieres lumieres_;
    Degrade degrade_;
    std::vector<int> point_;              // sommet du dôme affiché -> point de la table
    std::vector<std::pair<float, int>> tour_;   // points de l'horizon rangés par cap
    float heure_ = 12;
    V3 couleur_[4], lueur_[13];              // ce que `regler` a lu dans les tables
    V3 soleil_{0, 1, 0};
};

}  // namespace sm2
