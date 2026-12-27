// Objets du fichier de placement : étiquettes, et objets composés (devantures, accès aux toits, grands bâtiments).
#pragma once
#include "base.hpp"

namespace sm2 {

struct Etiquette {
    size_t p = 0;                       // adresse dans la ressource
    std::string nom;
    uint32_t drapeaux = 0, genre = 0;
    bool partie() const { return genre & 0x40000000; }        // appartient à l'objet composé qui précède
    bool visible() const { return drapeaux & 0x200; }         // sinon : forme de collision, ou variante d'une mission
};
std::vector<Etiquette> lire_etiquettes(Vue v, bool os = false);          // `os` : accepte aussi les noms d'os (« BIP01 L HAND », « DF »)

struct Partie {
    std::string nom, modele;            // modèle suivi de son numéro sur trois chiffres ; vide : repère ou déclencheur
    M4 pose, locale;                    // dans la ville ; dans l'objet
    bool visible = false;
    int porteur = -1;                   // la partie qui l'emporte quand elle bouge (hypothèse : drapeau 0x4000, vu sur l'anneau de XG05)
    int sorte = -1;                     // 0 déclencheur, 3 modèle, 0x12 repère, 0x14 et 0x15 accroches, 0x17 particules ; -1 : inconnue
    Boite zone;                         // déclencheur : son volume, dans son propre repère
};
struct Compose {
    std::string nom, classe;            // classe : le script qui l'anime (« DOOR_MEGA »)
    float nombres[8] = {};              // SD_NUM_0 à SD_NUM_7, les réglages que ce script relit
    M4 pose;
    bool visible = false;
    std::vector<Partie> parties;
};
// Lit l'objet composé dont l'étiquette est e[i]. Une copie ne répète pas les modèles : elle reprend ceux d'`original`,
// le dernier objet complet de la même famille. Rend false si l'objet n'est pas composé ou s'il est illisible.
bool lire_compose(Vue v, const std::vector<Etiquette>& e, size_t i, const Compose* original, Compose& c);

M4 composer(const M4& locale, const M4& monde);               // point * locale * monde

}  // namespace sm2
