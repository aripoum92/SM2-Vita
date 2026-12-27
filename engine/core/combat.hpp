// Combat de rue : un groupe d'adversaires, les coups, l'esquive et la toile du joueur, la santé, les rencontres.
// Du disque viennent les animations, l'instant où chaque coup touche (reperes.hpp), la vie de chacun, les dégâts de chaque geste
// (fiche.hpp) et, par les scripts, la cadence d'un groupe et le nombre de ceux qui attaquent ensemble. Les distances, l'esquive et la
// toile sont à nous. Aucun affichage ici.
#pragma once
#include "armes.hpp"
#include "fiche.hpp"
#include "voix.hpp"
#include "joueur.hpp"
#include <functional>

namespace sm2 {

struct Adversaire {
    enum Etat { GUETTE, APPROCHE, FRAPPE, TOUCHE, PROJETE, A_TERRE, SE_RELEVE, HORS_COMBAT, ENGLUE, VISE };
    Etat etat = GUETTE, etat_dit = GUETTE;       // le second : le dernier commenté de vive voix
    int corps = -1;                        // rang dans la réserve de modèles, -1 sans modèle
    int genre = 0;                         // rang de la fiche d'animations
    V3 pieds, vitesse, avant{0, 0, 1};
    V3 sur;                                // dernier sol sûr
    float sante = 100, depuis = 0, duree = 0;       // sante : en centièmes de `vie`
    float vie = 100;                       // points de vie, d'après sa fiche ou son script
    bool vie_lue = false;
    std::string groupe;                    // sa tactique, quand un script lui en donne une
    float attente = 1;                     // avant de demander à frapper
    float place = 0;                       // angle tenu autour du joueur
    int coup = 0, cote = 0;
    bool elu = false;                      // a le droit de frapper : deux au plus
    bool porte = false;                    // le coup en cours a déjà touché ou manqué
    bool ligote = false;                   // englué de la tête aux pieds
    bool entre = true;                     // vient de changer d'état : animation à lancer
    bool visible = false;                  // posé pour cette image
    float leve = 0;                        // corrige une pose qui passe sous le sol
    Animateur anim;
    M4 repere;                             // du personnage à la ville
    uint32_t id = 0;                       // l'entité du script qui l'a créé ; 0 : rencontre à nous
    int camp = 0;                          // 1 ou 2 dans une guerre des gangs
    bool rival = false;                    // se bat contre l'autre camp et laisse le joueur tranquille
    // Tenu par un script : il ne se bat pas, joue le geste demandé, va où on lui dit ; `fuit` : il s'éloigne du joueur.
    bool passif = false, fuit = false;
    bool erre = false;                     // il court en tous sens sans s'éloigner de plus de `laisse` mètres du piquet
    V3 piquet;
    float laisse = 30, dehors = 0;         // dehors : depuis quand il est loin de son piquet
    bool mene = false;                     // personnage à part : boss.cpp le déplace, le montre et compte ses coups
    float recu = 0;                        // dégâts reçus depuis la dernière image
    V3 recu_sens;
    bool recu_fort = false, recu_toile = false;
    bool prenable = false;                 // mené, mais la toile le retient et le lance comme les autres
    bool gele = false, cache = false;      // suspendu, ou même invisible : ni coup reçu, ni coup donné
    std::string geste;
    bool boucle = false, fini = false;     // `fini` : le geste est arrivé au bout
    bool va = false, court = false;
    V3 but;
    bool cale = false;                     // geste à deux : `pieds` et `avant` sont ceux du partenaire, l'animation porte l'écart
    bool debout() const { return etat != PROJETE && etat != A_TERRE && etat != HORS_COMBAT; }
    // Ce qu'il a en main, tenu à jour par le monde : genre de FicheArme::Feu, ou de quoi frapper plus loin.
    int feu = 0;
    bool baton = false, desarme = false;   // `desarme` : la toile vient de lui arracher
    bool gauche = false, droite = false;   // les mains qui tiennent une arme à feu
    V3 bouche;                             // le bout du canon, dans la ville
    bool bouche_connue = false;
    float biais = 0;                       // de son regard à son canon
    bool en_face = false;                  // un policier armé lui tient tête, à `face`, et le joueur est loin
    V3 face;
    bool menace() const { return (etat == FRAPPE || etat == VISE) && !porte; }
};

// Comment un groupe se bat : réglé par les scripts (0.181), sous un nom ou dans l'un des neuf profils communs.
struct Tactique {
    float ensemble = 2;                    // combien au plus viennent au contact (ENGAGE_MAX)
    float lourd_chance = 0.4f, lourd_delai = 2, lourd_ecart = 1;            // le coup qui renverse
    float moyen_chance = 0.5f, moyen_delai = 4, moyen_ecart = 1;            // tirs à moyenne et à longue portée
    float loin_chance = 0.5f, loin_delai = 3, loin_ecart = 1;
    bool regler(const std::string& nom, float v);
};

class Combat {
public:
    static constexpr float SANTE = 100, VIE_HEROS = 200;               // la jauge en centièmes ; les points de vie du héros, d'après sa fiche
    static constexpr int RESERVE = 6, FOULE = 8, MONTRES = 24;            // FOULE : le plus que les scripts en mettent debout ensemble
    static constexpr float LOIN = 100, PAUSE = 60;    // distance d'une nouvelle rencontre, repos après une victoire

