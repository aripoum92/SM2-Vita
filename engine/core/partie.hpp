// Parties gardées : six emplacements, un par partie commencée, qui se sauvegarde toute seule dans le sien ; plus l'automatique des versions d'avant. Un fichier par partie, avec de quoi la présenter
// sans la charger. L'ancien partie.bin (une seule partie, sans présentation) est repris sans être touché.
#pragma once
#include "base.hpp"

namespace sm2 {

class Monde;

struct EntetePartie {
    enum Etat { VIDE, PRETE, ABIMEE } etat = VIDE;
    uint32_t numero = 0;                       // croît à chaque sauvegarde : la plus récente a le plus grand
    int points = 0, chapitre = 0;              // chapitre 0 : inconnu
    float heure = 12;                          // dans la ville
    double temps = 0;                          // secondes jouées
    int64_t date = 0;                          // horloge de la console, 0 si inconnue
    std::string nom;                           // donné au début ; 12 lettres au plus
    bool pose = false;                         // faux : reprendre au départ
    V3 ou;
    float cap = 0;
};

class Sauvegardes {
public:
    static constexpr int AUTO = 0, NOMBRE = 7; // 1 à 6 : emplacements du joueur
    explicit Sauvegardes(std::string dossier = "") : dossier_(std::move(dossier)) {}

    // Relit les présentations ; reprend partie.bin comme partie automatique s'il n'y en a pas d'autre.
    void relire();
    const EntetePartie& entete(int k) const { return entetes_[k < 0 || k >= NOMBRE ? 0 : k]; }
    int libre() const { for (int k = 1; k < NOMBRE; k++) if (entetes_[k].etat == EntetePartie::VIDE) return k; return 0; }      // 0 : tout est pris
    int derniere() const;                      // -1 : aucune partie lisible

    bool garder(int k, EntetePartie e, const Octets& contenu);     // écrite à côté puis renommée
    bool charger(int k, EntetePartie& e, Octets& contenu) const;
    bool effacer(int k);
    const std::string& erreur() const { return erreur_; }
    std::string chemin(int k) const;

private:
    std::string dossier_, erreur_;
    EntetePartie entetes_[NOMBRE];
};

// Contenu d'une partie : les variables du jeu et les points, comme dans partie.bin.
Octets emballer(Monde& m);
bool deballer(Monde& m, Vue v);                // ne change rien si le contenu est refusé
int chapitre(Monde& m);                        // 1 à 17, d'après la liste de tâches des scripts ; 0 si inconnu

}  // namespace sm2
