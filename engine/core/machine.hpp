// Machine qui exécute les scripts du jeu : une pile par fil, des nombres en flottants, des signaux.
// Règles relevées dans l'interpréteur du jeu (0x00422764 de l'exécutable européen). Les fonctions natives appelées par les scripts
// sont fournies par le moteur ; celles qui manquent prennent et laissent ce qu'il faut sur la pile, et rendent zéro.
#pragma once
#include "script.hpp"
#include <map>
#include <memory>
#include <unordered_map>

namespace sm2 {

struct Programme {
    CodeScript code;
    std::vector<Octets> statiques;                       // un bloc par objet
    std::vector<uint32_t> textes;                        // numéros dans la machine
};

struct Fil {
    static constexpr int PILE = 1024;
    std::shared_ptr<Programme> prog;
    uint32_t numero = 0, parent = 0, instance = 0;       // instance : 0 pour l'objet global
    uint16_t objet = 0, fonction = 0;
    uint32_t pc = 0;
    std::vector<uint32_t> retours;
    alignas(4) uint8_t pile[PILE] = {};
    int sp = 0;
    bool reprise = false, mort = false;                  // reprise : la fonction native en cours est rappelée
    bool condamne = false;                               // un parent vient d'être arrêté par lui : il finit son image
    float compte = 0;                                    // à l'usage de la fonction native en cours
    // Pour les fonctions natives.
    uint32_t prendre() { sp -= 4; uint32_t v; std::memcpy(&v, pile + sp, 4); return v; }
    float nombre() { sp -= 4; float v; std::memcpy(&v, pile + sp, 4); return v; }
    V3 vecteur() { V3 v; v.z = nombre(); v.y = nombre(); v.x = nombre(); return v; }
    void laisser(uint32_t v) { std::memcpy(pile + sp, &v, 4); sp += 4; }
    void laisser(float v) { std::memcpy(pile + sp, &v, 4); sp += 4; }
    void laisser(V3 v) { laisser(v.x); laisser(v.y); laisser(v.z); }
};

class Machine {
public:
    // Rend faux pour être rappelée à l'image suivante, avec les mêmes arguments.
    using Native = bool (*)(Machine&, Fil&, void* monde);
    explicit Machine(void* monde = nullptr);

    void native(int classe, int numero, Native n) { natives_[uint32_t(classe) << 16 | uint32_t(numero)] = n; }
    // Installe un script : ses variables, ses instances, puis ses constructeurs, qui tourneront au prochain avancer().
    // `endormi` : ni instances ni constructeur ; on n'y prend que des fonctions, par lancer() ou derouler().
    bool charger(const std::string& nom, Vue v, bool endormi = false);
    void decharger(const std::string& nom);
    bool charge(const std::string& nom) const { return programmes_.count(nom) != 0; }
    void avancer(float dt);
    float dt = 0;
    // Attache un objet d'un script à une entité du jeu : construit une instance avec `mots` pour arguments. Rend 0 si l'objet manque.
    uint32_t instancier(const std::string& script, const std::string& objet, const std::vector<uint32_t>& mots);
    // Appelle une méthode d'une instance, comme « frame_advance( ». Faux si elle manque.
    bool appeler(uint32_t instance, const std::string& debut, const std::vector<uint32_t>& mots = {});
    // La même, jouée tout de suite jusqu'au bout ; `rendu` : ce qu'elle laisse. Faux si elle n'existe pas ou veut attendre.
    bool demander(uint32_t instance, const std::string& debut, const std::vector<uint32_t>& mots, uint32_t& rendu);
    void desabonner(uint32_t objet, const std::string& signature);      // retire « show_hint() » des abonnés d'un objet
    void detruire(uint32_t instance);                     // arrête ses fils et leurs enfants, retire ses abonnements

