// Joue une scène : la charge sur le second fil avec ses acteurs, puis donne à chaque image la caméra et les poses.
#pragma once
#include "personnage.hpp"
#include "scenes.hpp"
#include <atomic>

namespace sm2 {

class Projection {
public:
    struct Demande {
        std::string nom;                                      // « ac67_spideysgirl »
        std::vector<std::string> plans;                       // dans l'ordre
        std::map<std::string, std::string> qui;               // rôle -> modèle, d'après les entités du script
        std::string paquet;                                   // de la mission
        Lumiere lumiere;
    };
    // Où chaque rôle se tenait la dernière fois qu'on l'a vu : dans le jeu, la scène déplace le personnage lui-même.
    struct Place { std::string nom; V3 pieds, avant; };
    std::vector<Place> places() const { std::vector<Place> l; for (const auto& x : places_) l.push_back(x.second); return l; }
    struct Acteur { std::unique_ptr<Personnage> corps; std::unique_ptr<Marionnette> objet; bool present = false; };
    enum { LIBRE, DEMANDE, PRETE, ECHEC };

    std::atomic<int> tenue{0};                               // costume du héros dans les scènes
    // --- fil du jeu
    int etat() const { return etat_.load(std::memory_order_acquire); }
    void demander(Demande d) { if (etat() != LIBRE) return; demande_ = std::move(d); etat_.store(DEMANDE, std::memory_order_release); }
    const std::vector<V3>& trajet() const { return trajet_; }        // la caméra, chaque PAS_TRAJET
    static constexpr float PAS_TRAJET = 0.5f;
    V3 depart() const { return depart_; }                     // où est la caméra au début : de quoi charger la ville autour
    bool avancer(float dt, const Lumiere& l);                 // faux quand c'est fini
    const std::vector<Scene::Role>& roles() const { return scene_.roles; }
    void oublier() { etat_.store(ECHEC, std::memory_order_release); arreter(); places_.clear(); }      // fil de chargement arrêté : quoi qu'il en soit
    void arreter();                                           // rend tout ; à appeler aussi après un échec
    const Scene::Vision& vision() const { return ici_.vision; }
    std::vector<Acteur>& troupe() { return troupe_; }
    float temps() const { return t_; }
    float duree() const { return scene_.duree; }
    const std::string& nom() const { return demande_.nom; }
    int montres() const { return montres_; }
    // --- fil de chargement
    bool etape(Archive& a);

private:
    std::map<int, Place> places_;
    std::atomic<int> etat_{LIBRE};
    Demande demande_;
    Scene scene_;
    Scene::Instant ici_;
    std::vector<Acteur> troupe_;
    V3 depart_;
    std::vector<V3> trajet_;
    float t_ = 0;
    int montres_ = 0;
};

}  // namespace sm2