    struct Coup { std::string nom; float porte, duree, portee, degats; bool projette; float lance = 0; bool air = false; };
    struct Fil { V3 a, b; float reste; };             // toile tirée, à dessiner
    struct Etoile { V3 p; float age, taille; bool vif; bool vue = false, relayee = false; };        // l'éclat d'un coup porté ; `vif` : la grande étoile ; `relayee` : l'effet du disque la remplace
    static constexpr float ETOILE = 0.22f, BALLE = 0.07f, MISE_EN_JOUE = 0.95f;

    // Modèles, animations et repères de coup. Sans cet appel la logique marche avec des durées de secours.
    bool preparer(Archive& a, Personnage& heros);
    // À appeler avant Joueur::avancer : lit les boutons, donne ses gestes au joueur, fait vivre le groupe.
    void avancer(Joueur& j, const Manette& m, const Terrain& t, float cap_camera, float dt);
    // Pose les modèles visibles. Au-delà de 18 m, une image sur deux ; au-delà de 35 m, une sur trois.
    void habiller(V3 oeil, V3 regard, const Lumiere& l, float dt);
    std::function<bool(const Boite&)> cachee;         // facultatif : vrai pour ce qu'un immeuble cache
    int placer_groupe(V3 centre, int nombre, const Terrain& t);   // rend le nombre placé
    void oublier();                                   // changement de lieu
    // Pour les scripts, qui créent et retirent leurs adversaires un par un. `scripte` : le groupe leur appartient.
    bool engager(uint32_t id, const std::string& modele, V3 ou, const Terrain& t);
    void retirer(uint32_t id);
    Adversaire& mener(uint32_t id);        // la place d'un personnage à part dans le groupe, créée au besoin
    void blesser(Adversaire& a, float degats, V3 sens, bool projette) { toucher(a, degats, sens, projette); }      // par un allié
    struct Choc { float degats; V3 sens; bool projette; };              // en points de vie du héros
    std::vector<Choc> chocs;               // coups portés au joueur par les personnages à part
    void tenue(const std::string& modele, std::shared_ptr<const Personnage> p);       // un voyou à son propre modèle, sur un de nos squelettes
    // Ceux que leur script tient immobiles et ceux qui sont à terre ne comptent pas, dans la limite de ce qu'on montre.
    void faire_place();                    // les plus anciens battus s'effacent quand le groupe est près d'être plein
    bool complet() const { size_t n = 0; for (const Adversaire& a : groupe) n += !a.mene && !a.gele && a.etat != Adversaire::HORS_COMBAT; return n >= size_t(FOULE) || groupe.size() >= size_t(MONTRES) - 4; }
    Adversaire* trouver(uint32_t id);
    bool scripte = false;
    V3 os(const Adversaire& a, const std::string& nom) const;     // dans la ville ; la poitrine si l'os manque
    std::vector<const Personnage*> modeles() const { std::vector<const Personnage*> l; for (const auto& m : modeles_) l.push_back(m.get()); return l; }
    void apprendre(const std::map<std::string, std::map<std::string, Animation>>& par_squelette);

