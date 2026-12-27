// Spider-Man jouable : course, saut, escalade, balancement ; caméra et enchaînement des animations.
// Les animations viennent du jeu. Les règles de mouvement sont les nôtres (la logique d'origine n'est
// pas encore reprise) : seules les vitesses au sol et sur les murs sont mesurées, dans les animations.
#pragma once
#include <string>
#include "blocs.hpp"
#include "magasin.hpp"
#include "personnage.hpp"
#include "visite.hpp"

namespace sm2 {

struct Manette {
    float x = 0, y = 0;                    // manche gauche, y vers l'avant
    float vue_x = 0, vue_y = 0;            // manche droit
    bool saut = false, toile = false, course = false, lacher = false;   // boutons tenus
    bool reflexes = false;                 // les réflexes d'araignée : un appui les lance, un autre les arrête
    bool frappe = false, esquive = false;  // lus par Combat ; `lacher` tire aussi la toile hors des murs
};

// Le décor vu par le joueur. L'horizon en fait partie : c'est le sol là où les rues ne sont pas encore chargées.
struct Terrain {
    Collision collision, mobilier;
    std::map<std::string, std::vector<Immeuble>> immeubles;
    std::map<std::string, std::shared_ptr<const Voies>> voies;
    Blocs mobiles;                         // voitures proches : on s'y pose et on les contourne
    void poser(const Quartier& q) { collision.poser(q.nom, q.solide); mobilier.poser(q.nom, q.mobilier); immeubles[q.nom] = q.immeubles; voies[q.nom] = q.voies; if (est_salle(q.nom)) salles[q.nom] = q.boite; }
    void retirer(const std::string& q) { collision.retirer(q); mobilier.retirer(q); immeubles.erase(q); voies.erase(q); salles.erase(q); }
    std::map<std::string, Boite> salles;   // intérieurs chargés
    bool dans_une_salle(V3 p, float marge = 1.5f) const { for (const auto& s : salles) if (s.second.dedans(p, marge)) return true; return false; }
    bool perdu(V3 p) const { return p.y < SOUS_LA_VILLE ? !dans_une_salle(p, 15) : p.y < -2.5f && !dans_une_salle(p); }      // dans l'eau ou hors du monde
    bool dans_un_immeuble(V3 p) const;     // à plus d'un mètre des murs, et sous un toit
    bool sol(V3 origine, float longueur, Impact& i) const {
        const bool fixe = collision.rayon(origine, {0, -1, 0}, longueur, i);
        return mobiles.dessous(origine, fixe ? i.distance : longueur, i) || fixe;
    }
};

class Animateur {
public:
    void preparer(const Personnage& p);
    // `suite` : seconde moitié du cycle (main gauche puis main droite), sinon nul.
    void jouer(const char* nom, bool boucle, float fondu, float vitesse = 1, const char* suite = nullptr);
    void balancer(float angle, float fondu);          // poses de balancement selon la direction du mouvement
    void avancer(float dt);
    // Un geste partiel posé sur l'allure (viser d'un bras en marchant) : seuls les os qu'il anime changent. Nom vide : le bras se rabaisse.
    void calquer(const char* nom, float dt, int rang = 0, float fondu = 0.2f);      // rang 0 ou 1 : un par bras
    bool fini() const { return !boucle_ && (!a_ || t_ >= a_->duree); }
    float temps() const { return t_; }
    const Animation* animation() const { return balance_ ? nullptr : a_; }
    bool connait(const char* nom) const { return p_ && p_->animation(nom); }
    bool joue(const char* nom) const { return a_ && !balance_ && a_ == p_->animation(nom); }
    const std::vector<float>& trame() const { return sortie_; }

private:
    void fondre(float duree);
    const Personnage* p_ = nullptr;
    const Animation *a_ = nullptr, *b_ = nullptr;
    const Animation* verticales_[8] = {};
    bool boucle_ = true, balance_ = false;
    float t_ = 0, vitesse_ = 1, angle_ = 0, reste_ = 0, fondu_ = 0, force_[2] = {0, 0};
    const Animation* calque_[2] = {nullptr, nullptr};
    std::vector<float> sortie_, depart_, cible_, tampon_, calquee_;
};

class Joueur {
public:
    enum Etat { SOL, AIR, MUR, FIL, COMBAT };
    static constexpr float MARCHE = 1.91f, COURSE = 6.1f, SPRINT = 10.7f;   // SMWALK, SMRUN18, SM2SPRINT
    static constexpr float GRIMPE = 3.2f, GRIMPE_VITE = 6.0f;                // SMCRLLHNF1, TESTSMCRAWLSPRINTL
    static constexpr float PESANTEUR = 20, CHUTE_MAX = 55, VITESSE_MAX = 46, BUSTE = 1;

    void placer(V3 pieds, float cap);
    struct Permis { bool saut = true, course = true, mur = true, fil = true, coups = true, bouger = true; Atouts atouts; } permis;       // Peter Parker ne grimpe pas aux murs
    Manette permise(Manette m) const {
        if (!permis.bouger) return Manette();
        m.saut = m.saut && permis.saut; m.course = m.course && permis.course; m.toile = m.toile && permis.fil;
        m.frappe = m.frappe && permis.coups; m.esquive = m.esquive && permis.coups;
        return m;
    }
    std::string geste_script;              // demandé par un script ; vide d'ordinaire
    bool geste_boucle = false;
    bool civil() const { return !permis.mur && !permis.fil; }      // Peter Parker : il marche, sans grimper sur les meubles
    void avancer(const Manette& m, const Terrain& t, float cap_camera, float dt);
    void animer(Animateur& a, float dt);
    M4 place(const Squelette& s, const std::vector<float>& trame) const;   // du repère du personnage à la ville
    // Geste demandé par Combat. Au sol il occupe l'état COMBAT ; en l'air seule l'animation change.
    struct Geste { std::string nom; float duree = 0, libre = 0, rythme = 1, elan_fin = 0; V3 elan; bool a_jouer = false, boucle = false; } geste;
    void agir(const Geste& g, V3 cap);     // `libre` : à partir de là, saut et toile interrompent

