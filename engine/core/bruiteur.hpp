// Ce qu'on entend : pas, toiles, chocs, ambiance du lieu, musique choisie par les scripts.
// Les sons viennent du jeu et sont choisis d'après leur nom ; volumes et moments sont les nôtres (la logique d'origine
// n'est pas encore reprise), sauf les pas, calés sur l'instant où le pied touche le sol dans l'animation.
#pragma once
#include "combat.hpp"
#include "son.hpp"

namespace sm2 {

enum class Endroit { MIDTOWN, SUD, PARC, EAU };
Endroit endroit(const std::vector<Emprise>& e, V3 p);

class Bruiteur {
public:
    Bruiteur(PaquetSons& p, Melangeur& m) : paquet_(p), son_(m) {}
    // Garde les bruitages en mémoire et repère les appuis des pieds. Rend les octets gardés.
    size_t preparer(const Personnage& heros);
    // Une fois par image, après Joueur::animer().
    void avancer(const Joueur& j, const Animateur& a, V3 oreille, float cap, Endroit e, float dt);
    void combat(const Combat& c, const Joueur& j);         // à la suite d'avancer()
    void pause(bool oui);
    void sourdine(bool oui) { son_.general = oui ? 0.f : 1.f; }      // muet, sans rien arrêter : un script peut attendre la fin d'un son
    // Bruit quelque part dans la ville. `nom` peut finir par _# : une des versions numérotées est tirée au sort.
    int bruit(const std::string& nom, V3 ou, float volume = 1, float portee = 40, float hauteur = 1);
    int bruit(const std::string& nom, float volume = 1, float hauteur = 1);              // sur le héros
    // Pour les scripts : durée d'un son, son qui tourne en boucle, voix lue au fil du disque.
    float duree(const std::string& nom) const { const Son* s = paquet_.trouver(nom); return s && s->taux ? float(s->echantillons) / float(s->taux) : 0; }
    bool boucle(const std::string& nom) const { const Son* s = paquet_.trouver(nom); return s && s->boucle; }
    void couper(int voix) { son_.couper(voix); }
    // Un son de script, où qu'il soit rangé : gardé, lu à la demande, ou trop long et lu au fil du disque. Rend sa voix, ou -1.
    int jouer(const std::string& nom, float volume, const V3* ou, bool boucle);
    void suivre(int voix, V3 ou, float volume, float portee = 40);       // une boucle attachée à un objet
    enum Genre { INCONNU, BRUIT, VOIX, MUSIQUE_ };
    Genre genre(const std::string& nom) const;
    // La musique que les scripts choisissent. Une seule à la fois.
    void jouer_musique(const std::string& nom, float volume, float fondu);
    void volume_musique(float v, float fondu) { son_.volume(Melangeur::MUSIQUE, MUSIQUE_FORTE * v, fondu); }
    void taire_musique(float fondu) { son_.arreter(Melangeur::MUSIQUE, fondu); }
    void hauteur_musique(float h) { son_.hauteur(Melangeur::MUSIQUE, h); }
    bool musique_en_cours() const { return son_.en_cours(Melangeur::MUSIQUE); }
    void parler(const std::string& nom, float volume = 1.4f) { if (paquet_.trouver(nom)) son_.lancer(Melangeur::PAROLE, nom, volume, 0.05f); }
    void taire() { son_.arreter(Melangeur::PAROLE, 0.25f); }

private:
    static constexpr float MUSIQUE_FORTE = 0.6f;          // réglé pour que les voix restent devant
    std::string choisir(const std::string& nom);
    void pas(const Joueur& j, const Animateur& a);
    void ambiance(const Joueur& j, Endroit e, float dt);
    PaquetSons& paquet_;
    Melangeur& son_;
    struct Appuis { float gauche, droite; };              // instants du cycle, de 0 à 1
    std::map<const Animation*, Appuis> appuis_;
    std::map<std::string, std::vector<std::string>> versions_;
    std::map<std::string, int> derniere_;
    uint32_t hasard_ = 1;
    V3 oreille_;
    float cap_ = 0;
    // état précédent du joueur
    int etat_ = -1, repeches_ = 0;
    bool a_l_eau_ = false;
    float chute_ = 0;                                     // vitesse de descente avant l'atterrissage
    const Animation* animation_ = nullptr;
    float phase_ = 0;
    bool main_gauche_ = false, montait_ = false;
    int vent_ = -1;
    std::string fond_, fond_voulu_;                       // ambiance en cours, ambiance souhaitée
    float attente_ = 0;
    int portes_ = 0, recus_ = 0, victoires_ = 0, tirs_ = 0;          // compteurs du combat déjà entendus
    size_t fils_ = 0;
};

}  // namespace sm2