    std::vector<Adversaire> groupe;
    std::vector<Fil> fils;
    std::vector<Etoile> etoiles;
    std::vector<Fil> balles;                          // le trait d'un tir
    std::map<std::string, FicheArme> armes;           // celles des voyous de la rue
    std::map<std::string, FicheVoix> voix;          // leurs répliques, par modèle
    std::map<std::string, float> vies;                // et leurs points de vie
    // Le tir de chaque genre d'arme (FicheArme::Feu), d'après la fiche de l'arme quand on l'a : MP5, pistolet, fusil des toits.
    FicheTir tirs_de[4] = {{}, {15, 7, 0.75f, 0.0436f}, {10, 20, 0.075f, 0.0873f}, {67, 1, 4, 0}};
    std::map<std::string, Tactique> tactiques;
    std::string tactique = "GLOBAL_SYSTEM_DEFAULT_0";                   // celle de qui n'en a pas
    const Tactique& tactique_de(const Adversaire& a) const;
    int tirs = 0;                                     // coups de feu partis, et le dernier d'entre eux
    V3 ou_tir;
    bool rafale = false;
    V3 main_tire{0, -9999, 0};                                     // la main droite du héros dans la ville : la toile en part
    float sante = SANTE;
    int coups_lances = 0;                             // coups du joueur arrivés au bout, touchés ou non
    int victoires = 0, defaites = 0, coups_portes = 0, coups_recus = 0, esquives = 0;
    // Jauge de héros : des points, trois paliers posés par le script CITY (2000, 6000, 14000). Ce que rapporte un coup et ce que coûtent
    // les réflexes : à nous (hypothèse). Pendant les réflexes, tout ralentit autour du héros.
    static constexpr float HEROS_PLEIN = 14000;
    float heros = 0;
    bool reflexes = false;
    float lenteur() const { return lenteur_; }        // du reste du monde
    float rythme_heros() const { return 1 - (1 - lenteur_) * 0.3f; }
    void louer(float points) { heros = std::max(0.f, std::min(HEROS_PLEIN, heros + points)); }
    float fete = 0;                                   // secondes d'affichage du message de victoire
    float attend = 3;                                 // avant la prochaine rencontre
    // Emplacements d'origine des délits, tenus à jour par le monde. Vide : une rue au hasard.
    enum Sorte { GANGS, BAGARRE, COMMERCE, ARRACHE, NB_SORTES, CAMBRIOLAGE = NB_SORTES };   // le dernier : par les scripts seulement
    struct Lieu { V3 ou; int sorte; };
    std::vector<Lieu> lieux;
    int sorte = -1;                                   // de la rencontre en cours ; -1 : au hasard
    bool rencontres = true;                           // faux : pas de groupe automatique
    int restants() const;
    int frappeurs() const;
    V3 centre() const;                                // milieu du groupe
    int coups_partis = 0;                             // coups commencés, et le dernier d'entre eux
    uint32_t vise() const { return cible_ >= 0 && size_t(cible_) < groupe.size() ? groupe[size_t(cible_)].id : 0; }      // celui que le dernier coup visait
    const std::string& dernier_coup() const { return coups_[size_t(coup_)].nom; }
    bool a_terre() const { return geste_ == CHUTE; }
    bool intouchable() const { return protege_ > 0; }

    const Personnage* personnage(const Adversaire& a) const { return a.corps < 0 ? nullptr : reserve_[size_t(a.corps)].p; }
    const Corps* corps(const Adversaire& a) const { return a.corps < 0 ? nullptr : &reserve_[size_t(a.corps)].c; }

private:
    enum Genre { RIEN, COUP, COUP_AIR, ESQUIVE, TOILE, ENCAISSE, CHUTE };
    struct Fiche {                         // animations d'une famille d'adversaires, avec leurs mesures
        std::string garde, marche, course, gauche, droite, devant, derriere, touche[3], chute, releve, aveugle, ligote, arrache, desarme, vise;
        std::vector<Coup> coups;           // à mains nues, puis ceux qui renversent, puis ceux avec un tuyau ou un pied-de-biche
        int lourds = 3, armes = 3;         // rangs du premier de ces deux genres
        float v_marche = 1.2f, v_course = 4, v_pas = 1, d_touche[3] = {0.55f, 0.55f, 0.55f}, d_chute = 1, d_releve = 0.8f, d_arrache = 1.1f;
    };
    struct Reserve { const Personnage* p = nullptr; Corps c; int genre = 0; std::shared_ptr<const Personnage> tenue; };

