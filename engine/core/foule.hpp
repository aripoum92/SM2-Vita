// Passants et voitures autour du joueur. Aucun affichage ici : la classe rend une liste d'objets à dessiner,
// chacun avec ses sommets, ses images, sa matrice et sa boîte.
// Trajets : le réseau de voies du jeu (voies.hpp). Règles de conduite et de marche : les nôtres.
#pragma once
#include "joueur.hpp"
#include <atomic>
#include <functional>

namespace sm2 {

using Images = std::vector<std::pair<std::string, std::shared_ptr<const Image>>>;

struct Objet {
    std::string nom;                       // emplacement stable : « PASSANT3 », « VOITURE2 »
    const std::vector<Lot>* lots = nullptr;   // nul : rien à montrer
    const Images* images = nullptr;
    M4 place;                              // du repère de l'objet à la ville
    Boite boite;                           // dans la ville
    unsigned modele = 0;                   // change quand l'emplacement reçoit un autre individu
    unsigned version = 0;                  // change quand les sommets sont à renvoyer
};

struct Ombre { V3 centre; float rayon; uint8_t noir; V3 allonge; };   // tache ronde, étirée si `allonge` n'est pas nul

class Foule {
public:
    int passants = 14, voitures = 10;      // nombres voulus ; au plus PASSANTS_MAX et VOITURES_MAX
    float pres = 60, loin = 110, oubli = 130;   // apparition entre pres et loin, disparition après oubli
    Lumiere lumiere;
    static constexpr int PASSANTS_MAX = 40, VOITURES_MAX = 30;

    Foule();
    // Tout charger d'un coup, ou une étape (un modèle) à la fois depuis le fil de chargement : rend faux quand c'est fini.
    void preparer(Archive& a) { while (etape(a)) {} }
    bool etape(Archive& a);
    // Une image. `oeil` et `cap` : la caméra, pour que rien n'apparaisse sous les yeux du joueur.
    // Remplit aussi terrain.mobiles : les voitures proches, sur lesquelles on peut se poser.
    void avancer(V3 joueur, V3 oeil, float cap, Terrain& terrain, float dt);
    std::function<bool(const Boite&)> cachee;             // facultatif : vrai pour ce qu'un immeuble cache
    void effrayer(V3 centre, float rayon, const Terrain& t);   // les passants proches s'enfuient
    void vider();
    // Pour les véhicules des scripts (vehicules.hpp).
    std::vector<Bloc> obstacles;           // les voitures freinent derrière
    // Les sièges des salles et les bancs : à portée du joueur, une partie est occupée. À appeler quand `avancer` ne tourne pas.
    void sieges(const std::string& quartier, const std::vector<Quartier::Siege>& l);
    void degager(V3 centre, float rayon, bool passants_aussi = false);   // plus personne ici
    const Images* images_voitures() const { return voitures_pretes_.load(std::memory_order_acquire) ? &images_autos_ : nullptr; }

    const std::vector<Objet>& objets() const { return objets_; }
    const std::vector<Ombre>& ombres() const { return ombres_; }

