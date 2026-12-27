// Sons du jeu : banques WAVEBK11 (SOUNDS.PAK ou le paquet réduit SONS.PAK), ADPCM de la PS2, mélange en 48 kHz stéréo.
// Trois fils s'en servent : le jeu demande, un lecteur remplit les réserves depuis le disque, la carte son mélange.
// Le mélange ne lit jamais de fichier et n'attend personne.
#pragma once
#include "base.hpp"
#include <array>
#include <atomic>
#include <cstdio>
#include <map>
#include <memory>

namespace sm2 {

struct Son {
    std::string banque;
    int taux = 0, canaux = 1;
    uint32_t echantillons = 0, octets = 0;
    uint64_t position = 0;                 // dans le paquet
    bool boucle = false;
    std::shared_ptr<const Octets> donnees; // présent si le son est gardé en mémoire
};

class PaquetSons {
public:
    ~PaquetSons();
    bool ouvrir(const std::string& chemin);
    const Son* trouver(const std::string& nom) const;
    // Garde en mémoire les sons courts d'une banque (bruitages). Rend le nombre d'octets lus.
    size_t retenir(const std::string& banque, uint32_t taille_max = 64 * 1024, const std::string& debut = "");
    size_t lire(uint64_t position, uint8_t* sortie, size_t n);
    // Sur demande, depuis le fil de lecture : les derniers servis restent en mémoire, dans la limite de PRETS octets.
    static constexpr size_t PRETS = 3 * 1024 * 1024;
    std::shared_ptr<const Octets> preter(const std::string& nom);
    std::vector<std::string> noms(const std::string& debut) const;
    size_t nombre() const { return sons_.size(); }
private:
    FILE* f_ = nullptr;
    std::map<std::string, Son> sons_;
    std::vector<std::pair<std::string, std::shared_ptr<const Octets>>> prets_;      // le plus récent à la fin ; au fil de lecture seul
};

// Décodeur ADPCM d'un canal : 16 octets donnent 28 échantillons.
struct Adpcm {
    int a = 0, b = 0;
    void bloc(const uint8_t* p, int16_t* sortie);
};

class Melangeur {
public:
    static constexpr int TAUX = 48000, VOIX = 24, FLUX = 4;
    static constexpr uint32_t COURT = 256 * 1024;        // au-delà, un son se lit au fil du disque
    enum Piste { MUSIQUE, AMBIANCE, PAROLE, LONG };

    explicit Melangeur(PaquetSons& p) : paquet_(p) { for (Flux& f : flux_) for (auto& r : f.r) r.resize(Flux::RESERVE); }
    // --- fil du jeu ---
    // Bruitage gardé en mémoire. `cote` : -1 gauche, 1 droite. Rend un numéro, ou -1.
    int jouer(const std::string& nom, float volume = 1, float cote = 0, float hauteur = 1, bool boucle = false);
    void regler(int numero, float volume, float cote, float hauteur = 1);
    void couper(int numero);
    // Son long lu au fil du disque. `suite` s'enchaîne sans blanc et tourne en boucle.
    void lancer(Piste p, const std::string& nom, float volume, float fondu = 0.5f, const std::string& suite = "");
    void arreter(Piste p, float fondu = 1);
    void volume(Piste p, float v, float fondu = 0.5f);
    void hauteur(Piste p, float h) { flux_[p].hauteur = std::min(2.f, std::max(0.5f, h)); }
    bool en_cours(Piste p) const { return flux_[p].actif(); }
    int voix_actives() const { int n = 0; for (const Voix& v : voix_) n += v.etat.load(std::memory_order_acquire) != 0; return n; }
    std::atomic<bool> gel{false};          // tout s'arrête où il en est, sauf ce qui est lancé pendant ce temps : les bruits du menu
    std::atomic<float> general{1}, musique{1}, effets{1};    // réglages du joueur ; `effets` : tout sauf la musique
    // --- fil de lecture : à appeler en boucle, rend faux s'il n'y avait rien à lire ---
    bool alimenter();
    // --- fil de la carte son ---
    void melanger(int16_t* sortie, int images);          // stéréo entrelacée
    std::atomic<int> manques{0};                         // réserves trouvées vides

private:
    struct Voix {
        std::atomic<int> etat{0};                        // 0 libre, 1 à jouer, 2 à couper, 3 à lire d'abord, 4 à oublier
        std::string nom;                                 // de 3 à 1
        std::shared_ptr<const Octets> donnees;
        uint32_t echantillons = 0;
        bool boucle = false, malgre = false;             // `malgre` : lancé pendant le gel, il s'entend
        float taux = 0;
        std::atomic<float> gauche{0}, droite{0}, hauteur{1};
        uint32_t generation = 0;
        // au mélange seulement
        Adpcm d;
        std::array<int16_t, 28> bloc{};
        uint32_t lus = 0;
        double fraction = 0;
        int16_t avant = 0, apres = 0;
        float g = 0, dr = 0;
        bool neuve = true;
    };
    struct Flux {
        float ampli = 1;                                 // au mélange seulement : 0 pendant le gel
        static constexpr uint32_t RESERVE = 1 << 17;     // échantillons par canal : 2,7 s à 48 kHz
        std::vector<int16_t> r[2];
        std::atomic<uint32_t> ecrits{0}, joues{0};       // compteurs qui tournent
        // Chaque demande du jeu porte un numéro. Le lecteur dit laquelle il sert, le mélange laquelle est terminée :
        // une demande faite pendant que la précédente s'éteint ne peut donc pas se perdre.
        std::atomic<int> demande{0}, vue{0}, terminee{0};
        bool actif() const { return demande.load(std::memory_order_acquire) != terminee.load(std::memory_order_acquire); }
        std::atomic<bool> fini{false};                   // tout est lu
        std::atomic<float> cible{0}, vitesse{0};         // volume visé, variation par seconde
        // écrit par le jeu, lu par le lecteur sous `verrou`
        std::atomic_flag verrou = ATOMIC_FLAG_INIT;
        std::string nom, suite;
        // lecteur
        const Son* son = nullptr;
        const Son* apres = nullptr;
        uint32_t place = 0, rendus = 0;                  // octets lus, échantillons rendus
        uint8_t lecture[16 * 1024];
        Adpcm d[2];
        std::atomic<float> taux{48000}, hauteur{1};
        // mélange
        double fraction = 0;
        float v = 0;
        std::atomic<bool> vider{false};                  // demandé par le lecteur, fait par le mélange
    };
    bool remplir(Flux& f);
    bool suivant(Voix& v);
    PaquetSons& paquet_;
    std::array<Voix, VOIX> voix_;
    std::array<Flux, FLUX> flux_;
};

}  // namespace sm2