    Etat etat = AIR;
    V3 pieds, vitesse, haut{0, 1, 0}, avant{0, 0, 1};
    V3 attache, pivot;                     // toile : point d'accroche visible, et centre du mouvement
    float longueur = 0, charge = 0;        // toile ; saut chargé de 0 à 1
    V3 centre() const { return pieds + haut * BUSTE; }
    bool peut_couler = false, a_l_eau = false;      // le jeu montre la chute dans l'eau : le héros attend sous l'eau qu'on le ramène
    int repeches = 0;                      // retours au dernier sol sûr (chute dans l'eau)
    float depuis = 0;                      // secondes dans l'état présent
    // Pour les coups achetés au magasin.
    bool saut_pris = false;                // le bouton du saut a servi à un coup : l'ignorer jusqu'à ce qu'il remonte
    float hors_du_mur = 9;                 // secondes depuis qu'il a quitté un mur
    float allure() const { return allure_; }
    bool tire() const { return tire_ > 0; }            // un lancer de toile l'emporte vers `attache`
    void sortir_de_l_eau(V3 point, V3 normale) { const int n = repeches + 1; placer(point, 0); repeches = n; peut_couler = true; coller(point, normale); avant = avant_vu_ = {0, 1, 0}; haut_vu_ = normale; }      // contre un quai, tête en haut
    void detacher(V3 elan);                // quitte le mur ou la toile avec cette vitesse
    bool facile = true;                                   // balancement facile : le fil tient tant que le bouton est tenu
    bool contre_mur = false;                              // au sol, face à un mur et poussant dessus : Rond l'y colle au lieu d'esquiver
    void rebondir(float v) { vitesse.y = v; saut_avant_ = true; }

private:
    void changer(Etat e) { etat = e; depuis = 0; }
    void au_sol(const Terrain& t, V3 voulu, float force, const Manette& m, float dt);
    void en_l_air(const Terrain& t, V3 voulu, const Manette& m, float dt);
    void au_mur(const Terrain& t, const Manette& m, float cap, float dt);
    void au_fil(const Terrain& t, V3 voulu, const Manette& m, float dt);
    void au_combat(const Terrain& t, float dt);
    bool accrocher(const Terrain& t, V3 voulu, float cap);
    bool lancer_toile(const Terrain& t, V3 voulu, float cap);
    void trick();
    void sauter(V3 elan);
    void tomber() { aerienne_ = "SMFALL"; tombe_ = true; }
    void coller(V3 point, V3 normale);
    void se_redresser();                   // quitte le mur : le corps pivote autour de son centre
    static bool place_debout(const Terrain& t, V3 pieds);
    float allure_ = 0;                     // vitesse au sol ou au mur, pour les animations
    float pousse_ = 0, sans_mur_ = 0, sans_fil_ = 0, cible_longueur_ = 0;
    float tire_ = 0;                       // reste d'un lancer de toile
    float elan_mur_ = 0;                   // vitesse qui reste d'un sprint au mur
    int tricks_ = 0;                       // faits depuis qu'il est en l'air
    float choc_ = 0;                       // vitesse de chute au dernier atterrissage
    V3 ecart_mur_;                         // poussée douce qui garde Spider-Man dans l'axe de la rue
    int cote_ = 1, figure_ = 0, tour_ = 0, enferme_ = 0;
    bool gachette_ = false, reprise_ = false;
    float fil_voulu_ = 0;
    bool accroche_ = false, saut_tenu_ = false;                            // au mur : bouton jamais relâché ; Croix déjà tenue
    bool saut_avant_ = false, toile_avant_ = false, vient_d_atterrir_ = false, elance_ = false, charge_haute_ = false;
    V3 sur_;                               // dernier sol sûr
    V3 haut_vu_{0, 1, 0}, avant_vu_{0, 0, 1};
    const char* aerienne_ = "SMFALL";      // animation du vol en cours
    float coince_ = 0;                     // depuis combien de temps il tombe sans descendre
    bool tombe_ = true;                    // vol commencé sans élan : la jouer tout de suite
};

// Caméra à la troisième personne : tourne autour du joueur, suit son élan, évite les murs.
class Suivi {
public:
    float cap = 0, pente = -0.15f, champ = 60;
    V3 oeil;
    void avancer(const Joueur& j, const Manette& m, const Terrain& t, float dt);
    float recul = 1;                       // plus petit dans les intérieurs
    bool trop_pres() const { return distance_ < 0.95f; }      // la caméra toucherait le héros : mieux vaut ne pas le dessiner
    void placer(float c) { cap = c; pente = -0.12f; pose_ = false; }
private:
    V3 cible_;
    float distance_ = 5, libre_ = 0;
    bool pose_ = false;
};

// Animations utiles au jeu, toutes dans le paquet CITY.
const std::vector<std::string>& animations_du_joueur();

}  // namespace sm2
