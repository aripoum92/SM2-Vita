// La tenue du héros : Spider-Man, Peter Parker ou Spider-Man sans masque. Le modèle change, les gestes restent ceux du héros.
#pragma once
#include "personnage.hpp"
#include <atomic>

namespace sm2 {

class Costume {
public:
    // Boucle principale, à chaque image. `nom` vient des scripts ; vide ou « spiderman » : la tenue de base. Vrai si elle vient de changer.
    bool vouloir(const std::string& nom) {
        const std::string n = majuscules(nom) == "SPIDERMAN" ? "" : majuscules(nom);
        const int e = etat_.load(std::memory_order_acquire);
        bool change = false;
        if (e == PRET) {
            change = bool(neuf_) && voulu_ == n;
            if (change) { tenue_ = std::move(neuf_); portee_ = voulu_; }
            else if (!neuf_) refuse_ = voulu_;
            neuf_.reset();
            etat_.store(LIBRE, std::memory_order_release);
        } else if (e == LIBRE && n != portee_ && (n.empty() || n != refuse_)) {      // la tenue de base n'est jamais refusée
            if (n.empty()) { tenue_.reset(); portee_.clear(); return true; }
            voulu_ = n;
            etat_.store(DEMANDE, std::memory_order_release);
        }
        return change;
    }
    // Les gestes que des scripts demandent au héros hors du paquet commun. Vrai une fois, quand ils viennent d'arriver.
    bool gestes_prets(Personnage& heros) {
        if (!gestes_prets_.load(std::memory_order_acquire) || !gestes_) return false;
        heros.apprendre(gestes_->toutes());
        gestes_.reset();
        return true;
    }
    // Fil de chargement.
    void etape(Archive& a) {
        if (!gestes_prets_.load(std::memory_order_relaxed)) {
            static const struct { const char* paquet; std::vector<std::string> noms; } L[] = {
                {"PK_STORY_05", {"SM2PPTALK01", "SM2PPTALK02", "SM2PPTALK03"}}, {"PK_SH_PURSE_SNATCH_00", {"SM2RCTCIVSFETCH", "SM2RCTCIVFSMHUG"}},
                {"PK_STORY_13", {"SM2BRENT"}}, {"PK_STORY_29", {"SM2NOWAIT"}}, {"PK_STORY_05B", {"SM2LOOKBACK"}}};
            if (!gestes_) { gestes_ = std::make_unique<Personnage>(); if (!gestes_->charger(a, "PETER_PARKER", "PETER", "spiderman")) lus_ = 5; }
            if (lus_ < 5) { gestes_->prendre_animations(a, L[lus_].paquet, L[lus_].noms); lus_++; return; }
            gestes_prets_.store(true, std::memory_order_release);
        }
        if (etat_.load(std::memory_order_acquire) != DEMANDE) return;
        auto p = std::make_unique<Personnage>();
        if (p->charger(a, voulu_, voulu_ == "PETER_PARKER" ? "PETER" : voulu_, "spiderman")) neuf_ = std::move(p);
        etat_.store(PRET, std::memory_order_release);
    }
    Personnage& sur(Personnage& heros) { return tenue_ ? *tenue_ : heros; }

private:
    enum { LIBRE, DEMANDE, PRET };
    std::atomic<int> etat_{LIBRE};
    std::string voulu_, portee_, refuse_;
    std::unique_ptr<Personnage> tenue_, neuf_, gestes_;
    std::atomic<bool> gestes_prets_{false};
    int lus_ = 0;
};

}  // namespace sm2
