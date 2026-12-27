// Relie les écrans au reste du programme : réglages et parties sur la carte mémoire, plan de la ville, infos du jeu, dessin.
// Le programme n'a plus qu'à donner les boutons et à faire ce qui est demandé.
#pragma once
#include "../../core/bruiteur.hpp"
#include "../../core/monde.hpp"
#include "../../core/visite.hpp"
#include "ecrans_rendu.hpp"

namespace sm2 {

class Menus {
public:
    explicit Menus(std::string dossier) : parties(dossier), dossier_(std::move(dossier)) {}

    Ecrans ecrans;
    Sauvegardes parties;
    double temps = 0;                          // secondes jouées dans la partie en cours

    // `monde` peut être sans scripts ; `chemin` : AMALGA.PAK, rouvert à part car le fil de chargement lit le sien.
    bool preparer(const std::string& chemin, Archive& a, Monde* monde, const std::vector<Emprise>& quartiers);

    bool ouvert() const { return !ecrans.jeu(); }
    bool plein() const { return ouvert() && (cache_jeu_ || ecrans.page() == Ecrans::CARTE); }       // rien du jeu ne se voit : inutile de le dessiner
    const Reglages& reglages() const { return ecrans.reglages; }
    // Un réglage changé en plein jeu : la carte mémoire attendra la prochaine pause.
    void basculer(bool Reglages::* lequel) { ecrans.reglages.*lequel = !(ecrans.reglages.*lequel); a_ecrire_ = true; }
    void appliquer(Melangeur* son, Bruiteur* bruits) const;     // volumes

    // À appeler à chaque image tant que ouvert(). Les réglages, les sauvegardes et la carte sont traités ici ;
    // le reste est rendu. SAUVER : l'appelant remplit `ici` (place, heure) avant l'appel, la partie est déjà écrite au retour.
    Demande avancer(const Entrees& e, float dt, const EntetePartie& ici, Bruiteur* bruits);
    void pause(const EntetePartie& ici, const std::string& lieu, const std::string& heure, bool visite);
    void bilan(float temps, int gain);
    void magasin(int choix = 0);                                 // ouvre le comptoir demandé par monde->magasin ; les achats se font ici
    void titre() { cache_jeu_ = true; parties.relire(); copier(); ecrans.titre(); }
    void demarrer() { cache_jeu_ = true; parties.relire(); copier(); ecrans.demarrer(); }

    // Partie choisie par CHARGER ; faux : illisible, un message s'affiche. NOUVELLE : `neuve()` rend les variables du départ.
    bool charger(EntetePartie& e);
    void neuve();
    int courant = 0;                                            // l'emplacement de la partie en cours, où elle se garde d'elle-même
    bool garder(int k, const EntetePartie& ici);                // k = Sauvegardes::AUTO pour l'automatique
    void attendre(float part, int L, int H) { Affiche a; ecrans.attendre(a, part); rendu_.dessiner(a, V3(), 0, {}, L, H); }      // écran de chargement
    void dessiner(V3 joueur, float cap, const std::vector<ReperCarte>& reperes, int L, int H);
    int appels() const { return rendu_.appels; }

private:
    bool a_ecrire_ = false;
    void copier() { for (int k = 0; k < Sauvegardes::NOMBRE; k++) ecrans.parties[k] = parties.entete(k); }
    std::string dossier_, chemin_;
    Monde* monde_ = nullptr;
    EcransRendu rendu_;
    PlanVille plan_;
    Archive archive_;                          // ouverte seulement pour bâtir le plan, la première fois
    std::vector<std::string> quartiers_;
    Octets depart_;                            // variables d'une partie neuve
    Affiche affiche_;
    Paquet vitrine_;                           // images des articles, le temps du magasin
    std::vector<int> offres_;                  // articles montrés
    int montre_ = -1;
    bool cache_jeu_ = false, plan_pret_ = false;
};

}  // namespace sm2