    void commander(Joueur& j, const Manette& m, const Terrain& t, float cap);
    bool elance_ = false;                  // il court avec L : le premier coup soulève l'adversaire
    void frapper(Joueur& j, V3 voulu, float force);
    void porter(Joueur& j);                // le coup du joueur touche
    void coller(Joueur& j, const Terrain& t);
    void toucher(Adversaire& a, float degats, V3 sens, bool projette);
    void encaisser(Joueur& j, float degats, V3 sens);
    int viser(const Joueur& j, V3 sens, float portee, float ouverture, bool vol, float hauteur = 4) const;
    // Coups achetés au magasin : coups.cpp.
    bool special(Joueur& j, const Manette& m, bool frappe, bool rond, bool esquive, V3 voulu, float force);
    void lancer_special(Joueur& j, int k, V3 sens);
    void porter_special(Joueur& j);
    void suivre_special(Joueur& j, float dt);
    void ficeler_voisins(size_t k, V3 main);
    static void ajouter_speciaux(std::vector<Coup>& l);
    void regler_speciaux();
    int choisir_coup(const Adversaire& a);
    float lourd_attente_ = 2;              // avant que le groupe n'ait droit à un coup qui renverse
    static void prendre_degats(Coup& c, const FicheCombat& f);
    enum Suite { RIPOSTE = 0, DE_COTE = 3, HEROIQUE = 6, HEROIQUE_AIR = 9, PIED_AIR = 13, NB_SUITE };   // rangs, après les coups achetés
    int suite(int k) const { return int(coups_.size()) - NB_SUITE + k; }
    int esquive_reussie_ = -1;             // le côté de l'esquive qui vient d'éviter un coup : 0 derrière, 1 gauche, 2 droite
    int esquive_cote_ = 0;
public:
    void tirer_de(V3 bouche, V3 cible, const Terrain& t);          // un policier, sans danger pour le joueur
private:
    void viser_et_tirer(Adversaire& a, Joueur& j, const Terrain& t, V3 u, float d, float dt);
    void vivre(Adversaire& a, Joueur& j, const Terrain& t, float dt);
    bool marcher(Adversaire& a, V3 v, const Terrain& t, float dt);
    void decaler(Adversaire& a);           // fin d'un geste à deux : il reprend sa vraie place
    void obeir(Adversaire& a, const Joueur& j, const Terrain& t, float dt);
    void voler(Adversaire& a, const Terrain& t, float dt);
    void passer(Adversaire& a, Adversaire::Etat e, float duree);
    void animer(Adversaire& a);
    void rencontrer(const Joueur& j, const Terrain& t, float dt);
    void repartir(Joueur& j);
    float hasard(float a, float b);
    const Fiche& fiche(const Adversaire& a) const { return fiches_[size_t(a.genre)]; }
    static std::vector<Fiche> fiches_de_base();
    static std::vector<Coup> coups_de_base();
    Atouts atouts_;
    std::string touches_;                             // derniers boutons : « CCT »
    int attendu_ = -1, prise_ = -1;                   // coup spécial en attente ; adversaire au bout du grappin
    float t_touche_ = 9, t_prise_ = 0, t_air_ = 9;
    bool saut_avant_ = false, rebond_ = false, pilon_ = false;
    V3 sens_attendu_;

    std::vector<Fiche> fiches_ = fiches_de_base();
    std::vector<Coup> coups_ = coups_de_base();       // 0 à 3 au sol, 4 à 7 en l'air, puis ceux du magasin, puis la Suite
    std::vector<std::unique_ptr<Personnage>> modeles_;
    std::vector<Reserve> reserve_;                    // les six de la rue, puis ceux des scripts
    std::map<std::string, std::pair<std::shared_ptr<Personnage>, int>> tenues_;
    float toile_part_ = 0.3f, toile_duree_ = 0.83f;
    Genre geste_ = RIEN;
    int coup_ = 0, suite_ = 0, suite_air_ = 0, cible_ = -1;
    float t_geste_ = 0, protege_ = 0, repos_esquive_ = 0, repos_toile_ = 0, depuis_coup_ = 9, calme_ = 9;
    bool porte_ = false, encore_ = false;
    bool reflexes_avant_ = false;
    float lenteur_ = 1;
    bool frappe_avant_ = false, esquive_avant_ = false, rond_avant_ = false;
    V3 repli_, sens_;
    int tenue_ = -1;                       // l'adversaire au bout du fil tant que Triangle reste enfoncé
    float tenue_depuis_ = 0;
    bool neutre_ = false;                  // le manche est revenu au centre depuis : la prochaine direction est celle du lancer
    void lancer(Joueur& j, int k, V3 vers);
    void lacher(Joueur& j);
    V3 main(const Joueur& j) const;
public:
    bool retient(const Adversaire& a) const { return tenue_ >= 0 && size_t(tenue_) < groupe.size() && &groupe[size_t(tenue_)] == &a; }
    void etincelle(V3 p) { etoile(p, 1, false); }
private:
    void etoile(V3 p, float taille, bool vif) { if (etoiles.size() < 12) etoiles.push_back({p, 0, taille, vif}); }
    bool tient_ = false, boule_ = false;   // il garde le bras tendu ; L et Triangle : une boule, sans fil
    int tiree_ = -1;                       // celui que la toile vient d'arracher : le fil le suit un instant
    float tiree_reste_ = 0;
    bool repli_connu_ = false;
    unsigned graine_ = 2463534242u, tour_ = 0;
};

// Animations du joueur pour le combat, à prendre dans le paquet CITY.
const std::vector<std::string>& animations_de_combat();
std::vector<std::string> avec_speciaux(std::vector<std::string> l);      // les mêmes et celles des coups achetés

}  // namespace sm2
