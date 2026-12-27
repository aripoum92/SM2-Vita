// Affichage de la ville. Les triangles sont déjà regroupés par texture : un appel par lot visible.
#pragma once
#include "../../core/ciel.hpp"
#include "../../core/foule.hpp"
#include "../../core/masque.hpp"
#include <set>
#include <map>
#include <memory>

namespace sm2 {

struct Camera {
    V3 oeil{0, 100, 0};
    float cap = 0, pente = 0;            // radians ; cap 0 = vers +z
    float champ = 60, proche = 0.5f, loin = 1200;
    float roulis = 0;                    // radians ; les scènes penchent leur caméra
    V3 avant() const { return {std::sin(cap) * std::cos(pente), std::sin(pente), std::cos(cap) * std::cos(pente)}; }
    V3 droite() const { const V3 d{std::cos(cap), 0, -std::sin(cap)}; return d * std::cos(roulis) + vect(avant(), d) * std::sin(roulis); }
};

struct PlanVue { float a, b, c, d; };

class Rendu {
public:
    void preparer();                                      // après la création du contexte OpenGL
    void ajouter(Quartier q) { commencer(std::move(q)); verser(size_t(-1)); }          // tout d'un coup
    // Envoi étalé sur plusieurs images : `verser` s'arrête après environ `octets`, et rend vrai quand tout est en place.
    // L'ancienne version du quartier reste affichée jusque-là. Un seul quartier à la fois.
    void commencer(Quartier q);
    bool verser(size_t octets);
    bool en_cours() const { return bool(envoi_); }
    void retirer(const std::string& quartier);
    // Objet qui bouge : premier envoi, puis mise à jour des sommets à chaque image.
    using Images = std::vector<std::pair<std::string, std::shared_ptr<const Image>>>;
    void mobile(const std::string& nom, const std::vector<Lot>& lots, const Images& images, const Boite& boite);
    void oublier(const std::string& nom) { auto i = mobiles_.find(nom); if (i != mobiles_.end()) i->second.boite = Boite(); }   // plus affiché
    void oublier_tout(const std::string& debut);          // retire de la puce les objets dont le nom commence ainsi
    // Objet rigide ou personnage posé par une matrice : les sommets ne repartent que si sa version change.
    void objet(const Objet& o);
    void foule(const Foule& f);                           // passants, voitures et leurs ombres
    // Triangles éphémères sans texture (fils de toile, ombres), vidés après chaque image.
    void ruban(const std::vector<V3>& points, float largeur, const uint8_t couleur[4]);      // tourné vers la caméra, plein au milieu, fondu sur les bords
    void trait(V3 a, V3 b, float largeur, const uint8_t couleur[4]) { traits_.push_back({a, b, largeur, {couleur[0], couleur[1], couleur[2], couleur[3]}}); }
    // `allonge` : étire la tache de part et d'autre du centre (ombre d'une voiture).
    // Effets aux images du disque : fil de toile, toile collée au visage, corps ficelé, éclats d'un coup.
    enum Vue { E_FIL, E_COLLE, E_TISSE, E_GERBE, E_ANNEAU, E_ECLAT, E_ECLAT2, E_NB };
    static const char* const* noms_des_effets();
    void image_effet(int k, const Image& im);
    void toile(V3 a, V3 b, float large, uint8_t alpha = 255) { vues_.push_back({E_FIL, 0, a, b, large, 0, {165, 167, 172, alpha}}); }      // 128 : pleine lumière
    void vignette(Vue v, V3 centre, float taille, float tour, uint8_t alpha) { const uint8_t k = v >= E_ECLAT ? 200 : 116; vues_.push_back({v, 1, centre, {}, taille, tour, {k, k, k, alpha}}); }
    void flaque(V3 centre, float taille, float tour, uint8_t alpha) { vues_.push_back({E_ANNEAU, 3, centre, {}, taille, tour, {128, 132, 138, alpha}}); }      // à plat sur l'eau
    void cocon(V3 bas, V3 haut, float rayon) { vues_.push_back({E_TISSE, 2, bas, haut, rayon, 0, {140, 142, 148, 255}}); }
    void disque(V3 centre, V3 normale, float rayon, uint8_t noir, V3 allonge = {}) { disques_.push_back({centre, normale, rayon, noir, allonge}); }
    // Tache claire tournée vers la caméra, ajoutée à l'image (jetons, marqueurs).
    void lueur(V3 centre, float rayon, const uint8_t couleur[4]) { halos_.push_back({centre, rayon, {couleur[0], couleur[1], couleur[2], couleur[3]}}); }
    // Les particules de cette image ; `lot` doit vivre jusqu'à `image`, ses images ne servent qu'à la première demande.
    void planche(const Lot& lot, const Images& images, bool additif);
    void effets(const Joueur& j, const Personnage& p, const M4& place, const Terrain& t);   // toile et ombre
    void ciel(const Ciel& c);                             // au départ et après chaque changement d'heure ; `c` doit rester en vie
    void prevoir(const Camera& c, int largeur, int hauteur);      // facultatif, avant `image` et avec la même caméra
    void image(const Camera& c, int largeur, int hauteur);
    void vider_textures_inutiles();
    // L'heure tourne. Ce qui se voit est repeint à part, `sommets` à la fois, puis montré d'un coup : jamais deux heures à la même image.
    // Le reste attend d'entrer dans le champ, ou un moment creux. `net` : tout de suite, pour un saut dans le temps.
    void eclairer(const Lumiere& l, bool net = false);
    void repeindre(size_t sommets);
    // Le même travail en trois temps, pour en faire le calcul sur un autre cœur pendant que celui-ci dessine : choisir les lots, calculer
    // leurs couleurs (sans OpenGL), les envoyer. Entre le premier et le dernier, ne rien ajouter ni retirer.
    bool prevoir_peinture(size_t sommets);
    void calculer_peinture();
    void poser_peinture();
    size_t octets_a_peindre() const { size_t n = 0; for (const auto& q : quartiers_) for (const LotGl& l : q.second.lots) n += l.brut.capacity() * sizeof(Brut) + l.teintes.capacity() * sizeof(Teinte); return n; }
    bool a_repeindre() const { return vague_; }
    std::set<std::string> textures_presentes() const { std::set<std::string> s; for (const auto& t : textures_) if (t.second.usages > 0) s.insert(t.first); return s; }
    bool present(const std::string& quartier) const { return quartiers_.count(quartier) != 0; }

