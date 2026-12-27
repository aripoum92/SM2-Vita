// Personnages et accessoires demandés par les scripts : chargés à la demande par le second fil, puis menés simplement
// (rester, marcher vers un point, suivre quelqu'un, jouer un geste). Les gestes portent dans les scripts des noms généraux
// (« IDLE », « WAVE », « CRYING ») ; la table qui les relie aux animations du disque est la nôtre.
#pragma once
#include "armes.hpp"
#include "fiche.hpp"
#include "particules.hpp"
#include "voix.hpp"
#include "vehicules.hpp"
#include <deque>
#include <functional>

namespace sm2 {

struct Marionnette;

struct ModeleActeur {
    std::shared_ptr<const Marionnette> pantin;            // corps rigide à pièces : robot de Mysterio ; `p` n'a alors que son squelette
    std::shared_ptr<const ModeleActeur> second;           // ce qu'il porte et qui a ses propres gestes : les bras d'Octopus
    Personnage p;
    std::string famille;                                  // « KID », « CIVM », « CIVF »
    float marche = 1.3f, course = 3.4f;                   // vitesses au sol de WALK et RUN
    std::map<std::string, float> porte;                   // instant où le coup touche, quand l'animation le donne
    std::map<std::string, std::vector<std::string>> table;                  // gestes de sa fiche, pour un personnage à part
    std::map<std::string, FicheArme> armes;               // celles que sa fiche lui permet
    FicheVoix voix;                                     // et ce qu'il sait dire
    FicheCombat combat;                                   // sa vie, ce que blessent ses gestes
    // Nom d'animation pour un geste ; vide s'il n'y a rien qui convienne.
    std::string geste(const std::string& nom) const;
};

bool est_figurant(const std::string& modele);             // passant, enfant, policier, secouriste
bool est_principal(const std::string& modele);             // Betty, Jameson, Robbie, Mary Jane, Quentin Beck

struct Acteur {
    std::shared_ptr<const ModeleActeur> modele;
    Corps corps;
    Animateur anim;
    V3 pieds, avant{0, 0, 1}, haut{0, 1, 0};              // `haut` ne penche que pour quelqu'un que l'on porte
    M4 repere;
    float vitesse = 0, allure = 1;                        // `allure` : SPEED_MODIFIER
    bool pose = false;                                    // le sol a été trouvé sous lui
    std::string geste;                                    // en cours ; vide : repos ou marche
    bool boucle = false;
    bool va = false, court = false;
    V3 but;
    uint32_t suit = 0;                                    // entité à suivre
    float distance = 3;                                   // jusqu'où s'en approcher
    bool suspendu = false;                                // reste où on le met, même en l'air
    bool flane = false;                                   // s'en va au hasard
    float humeur = 0;

    void jouer(const std::string& nom, bool en_boucle);
    void avancer(const Terrain* t, V3 suivi, float dt);
    void habiller(const Lumiere& l);
    V3 os(const std::string& nom) const;                  // dans la ville ; la poitrine si l'os manque
};

// Le comptoir entre les scripts, qui demandent, et le fil de chargement, qui sert une demande à la fois.
class Coulisses {
public:
    struct Colis {
        std::string nom, mission;                               // `mission` : celle dont le figurant a appris les gestes
        bool gestes = false;                                    // « PK_... » qui apporte des gestes pour ses figurants
        std::shared_ptr<const Paquet> paquet;                   // « PK_... » : le paquet entier, pour ses scripts et ses objets
        std::map<std::string, std::shared_ptr<const ModeleActeur>> modeles;
        std::map<std::string, std::shared_ptr<const GabaritVehicule>> vehicules;
        std::map<std::string, std::map<std::string, Animation>> mouvements;   // par squelette, pour les voyous
        std::shared_ptr<const Systeme> effet;                   // « PS_...|INDICE » : un effet, cherché d'abord dans les paquets de cet indice
    };
    std::vector<const Personnage*> voyous;                // leurs squelettes ; à donner avant la première demande
    // --- fil du jeu ---
    void demander(const std::string& nom, bool pressant = false);      // pressant : avant tout ce qui attend déjà
    bool en_attente(const std::string& nom) const { return std::find(file_.begin(), file_.end(), nom) != file_.end() || (etat_.load(std::memory_order_acquire) != LIBRE && colis_.nom == nom); }                // « PED_FEM_NORM » ou « PK_SH_BALLOON_00 »
    void relever();                                       // une fois par image : range ce qui est arrivé, transmet la suite
    bool servi(const std::string& nom) const { auto i = recus_.find(nom); return i != recus_.end() && !perime(i->second); }      // arrivé, même vide si le disque ne l'a pas
    const Colis* colis(const std::string& nom) const { auto i = recus_.find(nom); return i == recus_.end() ? nullptr : &i->second; }
    std::vector<std::string> paquets() const { std::vector<std::string> l; for (const auto& c : recus_) l.push_back(c.first); return l; }
    std::shared_ptr<const ModeleActeur> modele(const std::string& nom) const;
    // Une ressource d'un des paquets servis ; `lire` rend vrai si elle convient.
    bool chercher(const std::string& nom, uint8_t type, const std::function<bool(Vue)>& lire) const;
    const Paquet* paquet_qui_a(const std::string& nom, uint8_t type) const { for (const auto& c : recus_) if (c.second.paquet && c.second.paquet->trouver(nom, type)) return c.second.paquet.get(); return nullptr; }
    bool oisif() const { return file_.empty() && etat_.load(std::memory_order_acquire) == LIBRE; }       // plus rien en route
    void rendre(const std::string& nom) { recus_.erase(nom); }
    void vider() { recus_.clear(); file_.clear(); }
    // --- fil de chargement ---
    bool etape(Archive& a);                               // vrai s'il y avait une demande

private:
    // Un figurant chargé pour une autre mission n'a pas les gestes de celle-ci (tendre les bras vers sa pizza) : on le relit.
    bool perime(const Colis& c) const { return !mission_.empty() && !c.paquet && !c.modeles.empty() && c.mission != mission_; }
    std::string mission_;                                 // fil du jeu : la mission en cours, si elle a de tels gestes
    enum { LIBRE, DEMANDE, PRET };
    std::atomic<int> etat_{LIBRE};
    Colis colis_;
    std::deque<std::string> file_;
    std::map<std::string, Colis> recus_;
    std::string dernier_;                                 // fil de chargement : le dernier délit, qui a des gestes pour ses figurants
};

}  // namespace sm2
