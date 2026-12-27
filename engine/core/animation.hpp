// Squelettes (.t02) et animations (.t01) : décompression des codecs « NAL », pose des os.
#pragma once
#include "base.hpp"

namespace sm2 {

struct Quat { float x = 0, y = 0, z = 0, w = 1; };
Quat produit(Quat a, Quat b);
Quat melange(Quat a, Quat b, float k);   // interpolation normalisée, plus court chemin
M4 matrice(Quat q, V3 t);                 // vecteurs lignes
M4 operator*(const M4& a, const M4& b);   // d'abord a, puis b
M4 inverse_rigide(const M4& m);

struct Squelette {
    enum Codec { INCONNU, POSITION_ORIENTATION, TRAJECTOIRE, QUATERNION, MEMBRE, REEL1, REEL3, SIGNAL, COMPTEUR };
    struct Os { std::string nom; int genre = 0, parent = -1; V3 decalage; };
    struct Groupe { Codec codec; int premier, nombre, decalage; };   // décalage en réels dans la trame
    struct Membre { int haut, bas, bout, decalage; float l1 = 0, l2 = 0; int axe = 1; float sens = 1; };

    std::string nom;
    std::vector<Os> os;
    std::vector<int> ordre;                 // parents d'abord
    std::vector<int> os_du_canal;
    std::vector<int> rotation;              // par os : place de sa rotation dans la trame, -1 si aucune
    std::vector<Groupe> groupes;
    std::vector<Membre> membres;            // bras et jambes : haut, bas et bout réglés ensemble
    std::vector<float> constantes;          // échelles par canal
    std::vector<float> repos;               // trame par défaut
    int canaux = 0, bassin = 0;             // place du bassin (rotation puis position)
    int trajectoire = -1;

    bool lire(Vue fichier);
    // Matrices de liaison du modèle : fixe la longueur des membres pilotés et leur axe de pliure.
    // Rend l'os du squelette correspondant à chaque os du modèle (vide si les deux ne vont pas ensemble).
    std::vector<int> relier(const std::vector<M4>& liaison);
    void poser(const float* trame, std::vector<M4>& monde) const;
    void melanger(const float* a, const float* b, float k, float* sortie) const;
    int trouver(const std::string& nom) const;
};

struct Animation {
    std::string nom, squelette;
    float duree = 0, ips = 30;
    int images = 0, pas = 0;                // pas : réels par trame
    std::vector<uint32_t> presents;
    std::vector<float> trames;              // images x pas
    int octets_lus = 0, octets_blocs = 0;   // contrôle : tout ce qui est compressé doit être consommé
    int groupes_lus = 0, groupes_exacts = 0;
    // Signaux : instants (secondes) rangés par canal ; la caméra des scènes y note ses coupes et les vibrations.
    struct Signal { int canal; float t; };
    std::vector<Signal> signaux;
    std::string erreur;

    bool lire(Vue fichier, const Squelette& s);                   // un fichier .t01
    bool lire_corps(Vue f, size_t a, const Squelette& s);         // l'animation seule, à la place `a` (scènes : plusieurs par fichier)
    bool present(int canal) const { return size_t(canal >> 5) < presents.size() && (presents[canal >> 5] >> (canal & 31) & 1); }
    const float* image(int i) const { return &trames[size_t(i) * size_t(pas)]; }
    // Trame au temps t (secondes) ; boucle : la dernière image rejoint la première.
    void echantillon(const Squelette& s, float t, bool boucle, float* sortie) const;
};

}  // namespace sm2