    // Pour les contrôles et les textes.
    struct Etat { int passants = 0, voitures = 0, en_fuite = 0, animes = 0; } etat;
    struct Individu { V3 pieds, avant; float vitesse; bool en_fuite, arrete; };
    std::vector<Individu> liste_passants() const, liste_voitures() const;
    size_t octets() const;                 // mémoire tenue par les individus

private:
    struct Allure { const Animation* a = nullptr; float vitesse = 0; };
    struct ModelePassant {
        Personnage p;
        bool femme = false;
        std::vector<Allure> marches, courses, attentes, saluts, assis;
        std::vector<std::vector<std::string>> habits;   // par lot : textures possibles
    };
    struct ModeleVoiture {
        std::vector<Lot> lots;             // carrosserie, puis vitres, feux et plaques ; repère : sol, milieu des essieux
        std::vector<std::vector<V3>> normales;
        std::vector<std::vector<uint8_t>> teinte;   // par sommet : prend la couleur de la voiture ?
        std::vector<Lot> essieu;
        float avant = 0, arriere = 0, rayon = 0.4f; // essieux et roues
        float demi_largeur = 0, z0 = 0, z1 = 0, capot = 0, toit = 0, cabine0 = 0, cabine1 = 0;
        bool taxi = false;
        int poids = 1;                     // fréquence
    };
    enum Conduite : uint8_t { MARCHE, PAUSE, SALUT, FUITE, ASSIS };
    struct Passant {
        bool actif = false;
        int modele = 0;
        Corps corps;
        std::vector<float> trame, depart;
        const Animation* anim = nullptr;
        float temps = 0, cadence = 1, fondu = 0;
        float allure = 1;                  // vitesse de marche, en m/s
        Allure marche, course;
        Conduite conduite = MARCHE;
        float reste = 0, patience = 0, sourd = 0, curieux = 0;
        std::shared_ptr<const Voies> reseau;
        int voie = 0, sens = 1, troncon = 0;
        float s = 0, cote = 0;             // le long de la voie ; écart vers la droite de son axe
        int couloir = 0;
        uint8_t libre = 0, devant = 0;     // couloirs praticables ici et au tronçon suivant
        std::vector<V3> coin;              // passage d'un trottoir à l'autre, au coin d'un immeuble
        float s_coin = 0;
        std::shared_ptr<const Voies> reseau_suivant;
        int voie_suivante = 0, sens_suivant = 1, couloir_suivant = 0;
        V3 pos, avant{0, 0, 1};
        float vitesse = 0;
        int attente_pose = 0;
        unsigned modele_vu = 0, version = 0;
    };
    struct Voiture {
        bool actif = false;
        int modele = 0;
        std::vector<Lot> lots, essieu;
        float couleur[3] = {1, 1, 1};
        std::shared_ptr<const Voies> reseau;
        int voie = 0;
        struct Point { V3 p; float s, limite; };
        std::vector<Point> route;          // voie en cours, puis carrefour et voie suivante
        float s = 0, v = 0, croisiere = 9;
        float arret = 0, arret_suivant = -1;   // lignes d'arrêt
        int carrefour = 0, cote = 0;
        std::shared_ptr<const Voies> reseau_suivant;
        int voie_suivante = 0;
        V3 av, ar, dir{0, 0, 1};           // essieux avant et arrière, au sol
        V3 dir_peinte;
        float roue = 0, bloque = 0, passe = 0, essai = 0;
        unsigned modele_vu = 0, version = 0;
    };

    // Chargement
    bool charger_voitures(Archive& a);
    bool charger_passant(Archive& a, int rang);
    struct Place { std::string quartier; V3 p, avant; bool occupee = false; int par = -1; };
    std::vector<Place> places_;
    void asseoir(const Terrain& t);
    void habiller(Passant& p, int modele);
    int etape_ = 0;
    std::atomic<int> passants_prets_{0};
    std::atomic<bool> voitures_pretes_{false};
    std::vector<ModelePassant> modeles_;
    std::vector<ModeleVoiture> autos_;
    Images images_autos_;

    // Vie
    float tirer() { graine_ ^= graine_ << 13; graine_ ^= graine_ >> 17; graine_ ^= graine_ << 5; return float(graine_ >> 8) * (1 / 16777216.f); }
    int tirer(int n) { return n > 0 ? std::min(n - 1, int(tirer() * float(n))) : 0; }
    bool voit(V3 p) const;
    bool endroit_permis(V3 p, bool& visible) const;
    bool choisir_voie(const Terrain& t, bool trottoir, std::shared_ptr<const Voies>& r, int& voie, float& s);
    static V3 point(const Voie& w, float s, V3& dir);
    uint8_t couloirs(const Terrain& t, const Voie& w, float s0, float s1) const;
    bool passage(const Terrain& t, V3 a, V3 b) const;
    void naitre(Passant& p, const Terrain& t);
    void naitre(Voiture& v, const Terrain& t);
    void avancer(Passant& p, int rang, const Terrain& t, float dt);
    void avancer(Voiture& v, int rang, const Terrain& t, float dt);
    void tourner_au_coin(Passant& p, const Terrain& t);
    void entrer(Passant& p, const Terrain& t);
    void regarder_devant(Passant& p, const Terrain& t) const;
    void jouer(Passant& p, const Animation* a, float cadence);
    void poser(Passant& p, int rang, float dt);
    void prolonger(Voiture& v, const Terrain& t);
    void ajouter_a_la_route(Voiture& v, const std::vector<V3>& pts, float limite, const Terrain& t);
    static V3 sur_route(const Voiture& v, float s, V3* dir = nullptr, float* limite = nullptr);
    bool feu_vert(const Voiture& v, const Terrain& t, float marge) const;
    void peindre(Voiture& v);
    void publier(Terrain& t);

    std::vector<Passant> gens_;
    std::vector<Voiture> autos_vivantes_;
    std::vector<Objet> objets_;
    std::vector<Ombre> ombres_;
    V3 joueur_, oeil_, regard_{0, 0, 1};
    float chute_ = 0, horloge_ = 0, peuplement_ = 0;
    bool premier_ = true;
    unsigned image_ = 0, numero_ = 0;
    uint32_t graine_ = 2463534242u;
};

}  // namespace sm2
