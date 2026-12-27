// Le magasin d'améliorations. Ce qui est à vendre, les prix, les chapitres d'ouverture et l'effet d'un achat sur les variables
// viennent du script CITY du disque, dont on déroule les fonctions ; les noms des variables viennent de ses ressources MASTER.
// Ce que chaque achat change dans nos mouvements et notre combat est écrit ici : voir Atouts.
#pragma once
#include "base.hpp"
#include <map>

namespace sm2 {

class Monde;
struct Paquet;

// Ce que les achats changent pour le héros. Les valeurs de départ ne changent rien au réglage du portage.
struct Atouts {
    float allure = 1;                      // vitesse de balancement, rapportée au départ
    float saut_toile = 0, catapulte = 0;   // élan en plus en sautant de la toile (m/s) ; saut chargé sur la toile, 0 : pas acheté
    float frein_mur = -1;                  // sprint au mur : ce qu'il perd par seconde (m/s) ; négatif : pas de sprint au mur
    bool lancer = false;                   // lancer de toile (L tenu, puis R)
    float force = 1;                       // dégâts
    int toiles = 1;                        // ennemis ficelés d'un coup
    int coups_en_l_air = 2;                // 2, 3 ou 4
    int tricks_saut = 0, tricks_chute = 0; // tricks aériens achetés
    // Coups spéciaux, un bit chacun.
    enum Coup : uint32_t { GRAPPIN = 1, REBOND = 2, BOULET = 4, GENOU = 8, RETRO = 16, SISMIQUE = 32, LANCE = 64, ETOURDIT = 128, MARTEAU = 256, HEROS = 512, INTERCEPTION = 1024,
        SUSPENSION = 2048, PILON = 4096, MULE = 8192, SUPER_TOILE = 16384, TOURBILLON = 32768, EPAULE = 65536, TOILE_AIR = 131072, MISSILE = 262144 };
    uint32_t coups = 0;
    bool a(Coup c) const { return (coups & c) != 0; }
};

class Magasin {
public:
    // Comme le script l'écrit : pas encore débloqué, en vente, acheté, pas encore au comptoir.
    enum Etat { BLOQUE = 0, EN_VENTE = 1, ACHETE = 2, CACHE = 3 };
    enum Reponse { VENDU, TROP_CHER, PAS_EN_VENTE };
    struct Article {
        int nom = 0, details = 0;          // numéros de textes
        int comptoir = 0, rayon = 1, genre = 0;
        std::string variable, image;
        uint32_t valeur = 0, prix = 0, etat = 0;       // places dans les variables de la partie
        bool pret = true;                  // faux : son effet manque encore au portage, on ne le vend pas
    };
    struct Lieu { V3 ou; int icone = 0; bool visible = true; };

    bool preparer(Monde& m, const Paquet& city);       // faux : pas de magasin, et les scripts font comme si tout était acheté
    bool pret() const { return !articles_.empty(); }
    const std::vector<Article>& articles() const { return articles_; }
    int etat(int k) const;
    int prix(int k) const;
    bool achetable(int k) const;           // en vente, et assez de points
    std::vector<int> au_comptoir() const;  // ce que montre le comptoir ouvert
    Reponse acheter(int k);                // paie, puis laisse le script du jeu noter l'achat
    bool demande = false;                  // un script ouvre le comptoir ; l'application affiche l'écran et efface la demande

    void nouveau_chapitre(int liste);      // les articles que ce chapitre met en vente
    void reprendre();                      // partie neuve ou reprise : chapitres passés, effets, places sur la carte
    int tache(int liste) const;            // article que la liste de tâches de ce chapitre réclame, -1 sinon
    bool tache_faite(int liste) const;
    const Atouts& atouts() const { return atouts_; }
    void relire();                         // recalcule les atouts d'après les variables
    void guider();                         // le conseil et la flèche du jeu devant le magasin, pour le premier achat
    void avancer(float dt);                // signaux promis à une image suivante, voiture de secours
    std::vector<V3> places() const;        // des magasins, dans la ville

    // Variables par leur nom : « gv_grapple ». Rend faux si le nom est inconnu.
    bool variable(const std::string& nom, int& genre, uint32_t& place) const;
    float lire(const std::string& nom) const;

private:
    friend struct NativesMonde;
    int trouver(const std::string& variable) const;
    void inscrire(const Article& a);
    void noter(int k);
    uint32_t place(const std::string& nom) const;
    Monde* m_ = nullptr;
    std::map<std::string, uint32_t> noms_[2];          // 0 : communes, 1 : de la partie
    std::vector<Article> articles_;
    std::vector<Lieu> lieux_;
    struct Rappel { float reste; uint32_t entite; std::string signal; };
    std::vector<Rappel> rappels_;
    int comptoir_ = 0, rayon_ = 1;
    float frein0_ = 0, mini0_ = 0, saut0_ = 0;         // réglages de départ du script
    Atouts atouts_;
    bool guide_ = false;
    struct { uint32_t frein, mini, saut, charge, mur, toiles; } r_ = {};
};

// Table des noms d'une ressource MASTER (0x23 : variables de la partie, 0x24 : communes).
bool lire_noms_variables(Vue v, std::map<std::string, uint32_t>& noms);

}  // namespace sm2
