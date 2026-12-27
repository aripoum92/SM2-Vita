// Véhicules créés et menés par les scripts : voiture en fuite, voiture de police, fourgon blindé, épaves.
// Du disque viennent les pièces, leur place et le réseau de voies ; la conduite, les dégâts et la tenue de Spider-Man
// sur le véhicule sont à nous. Dessin comme pour la circulation : une caisse (deux ou trois lots) et deux essieux.
#pragma once
#include "composes.hpp"
#include "foule.hpp"
#include <set>

namespace sm2 {

// Pièces d'un objet articulé, dans son repère : là où lire_compose() ne sait pas faire, faute des os du squelette.
bool lire_pieces(const Paquet& p, const std::string& nom, std::vector<Partie>& l);

struct GabaritVehicule {
    struct Bout { std::string texture; int peau = -1; bool peint = false; Lot lot; std::vector<V3> normales; };      // `peau` : rang d'une liste de textures
    struct Piece { std::string nom; V3 p; std::vector<Bout> bouts; };
    std::string nom;
    std::vector<Piece> pieces;                            // sans les roues, l'ombre ni l'intérieur, que l'on ne voit pas
    std::vector<std::vector<std::string>> peaux;          // listes de textures
    std::vector<Lot> roues[2];                            // essieu avant, arrière ; repère : le milieu de l'essieu
    Images images;
    float rayon = 0.42f, avant = 1.68f, arriere = -1.92f; // roues et essieux
    float sol = -0.78f;                                   // sous l'origine de l'objet
    float demi_largeur = 1.1f, z0 = -3, z1 = 2.8f, capot = 1, toit = 1.6f, cabine0 = -1.6f, cabine1 = 1;
    int piece(const std::string& n) const { for (size_t k = 0; k < pieces.size(); k++) if (pieces[k].nom == n) return int(k); return -1; }
};
bool lire_vehicule(const Paquet& p, const std::string& nom, GabaritVehicule& g);
bool est_vehicule(const std::string& modele);

struct Vehicule {
    enum { SIEGES = 4 };
    uint32_t entite = 0;
    std::string modele;
    std::shared_ptr<const GabaritVehicule> gabarit;       // nul tant que le modèle n'est pas arrivé
    std::set<std::string> cachees;                        // pièces que le script retire
    std::map<std::string, V3> teintes;
    int variante = 0;                                     // 0 banalisée, 2 et 3 police
    bool visible = true, refaire = true;
    // Place : milieu des essieux, au sol.
    V3 p, dir{0, 0, 1};
    float v = 0, roue = 0;
    bool pose = false;
    float verif = 0;                                      // prochain contrôle du sol, s
    // Conduite.
    enum Ordre { ARRETE, ROULE, SUIT } ordre = ARRETE;
    V3 but;
    uint32_t suivi = 0;
    float course = 0;                                     // RUN_SPEED, quand le script l'impose
    float allure = 15, facteur = 1;                       // vitesse voulue ; SPEED_MODIFIER
    bool presse = false;                                  // en fuite : ni feux, ni politesse
    struct Point { V3 p; float s; };
    std::vector<Point> route;
    float s = 0, ecart = 0, ecart_voulu = 0, bloque = 0;
    std::shared_ptr<const Voies> reseau;
    int voie = -1;
    std::vector<std::pair<const Voies*, int>> faites;     // dernières voies suivies : ne pas tourner en rond
    bool bout = false;                                    // la route s'arrête là : quartier suivant pas chargé
    // Passagers et combat.
    uint32_t sieges[SIEGES] = {0, 0, 0, 0};
    float portes[SIEGES] = {-1, -1, -1, -1};              // secondes depuis que quelqu'un la pousse ; -1 : fermée
    int crans[SIEGES] = {0, 0, 0, 0};                     // ouverture dessinée, en huitièmes
    bool combat = false;                                  // on peut s'accrocher et frapper
    float noeuds[3] = {200, 200, 200};                    // capot, toit, coffre
    // Dessin.
    std::vector<Lot> lots;
    std::vector<std::vector<V3>> normales;
    std::vector<std::vector<V3>> couleurs;                // par sommet : couleur propre, avant la lumière
    V3 dir_peinte;
    unsigned vu = 0, version = 0;
    V3 centre() const { return p + V3{0, gabarit ? -gabarit->sol : 0.78f, 0}; }
    V3 droite() const { return {dir.z, 0, -dir.x}; }
    V3 siege(int k) const { return p + V3{0, 0.6f, 0} + droite() * (k % 2 ? 0.5f : -0.5f) - dir * (k > 1 ? 1.37f : 0.f); }
    V3 pied_du_siege(int k) const { return p + droite() * (k % 2 ? 0.5f : -0.5f) - dir * (k > 1 ? 1.37f : 0.f); }      // repère des gestes d'entrée et de sortie
    V3 portiere(int k) const { return p + droite() * (k % 2 ? 1.75f : -1.75f) + dir * (k > 1 ? -1.f : 0.3f); }
    V3 noeud(int k) const;                                // où se tient le héros : 0 capot, 1 toit, 2 coffre
};

class Vehicules {
public:
    static constexpr int MONTRES = 4;                     // dessinés en même temps
    std::map<std::string, std::shared_ptr<const GabaritVehicule>> gabarits;
    const Images* images_communes = nullptr;              // pneus, phares et vitres de la circulation
    Lumiere lumiere;

