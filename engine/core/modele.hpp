// Modèles PS2M : maillages découpés par matière, relus depuis les paquets destinés à la puce VU1.
#pragma once
#include <map>
#include "base.hpp"

namespace sm2 {

struct Sommet {
    V3 p, n;
    float u = 0, v = 0;
    uint8_t c[4] = {128, 128, 128, 128};   // 128 = intensité du fichier
};

struct Attaches { uint8_t os[4] = {0, 0, 0, 0}, poids[4] = {0, 0, 0, 0}; };   // poids : 248 = 1

struct Morceau {
    std::string sous_modele, matiere, programme, texture;
    uint8_t fusion = 2, moment = 0;        // smtranslucent : 2 posé par-dessus, 3 lumière ajoutée, 4 assombrit ; 1 de jour seulement, 2 de nuit seulement
    uint32_t genre = 0;        // numéro de genre de la matière
    int liste = -1;            // rang parmi les matières à liste d'images (« _ifl »), -1 sinon
    float teinte[3] = {1, 1, 1};   // matière sans texture : couleur unie
    V3 centre;
    float rayon = 0;
    int echelle = 1;           // unités par mètre retenues pour les positions
    bool normales = false;
    std::vector<Sommet> sommets;
    std::vector<uint32_t> indices;
    std::vector<uint8_t> palette;      // os utilisés par ce maillage
    std::vector<Attaches> attaches;    // une par sommet pour les personnages, sinon vide
    // Les façons différentes d'être tiré, et celle de chaque sommet (0xFFFF : aucun os) : l'habillage ne mélange chaque matrice qu'une fois.
    std::vector<Attaches> facons;
    std::vector<uint16_t> facon;
    void ranger_facons() {
        std::map<uint64_t, uint16_t> vues;
        facons.clear();
        facon.assign(attaches.size(), uint16_t(0xFFFF));
        for (size_t i = 0; i < attaches.size(); i++) {
            Attaches t = attaches[i];
            uint64_t cle = 0;
            for (int c = 0; c < 4; c++) { if (!t.poids[c]) t.os[c] = 0; cle = cle << 16 | uint64_t(t.os[c]) << 8 | t.poids[c]; }
            if (!cle) continue;
            const auto v = vues.insert({cle, uint16_t(facons.size())});
            if (v.second) facons.push_back(t);
            facon[i] = v.first->second;
        }
    }
};

struct Modele {
    std::string nom;
    std::vector<Morceau> morceaux;
    std::vector<M4> liaison;           // pose de repos de chaque os (personnages)
    int programmes_inconnus = 0;
};

bool lire_modele(const std::string& nom, Vue fichier, Modele& m);

}  // namespace sm2
