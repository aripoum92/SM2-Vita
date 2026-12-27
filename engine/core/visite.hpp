// Visite libre de la ville : caméra et choix des quartiers à charger. Aucune dépendance à une console.
#pragma once
#include "ville.hpp"
#include <atomic>
#include <set>

namespace sm2 {

struct Commandes {
    float avance = 0, cote = 0, monte = 0;     // -1 à 1
    float tourne = 0, incline = 0;             // -1 à 1
    bool rapide = false, lieu_suivant = false;
};

struct Emprise { std::string nom; float x0, z0, x1, z1; };
struct Salle { std::string nom; Boite boite; };

// Étendue au sol de chaque quartier. Calculée une fois puis gardée dans un petit fichier.
std::vector<Emprise> lire_emprises(Ville& v, const std::string& cache);
std::vector<Salle> lire_salles(Ville& v, const std::string& cache);      // intérieurs, même principe

class Visite {
public:
    static constexpr float MARGE = 120;
    static constexpr float DETAIL = 200, HORIZON = 1000;
    float detail_a = DETAIL, visible_a = HORIZON;     // distances de chargement ; la version Vita les réduit si elle rame
    V3 oeil{-350, 260, -150};
    float cap = 1.2f, pente = -0.35f;
    V3 regard{0, 0, 0};                        // direction de la vue (nulle : indifférente) : ce qu'elle montre passe d'abord
    // Le trajet de la caméra d'une scène, connu d'avance : chaque quartier est demandé dans l'ordre où elle en aura besoin, et rendu après.
    struct Etape { std::string nom; float debut, fin; bool detail; };
    std::vector<Etape> trajet;
    float horloge = 0;                         // où en est la scène, en secondes
    void suivre(const std::vector<Emprise>& e, const std::vector<V3>& points, float pas);
    float avance(float secondes) const;        // part de ce qu'elle montrera d'ici là qui est déjà en place : 1, tout est prêt
    V3 ancre;                                  // le héros : ses alentours restent chargés pendant une scène
    std::string lieu = "MIDTOWN";

    void avancer(const Commandes& c, float secondes);
    // Quel quartier charger ensuite ? Le plus proche dont le niveau de détail manque.
    bool prochain(const std::vector<Emprise>& e, std::string& nom, bool& detail) const;
    // Les intérieurs se chargent quand un script les demande, ou si l'on s'y trouve déjà (reprise d'une partie).
    static constexpr float SEUIL = 0.5f;
    std::vector<Salle> salles;
    const std::set<std::string>* voulues = nullptr;
    bool besoin(const Salle& s, float marge) const { return (voulues && voulues->count(s.nom)) || s.boite.dedans(oeil, marge); }
    std::vector<std::string> a_retirer(const std::vector<Emprise>& e) const;
    float distance(const Emprise& e) const { return distance(e, oeil); }
    float distance(const Emprise& e, V3 de) const;
    float part_prete(const std::vector<Emprise>& e, V3 de, float rayon) const;
    bool pret(const std::vector<Emprise>& e, V3 de, float rayon) const;      // toute la ville à `rayon` autour de `de` est là
    std::map<std::string, bool> presents;      // nom -> version détaillée ?
    std::map<std::string, bool> a_refaire;     // éclairés à une autre heure : à recharger, les plus proches d'abord
private:
    int rang_ = 0;
};

// Un quartier à la fois, préparé par un second fil d'exécution. Les états passent de l'un à l'autre
// dans un ordre fixe : chaque donnée n'appartient jamais qu'à un seul des deux.
struct Atelier {
    enum Etat { LIBRE, DEMANDE, PRET, ECHEC, FIN };
    std::atomic<bool> a_court{false};      // la mémoire a manqué : ce quartier est à redemander plus tard
    std::atomic<int> etat{LIBRE};
    std::string nom;
    bool detail = false;
    Quartier q;
    // À appeler en boucle par le second fil. Rend false quand il faut s'arrêter.
    bool travailler(Ville& v);
};

}  // namespace sm2
