// La ville : quartiers assemblés à partir de pièces standard, prêts à afficher.
#pragma once
#include "archive.hpp"
#include "carte.hpp"
#include "collision.hpp"
#include "composes.hpp"
#include "missions.hpp"
#include "modele.hpp"
#include "texture.hpp"
#include "voies.hpp"
#include <array>
#include <set>
#include <map>
#include <memory>

namespace sm2 {

struct SommetRendu {        // 24 octets, lumière déjà calculée dans la couleur
    float x, y, z, u, v;
    uint8_t c[4];
};

// DECOUPE : les points presque invisibles de la texture sont des trous.
// OPAQUE : l'alpha de la texture sert aux reflets et aux fenêtres éclairées, il ne perce pas.
// ADDITIF : lumières de la nuit. FENETRES : mur opaque dont les trous de l'alpha sont des vitres, éclairées la nuit.
enum class Melange : uint8_t { OPAQUE, DECOUPE, TRANSPARENT, ADDITIF, FENETRES };

// Une case d'un lot : indices consécutifs. Les cases de même clé, d'un lot à l'autre, forment un groupe au même endroit.
struct Tranche { uint32_t debut, nombre; Boite boite; uint32_t cle; uint16_t groupe; };

// De quoi repeindre un lot quand l'heure change, sans relire le quartier : la couleur du fichier par sommet, et les façons d'être
// éclairé du lot (normale par seizièmes, hauteur par demi-mètre, nature), bien moins nombreuses que ses sommets.
struct Brut { uint8_t c[4]; uint16_t teinte; };
struct Teinte {
    enum Nature : uint8_t { FIXE, MUR, MUR_LOIN, SOL_LOIN, RUE, TOIT, PANNEAU };
    int8_t n[3];
    uint8_t h;
    uint8_t nature;
    uint64_t cle() const { return uint64_t(uint8_t(n[0])) | uint64_t(uint8_t(n[1])) << 8 | uint64_t(uint8_t(n[2])) << 16 | uint64_t(h) << 24 | uint64_t(nature) << 32; }
};
using Eclat = uint16_t[4];                 // ce que devient chaque couleur, en 256es

struct Lot {
    std::string texture;    // nom en majuscules, vide = sans texture
    Melange melange = Melange::OPAQUE;
    uint8_t moment = 0;    // 1 : de jour seulement ; 2 : de nuit seulement
    std::vector<SommetRendu> sommets;      // au plus 65 536
    std::vector<uint16_t> indices;
    std::vector<Brut> brut;                // un par sommet, ou rien : la lumière ne change pas
    std::vector<Teinte> teintes;
    std::vector<Tranche> tranches;         // vide : le lot est d'un bloc
    bool petit = false;                    // rien que des petits objets de rue : inutile de les montrer de loin
};

void decoller_les_faces(std::vector<Lot>& lots);       // feuilles à deux faces

struct Immeuble {           // volume utile aux collisions et à la vue lointaine
    V3 base;
    float cote = 0, profondeur = 0, hauteur = 0, angle = 0;
    float ouvert = 0;       // hauteur du bas sans façade ; une devanture le remplit d'ordinaire
};

// Un objet que les scripts animent (porte, plate-forme, décor de combat) : chacune de ses parties, déjà posée dans la ville.
struct Decor {
    struct Piece { std::vector<Lot> lots; std::vector<V3> murs; };         // murs : trois points par triangle de collision
    Compose objet;
    std::vector<Piece> pieces;           // autant que de parties ; vides pour les repères et les déclencheurs
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
};

struct Quartier {
    unsigned lumiere = 0;                 // version de la lumière qui a peint ses sommets
    float heure = 12;
    std::string nom;
    std::vector<std::shared_ptr<const Decor>> decors;
    struct Effet { std::string systeme; M4 pose; };
    std::vector<Effet> effets;                     // brume, flammes, vapeur : voir particules.hpp
    struct Bouchon { Immeuble immeuble; std::vector<V3> murs; };
    std::vector<Bouchon> bouchons;       // bas des immeubles qui ont un intérieur : fermés tant qu'il n'est pas chargé (0.90)
    std::vector<std::pair<std::string, M4>> reperes;     // objets nommés du décor, que les scripts retrouvent par 0.104
    std::map<std::string, Octets> scripts_objets;        // scripts des classes d'objets animés, hors ceux de CITY
    bool detail = true;      // false : version allégée pour le lointain
    std::vector<std::pair<std::string, std::shared_ptr<const Image>>> images;
    std::vector<Lot> lots;
    std::vector<Immeuble> immeubles;
    std::shared_ptr<Solide> solide;      // triangles de collision : rues, immeubles, gros objets
    std::shared_ptr<Solide> mobilier;    // lampadaires, feux, bancs : on les contourne, on ne s'y accroche pas
    std::shared_ptr<const Octets> script;   // script compilé du quartier : jetons, marqueurs, portes
    std::shared_ptr<const std::vector<CasMission>> missions;
    std::shared_ptr<const TuileCarte> plan;  // son morceau de mini-carte
    std::shared_ptr<const Voies> voies;  // rues et trottoirs où circuler ; absent des versions allégées et des parcs
    struct Acces { std::string nom; V3 p, points[4]; };      // accès à un toit : lui, puis les quatre places que les scripts y prennent
    std::vector<Acces> acces;
    struct Siege { V3 p, avant; float part; };                // où quelqu'un peut s'asseoir, et la chance d'y trouver quelqu'un
    std::vector<Siege> sieges;
    bool sommaire = false;              // chargé de loin, sans ses objets : ses scripts ne les trouveraient pas
    struct Zone { std::string nom; Boite boite; V3 place;  std::shared_ptr<const std::array<float, 24>> plans; };      // déclencheur nommé, boîte autour de sa place
    std::vector<Zone> zones;
    Boite boite;
    int pieces = 0, entites = 0, modeles_absents = 0, objets_absents = 0, murs_sans_image = 0;
    size_t triangles() const;
};

struct Lumiere {
    V3 soleil{0.45f, 0.75f, 0.48f};       // vers le soleil
    V3 direct{0.95f, 0.90f, 0.80f}, ambiant{0.75f, 0.80f, 0.90f};
    // Lumière d'origine, remplie par Ciel : deux axes qui éclairent chacun de face et de dos, et la lueur des rues.
    // Les trois réglages du dessus en sont alors un résumé, pour les personnages.
    bool origine = false, nuit = false;
    float soir = 0;                      // de 0 à 1 : lampadaires et fenêtres s'allument peu à peu ; `nuit` dès qu'il y en a
    float heure = 12;
    unsigned version = 0;                 // 0 : inconnue
    V3 astre, face, dos, appoint, appoint_face, appoint_dos;
    V3 rue[3], rue_loin[3], sol, sol_loin;   // murs à 0, 20 et 40 m (vus de haut : 0, 30 et 90 m), puis chaussées
    V3 eclat(V3 n) const {
        const float a = scal(n, astre), b = scal(n, appoint);
        return (a > 0 ? face : dos) * std::fabs(a) + (b > 0 ? appoint_face : appoint_dos) * std::fabs(b);
    }
    // Facteur de couleur d'un sommet de la ville (1 = couleur du fichier). `normale` n'a pas à être unitaire.
    void eclairer(const Morceau& m, V3 normale, float hauteur, bool detail, float e[3]) const;
    static Teinte::Nature nature(const Morceau& m, bool detail, bool fixe);
    static Teinte teinte(const Morceau& m, Teinte::Nature nature, V3 normale, float hauteur);
    void eclats(const Teinte* t, size_t n, Eclat* e) const;
    static void peindre(const Brut* b, size_t n, const Eclat* e, uint8_t* couleurs, size_t pas);      // quatre octets par sommet, tous les `pas` octets
    void peindre(const std::vector<Brut>& b, const std::vector<Teinte>& t, uint8_t* couleurs, size_t pas) const;
    V3 lueur(float hauteur, bool loin) const {
        const V3* c = loin ? rue_loin : rue;
        const float a = loin ? 30.f : 20.f, b = loin ? 60.f : 20.f;
        if (hauteur < a) { const float k = std::fmax(0.f, hauteur / a); return c[0] * (1 - k) + c[1] * k; }
        const float k = std::fmin(1.f, (hauteur - a) / b);
        return c[1] * (1 - k) + c[2] * k;
    }
};

// Intérieurs : D34I01 est une pièce de l'immeuble du quartier D34, XA01 à XH07 sont des décors posés 500 m sous la ville.
constexpr float SOUS_LA_VILLE = -300;
constexpr float MER = -5;                  // le niveau de l'eau autour de l'île
inline bool est_souterrain(const std::string& n) { return n.size() == 4 && n[0] == 'X'; }
inline bool est_salle(const std::string& n) { return est_souterrain(n) || (n.size() > 5 && n[n.size() - 3] == 'I' && n[1] >= '0' && n[1] <= '9'); }

class Ville {
public:
    bool ouvrir(const std::string& chemin);
    const std::string& erreur() const { return archive.erreur(); }
    std::vector<std::string> quartiers() const;          // A01 à K116
    std::vector<std::string> salles() const;             // intérieurs
    // Prépare un quartier complet, textures comprises. Un seul fil à la fois.
    bool charger(const std::string& nom, bool detail, Quartier& q);
    // Étendue au sol, d'après la position des pièces : ne lit aucun modèle.
    bool emprise(const std::string& nom, float& x0, float& z0, float& x1, float& z1);
    bool etendue(const std::string& nom, Boite& b);      // la même, avec la hauteur
    // Sol lointain, eau : ce qui est toujours visible.
    bool charger_horizon(Quartier& q);
    std::set<std::string> presentes;                     // textures que l'affichage a déjà ; à remplir avant de demander un quartier
    // Cherche une texture dans le quartier, puis sa bande, puis la ville entière. Vide si absente.
    std::shared_ptr<const Image> texture(const std::string& nom);
    std::vector<std::string> textures_absentes;

    Archive archive;
    Lumiere lumiere;
    bool eau = true;                 // faux : l'océan d'origine est affiché par Ciel

private:
    friend class Ciel;
    struct Fond {
        explicit Fond(std::shared_ptr<const Paquet> x) : tenu(std::move(x)), p(*tenu) {}
        std::shared_ptr<const Paquet> tenu;
        const Paquet& p;
        std::map<std::string, Modele> modeles;
    };
    Fond* fond(const std::string& nom);
    const Modele* modele(const std::string& nom);
    std::string variante(const std::string& liste, uint8_t rang);
    std::map<std::string, std::unique_ptr<Fond>> fonds_;
    std::vector<Fond*> ordre_;
    void rassembler_images(Quartier& q);
    void ranger(const std::string& quartier);
    std::map<std::string, std::weak_ptr<const Image>> images_;
};

}  // namespace sm2