    // Un signal du jeu : « trigger::ENTER » sur un objet. Lance les fonctions qui l'attendent.
    bool signaler(uint32_t objet, const std::string& signal);
    bool ecoute(uint32_t objet, const std::string& signal) const { auto t = index_textes_.find(signal); return t != index_textes_.end() && abonnes_.count({objet, t->second}); }
    void oublier(uint32_t objet);                         // l'objet n'existe plus : ses abonnements non plus
    // Des nombres rangés dans les variables fixes de l'objet global d'un script, à `octet` ; faux s'il n'est pas chargé.
    bool statique(const std::string& script, size_t octet, float* v, size_t n) const;
    // Lance une fonction de l'objet global d'un script, comme « start_mission() » ; `mots` : arguments déjà en place.
    bool lancer(const std::string& script, const std::string& debut, const std::vector<uint32_t>& mots = {});
    // Pareil, mais jusqu'au bout et tout de suite ; hors de avancer(). Une fonction qui attend finira aux images suivantes.
    bool derouler(const std::string& script, const std::string& debut, const std::vector<uint32_t>& mots = {});

    const std::string& texte(uint32_t n) const;
    uint32_t ecrire(std::string s);                       // texte gardé pour toujours ; même numéro pour le même texte
    Octets& partage(int genre) { return partages_[genre & 1]; }      // 0 : variables communes, 1 : variables de la partie
    float partagee(int genre, uint32_t place) const { return Vue(partages_[genre & 1]).f32(place); }

    int fils_nommes(const std::string& fonction) const;                      // « step_into_bugle() » : combien de fils jouent une fonction de ce nom
    std::vector<std::string> attentes(const std::string& script) const;         // pour les contrôles : où chaque fil d'un script est arrêté
    size_t nombre_fils() const { return fils_.size(); }
    size_t nombre_instances() const { return instances_.size(); }
    std::map<uint32_t, uint32_t> manquantes;              // fonctions natives appelées sans être fournies : nombre d'appels
    uint32_t fautes = 0;                                  // fils arrêtés pour une pile ou une adresse hors limites
    std::string derniere_faute;
    uint64_t executees = 0;

private:
    struct Instance { std::shared_ptr<Programme> prog; uint16_t objet = 0; Octets donnees; };
    struct Abonnement {
        std::shared_ptr<Programme> prog;
        uint32_t instance = 0;
        uint16_t objet = 0, fonction = 0;
        Octets arguments;
        bool unique = false;
        std::shared_ptr<bool> fait;                       // commun aux deux signaux d'un « ou »
    };
    struct Adresse { uint8_t* d = nullptr; size_t n = 0; };
    enum : uint32_t { TEXTE = 0x10000000, PROVISOIRE = 0x18000000, INSTANCE = 0x20000000, SIGNAL = 0x40000000 };

    Fil& nouveau_fil(std::shared_ptr<Programme> p, uint16_t objet, uint16_t fonction, uint32_t instance, uint32_t parent);
    bool executer(Fil& f);                                // une instruction ; faux : le fil rend la main
    bool faute(Fil& f, const char* quoi);
    void copier(Fil& vers, Fil& de, uint32_t n);
    void tuer(uint32_t instance, const Programme& p, uint16_t objet, uint16_t fonction, bool enfants, Fil* soi = nullptr);
    void abonner(Fil& f, uint32_t signal, uint32_t instance, uint16_t objet, uint16_t fonction, uint32_t arguments, bool unique);
    uint32_t provisoire(int place, std::string s);
    Adresse adresse(Fil& f, const CodeScript::Instruction& i);

    void* monde_;
    std::unordered_map<uint32_t, Native> natives_;
    std::map<std::string, std::shared_ptr<Programme>> programmes_;
    std::vector<std::unique_ptr<Fil>> fils_;
    std::unordered_map<uint32_t, Instance> instances_;
    std::vector<std::string> textes_;
    std::unordered_map<std::string, uint32_t> index_textes_;
    std::string provisoires_[16];
    struct Signal { std::vector<std::pair<uint32_t, uint32_t>> de; };        // (objet, texte du signal), un ou deux
    std::vector<Signal> signaux_;
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> index_signaux_;
    std::map<std::pair<uint32_t, uint32_t>, std::vector<Abonnement>> abonnes_;
    Octets partages_[2];
    uint32_t prochain_fil_ = 1, prochaine_instance_ = 1;
    // Case de tableau en attente (opération 54), et argument de l'opération précédente (56 et 53).
    bool case_ = false;
    float indice_ = 0;
    uint32_t pas_ = 0;
    CodeScript::Instruction avant_;
};

}  // namespace sm2