    Vehicule& ajouter(uint32_t entite, const std::string& modele);
    void retirer(uint32_t entite) { l_.erase(entite); }
    Vehicule* trouver(uint32_t entite) { auto i = l_.find(entite); return i == l_.end() ? nullptr : &i->second; }
    const Vehicule* trouver(uint32_t entite) const { auto i = l_.find(entite); return i == l_.end() ? nullptr : &i->second; }
    bool vide() const { return l_.empty(); }
    void placer(Vehicule& v, V3 centre);                  // l'origine de l'objet, comme la donnent les scripts
    bool tout_droit(Vehicule& v, V3 but, const Terrain* t);          // sans suivre les voies : un départ en trombe
    void rouler(Vehicule& v, V3 but, float vitesse, bool presse);
    void suivre(Vehicule& v, uint32_t autre);
    void arreter(Vehicule& v) { v.ordre = Vehicule::ARRETE; }
    // Point de la chaussée le plus proche et son sens. Rend faux si aucune voie n'est chargée autour.
    static bool sur_une_voie(const Terrain& t, V3 pres_de, V3& ou, V3& sens);
    // Une image : rend les véhicules arrivés à leur but.
    void avancer(const Terrain& t, V3 heros, bool heros_dessus, float dt, std::vector<uint32_t>& arrives);
    // Après Foule::avancer, qui vide la liste : on se pose dessus et on les contourne. Les voitures ordinaires freinent derrière.
    void publier(Terrain& t, Foule* f) const;
    void montrer(V3 oeil, V3 regard, std::vector<Objet>& objets);
    std::vector<std::pair<uint32_t, const Vehicule*>> liste() const;

private:
    struct Prise { std::shared_ptr<const Voies> r; int voie = -1; float s = 0; };
    static bool prendre(const Terrain& t, V3 p, V3 dir, bool sens, Prise& x);
    void prolonger(Vehicule& v, const Terrain& t);
    static void ajouter(Vehicule& v, V3 p, const Terrain& t);
    static V3 sur_route(const Vehicule& v, float s, V3* dir = nullptr);
    void conduire(Vehicule& v, const Terrain& t, V3 heros, bool heros_dessus, float dt);
    void assembler(Vehicule& v);
    void peindre(Vehicule& v);
    std::map<uint32_t, Vehicule> l_;
    unsigned vu_ = 0;
};

}  // namespace sm2
