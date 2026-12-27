// Les effets du disque : brume, fumée, flammes, étincelles, éclats, halos. Un système (ressource 0x1B, « PS_... ») réunit des émetteurs ;
// chacun tire ses grains le long de trajectoires enregistrées (ressource 0x1C, « PT_... »). Rien n'est simulé : l'état d'un effet se
// recalcule à chaque image d'après son âge. Aucun affichage ici.
#pragma once
#include "ville.hpp"
#include <map>
#include <memory>

namespace sm2 {

struct Trajectoires {
    struct Trajet { uint16_t vie = 0; uint32_t debut = 0, cles = 0; };       // vie en soixantièmes ; une clé toutes les trois
    std::vector<Trajet> trajets;
    std::vector<uint32_t> cles;                    // 11, 10 et 11 bits, entre `bas` et `haut`
    V3 bas, haut;                                  // mètres
    bool lire(Vue v);
    V3 place(const Trajet& t, float u) const;      // u de 0 à 1
};

struct Emetteur {
    std::string texture, trajectoires;             // en majuscules
    uint8_t teintes[16][4] = {}, vie[16][4] = {};  // tirée au sort à la naissance ; puis au fil de la vie (128 : pleine)
    float ampleur[16][2] = {};                     // largeur et hauteur au fil de la vie
    float taille[2] = {1, 1}, large[2] = {1, 1}, haute[2] = {1, 1};                 // bornes du tirage, mètres puis proportions
    float tour[2] = {0, 0}, rotation[2] = {0, 0};  // degrés, degrés par seconde
    float balance[2] = {0, 0}, rythme[2] = {0, 0};                                  // va-et-vient d'une flamme
    float force = 1, vitesse = 1, attente = 0, pendant = 0;                         // `pendant` : durée de l'émission, 0 sans fin
    float debit = 1, avance = 0;                   // grains par seconde ; `avance` : vers la caméra
    float ancre[2] = {0.5f, 0.5f};
    int nombre = 1;                                // vivants à la fois, au plus
    bool additif = true, a_plat = false, dans_le_plan = false;
};

struct Systeme {
    std::string nom;
    std::vector<Emetteur> emetteurs;
    std::map<std::string, std::shared_ptr<const Trajectoires>> trajectoires;
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
    bool lire(Vue v);                              // sans ses trajectoires ni ses images
    bool sans_fin() const { for (const Emetteur& e : emetteurs) if (e.pendant <= 0) return true; return false; }
    float duree() const;                           // d'un effet qui finit
    // Cherche tout ce qu'il lui faut dans ces paquets, dans l'ordre.
    static std::shared_ptr<const Systeme> charger(Archive& a, const std::string& nom, const std::vector<std::string>& paquets);
};

class Particules {
public:
    struct Planche { std::string texture; bool additif = true; Lot lot; const Systeme* systeme = nullptr; };
    static constexpr int GRAINS = 700, PAR_EMETTEUR = 160;       // par image, puis par émetteur : la console n'a pas la puce de la PS2

    void avancer(float dt) { temps_ += dt; }
    // Un effet attaché à une chose : à redire à chaque image, il s'éteint quand on cesse.
    void montrer(uint64_t cle, const std::shared_ptr<const Systeme>& s, const M4& place, float force = 1, const float* teinte = nullptr, const float* coupe = nullptr);
    // Un effet qui vit seul. `pendant` : pour ceux qui n'ont pas de fin ; `age` : déjà commencé, ou négatif s'il attend.
    void lancer(const std::shared_ptr<const Systeme>& s, const M4& place, float pendant = 0, float age = 0);
    void oublier() { attaches_.clear(); libres_.clear(); }
    // Les carrés de cette image, tournés vers la caméra, du plus loin au plus près pour ceux qui se mélangent : combien de planches.
    size_t dessiner(V3 oeil, V3 avant, V3 droite, V3 haut);
    const Planche& planche(size_t k) const { return planches_[k]; }
    size_t vivants() const { return attaches_.size() + libres_.size(); }
    int grains = 0;                                // de la dernière image
    float couverture = 0;                          // écrans entiers qu'ils recouvrent : au-delà d'ECRANS, on en montre moins, plus denses
    static constexpr float ECRANS = 5;

private:
    struct Instance { std::shared_ptr<const Systeme> s; M4 place; float debut = 0, pendant = 0, force = 1, teinte[3] = {1, 1, 1}, coupe[2] = {1e9f, 1e9f}; uint32_t graine = 1; int vue = 0; };
    void poser(const Instance& i, V3 oeil, V3 avant, V3 droite, V3 haut);
    std::map<uint64_t, Instance> attaches_;
    std::vector<Instance> libres_;
    std::vector<Planche> planches_;                // réemployées : `n_` servent cette image
    size_t n_ = 0;
    int saut_ = 1;
    float temps_ = 0;
    int image_ = 0;
    uint32_t suivante_ = 1;
};

}  // namespace sm2