    struct Compte { int lots = 0, triangles = 0, quartiers = 0, lots_ciel = 0, triangles_ciel = 0, caches = 0, repeints = 0; } compte;       // `caches` : cases écartées, derrière un immeuble
    bool masquer = true;                                  // faux : tout dessiner, pour comparer
    float portee_petits = 220;                            // au-delà, lampadaires et bancs font moins d'un point de large
    bool cachee(const Boite& b) const { return masque_utile_ && masque_.cache(b); }          // derrière un immeuble, à la dernière image
    float temps = 0;                                      // secondes, pour les nuages et les vagues
    size_t octets_textures = 0, octets_sommets = 0;
    int images_posees[3] = {};                            // d'emblée à leur taille, à l'ancienne, déplacées malgré tout : pour le journal

private:
    struct LotGl { unsigned sommets = 0, indices = 0, texture = 0, couleurs = 0, neuves = 0, version = 0, version_neuve = 0, vu = 0; float heure = 12; std::vector<Brut> brut; std::vector<Teinte> teintes; int n = 0; size_t octets = 0; Melange melange = Melange::OPAQUE; Boite boite; std::vector<Tranche> tranches; bool petit = false; uint8_t moment = 0; bool colle = false; };
    struct Bloc { Immeuble b; Boite boite; };
    struct Groupe { Boite boite; Masque::Regard regard; bool vu = true; };
    struct QuartierGl { bool salle = false; std::vector<LotGl> lots; std::vector<Bloc> blocs; std::vector<Groupe> groupes; bool vu = true; std::vector<std::string> textures; Boite boite; M4 place; bool deplace = false; unsigned modele = 0, version = 0; };
    struct TextureGl { unsigned id = 0; int usages = 0; size_t octets = 0; bool transparente = false; };
    struct Trait { V3 a, b; float largeur; uint8_t c[4]; };
    struct Disque { V3 centre, normale; float rayon; uint8_t noir; V3 allonge; };
    struct Halo { V3 centre; float rayon; uint8_t c[4]; };
    unsigned prendre_texture(const Images& images, const std::string& nom, bool& transparente, bool vitres = false);
    void lier(const LotGl& l);                            // texture et sommets
    void tirer(uint32_t debut, uint32_t n);
    void dessiner(const LotGl& l) { lier(l); tirer(0, uint32_t(l.n)); }
    void dessiner_cases(LotGl& l, const std::vector<Groupe>& g, V3 oeil, bool salle);         // seulement ce qui se voit
    void vitres(bool oui);                                // seconde texture : fenêtres éclairées, au travers de l'alpha des murs
    void ephemeres(const Camera& c);
    void envoyer(const Lot& l, LotGl& g);                         // un lot qui ne sert qu'à cette image
    void halos(const Camera& c);
    struct CielGl { LotGl lot; LotCiel::Nature nature; float u, v; bool visible, suit, additif; };
    void passe_ciel(const Camera& c, LotCiel::Nature de, LotCiel::Nature a, const float* vue, float brume_debut, float brume_fin);
    struct Envoi { Quartier q; QuartierGl g; size_t lot = 0; };
    void lacher(QuartierGl& g);                           // rend les tampons et les textures
    std::unique_ptr<Envoi> envoi_;
    bool a_vider_ = false;                                // des textures ont peut-être perdu leur dernier usage
    std::map<std::string, QuartierGl> quartiers_, mobiles_;
    struct Effet { Vue image; int genre; V3 a, b; float large, tour; uint8_t c[4]; };
    void vues(const Camera& c);
    void planches();
    std::vector<Effet> vues_;
    struct PlancheVue { const Lot* lot; unsigned texture; bool additif; };
    std::vector<PlancheVue> planches_;
    std::vector<LotGl> lots_planches_;                    // réemployés d'une image à l'autre
    std::map<std::string, unsigned> images_effets_;
    LotGl lots_vues_[E_NB];
    LotGl ephemeres_, lueurs_;
    const Ciel* ciel_ = nullptr;
    float fenetres_soir_ = -1;                            // le crépuscule qu'elle montre
    unsigned fenetres_ = 0;                               // mosaïque de fenêtres éclairées et éteintes ; 0 = pas encore faite
    std::vector<CielGl> lots_ciel_;
    bool prevu_ = false;
    int caches_ = 0;
    void regarder(V3 oeil);                               // masque, puis groupes visibles
    Masque masque_;
    bool masque_utile_ = false, dessous_ = false;         // `dessous_` : la caméra est dans un décor sous la ville
    std::vector<std::pair<float, const Bloc*>> proches_;
    PlanVue plans_[5] = {};                               // côtés et fond de la vue en cours
    std::vector<Trait> traits_;
    struct Ruban { std::vector<V3> points; float largeur; uint8_t c[4]; };
    std::vector<Ruban> rubans_;
    std::vector<Disque> disques_;
    std::vector<Halo> halos_;
    std::map<std::string, TextureGl> textures_;
    Lumiere lumiere_;
    bool vague_ = false;
    Lumiere suivante_;                                    // celle de la vague en cours : elle ne se montre qu'une fois tout ce qui se voit repeint
    unsigned images_ = 0;
    size_t urgence_ = 0;
    struct Fournee { LotGl* lot; size_t debut; };
    std::vector<Fournee> fournee_;
    Lumiere lumiere_fournee_;
    bool fournee_a_part_ = false;
    std::vector<uint8_t> peintes_;
    std::vector<uint16_t> eclats_peints_;
    void finir_vague();
    size_t peindre(LotGl& l, const Lumiere& avec, bool a_part);
    void a_jour(LotGl& l);
    std::vector<uint8_t> couleurs_;
    std::vector<uint16_t> eclats_;
};

}  // namespace sm2
