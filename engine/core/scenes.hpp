// Scènes jouées par le moteur du jeu (« cutscenes\... », native 0.294) : ressources 0x14, une par plan.
// Un plan porte sa caméra et le mouvement de chaque rôle, déjà placés dans la ville, par morceaux de 5 secondes :
// on ne déplie que le morceau en cours et le suivant. Aucun affichage, aucune dépendance à une console.
#pragma once
#include "animation.hpp"
#include "archive.hpp"
#include "ville.hpp"
#include <memory>

namespace sm2 {

constexpr uint8_t R_SCENE = 0x14, R_LEVRES = 0x29;

struct PlanScene {
    struct Bout { uint32_t debut = 0, taille = 0; };          // une animation dans `octets` ; taille 0 : absente
    struct Morceau { float debut = 0, duree = 0; int images = 0; std::vector<Bout> bouts; };   // un bout par rôle
    std::string nom;                                          // en majuscules
    float duree = 0;                                          // secondes, pour enchaîner sur le plan suivant
    std::vector<std::string> squelettes;
    std::vector<std::string> roles;                           // en majuscules, comme les entités des scripts : « CAMERA », « HERO », « PETER »
    std::vector<Morceau> morceaux;
    Octets octets;

    bool lire(const std::string& nom, Vue fichier);
    int role(const std::string& n) const;
};

struct Scene {
    struct Vision {
        V3 oeil, avant{0, 0, 1}, haut{0, 1, 0};
        float champ = 0.8f;                                   // horizontal, en radians
        // Pour une caméra réglée par des angles (radians, cap 0 vers +z) ; `ratio` : largeur sur hauteur de l'image.
        void angles(float& cap, float& pente, float& roulis) const;
        float champ_vertical(float ratio) const { return 2 * std::atan(std::tan(champ / 2) / ratio); }
    };
    struct Role { std::string nom; std::shared_ptr<const Squelette> squelette; };
    // Pose d'un rôle : `place` le met dans la ville, `trame` se donne telle quelle à Personnage::habiller.
    struct Pose { int role = 0; bool present = false, tenue = false; M4 place; std::vector<float> trame; };
    struct Instant {
        int plan = -1;
        float t = 0;                                          // dans le plan
        bool fini = false;
        Vision vision;
        std::vector<Pose> poses;                              // une par rôle, dans l'ordre de `roles`
    };
    enum Vibration { DOUCE, MOYENNE, FORTE, ARRET };          // ordre des canaux de la manette dans le squelette de la caméra

    std::string nom;
    float duree = 0;
    std::vector<PlanScene> plans;
    std::vector<float> debuts;                                // instant de départ de chaque plan
    std::vector<Role> roles;                                  // tous plans confondus, sans la caméra
    std::vector<std::string> manques;                         // rôles sans squelette lisible : absents de l'image

    // Ce qu'il faut voir à l'instant t (secondes depuis le début de la scène). Déplie le morceau s'il ne l'est pas.
    bool a(float t, Instant& i);
    // À appeler à chaque image : déplie d'avance au plus `n` animations du morceau suivant. Vrai s'il en reste.
    bool preparer(float t, int n = 1);
    std::vector<std::pair<Vibration, float>> vibrations(float t0, float t1) const;       // du morceau en cours, entre deux instants
    size_t octets() const;                                    // mémoire prise, morceaux dépliés compris

private:
    friend bool lire_scene(const std::vector<const Paquet*>&, const std::vector<std::string>&, Scene&);
    struct Deplie { int plan = -1, morceau = -1; size_t faits = 0; std::vector<Animation> mouvements; };   // la caméra en premier
    std::shared_ptr<const Squelette> camera_;
    std::vector<std::vector<int>> place_;                     // par plan : rang dans `roles` de chacun de ses rôles, -1 caméra ou sans squelette
    Deplie ici_, apres_;
    bool situer(float t, int& plan, int& morceau) const;
    bool deplier(Deplie& d, size_t n) const;
};

// `plans` : noms donnés par les scripts à la native 0.174, dans l'ordre où ils se jouent (« cutscenes\sa01_peterbday_01 »).
// `paquets` : où chercher plans et squelettes, par ordre de préférence ; GAME porte le squelette de la caméra.
// Rend faux si aucun plan n'est lisible. Un plan illisible ou introuvable est sauté.
bool lire_scene(const std::vector<const Paquet*>& paquets, const std::vector<std::string>& plans, Scene& s);

// Objet rigide à pièces, chacune menée par un os : bras d'Octopus, hélicoptère, voiture, rames de métro.
// Les sommets restent dans le repère de la pièce : l'affichage n'a que des matrices à renouveler (Rendu::objet).
struct Marionnette {
    struct Piece { int os = -1; std::vector<Lot> lots; float rayon = 0; M4 place; };
    std::vector<Piece> pieces;
    // Les bras souples d'Octopus : l'entité donne l'os de départ, l'os d'arrivée, l'image, le rayon et le nombre de répétitions ;
    // le tube est tendu à chaque image le long des os qui les séparent.
    struct Tube { std::vector<int> os; std::string texture; float rayon = 0, tours = 1, decalage = 0; };
    std::vector<Tube> tubes;
    void tendre(const std::vector<M4>& os, const M4& place, std::vector<Lot>& lots) const;       // sommets dans la ville
    std::vector<Lot> fils;                                    // ceux de la scène en cours
    unsigned version = 0;
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
    std::shared_ptr<const Squelette> squelette;
    int sans_os = 0;                                          // pièces dont l'os n'a pas été trouvé : elles suivent l'objet entier

    bool charger(const std::vector<const Paquet*>& paquets, const std::string& modele, std::shared_ptr<const Squelette> s, const Lumiere& l);
    void placer(const float* trame, const M4& place);
private:
    std::vector<M4> pose_;
    V3 clarte_{1, 1, 1};
};

}  // namespace sm2
