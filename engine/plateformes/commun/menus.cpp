#include "menus.hpp"
#include <algorithm>
#include <cstdio>
#include <ctime>

namespace sm2 {

bool Menus::preparer(const std::string& chemin, Archive& a, Monde* monde, const std::vector<Emprise>& quartiers) {
    chemin_ = chemin;
    monde_ = monde;
    if (monde_) {
        depart_ = emballer(*monde_);           // avant toute reprise
        ecrans.texte = [this](int n) { return monde_->texte(n - 214); };          // les scripts comptent à partir de l'histoire
    }
    for (const Emprise& e : quartiers) if (e.nom != "HORIZON") quartiers_.push_back(e.nom);
    ecrans.reglages.lire(dossier_ + "reglages.txt");
    parties.relire();
    copier();
    const bool tout = rendu_.preparer(a);
    if (plan_.lire(dossier_ + "plan.bin")) { rendu_.carte(plan_); ecrans.borner_carte(plan_.x0, plan_.z0, plan_.x1, plan_.z1); plan_pret_ = true; }
    return tout;
}

void Menus::appliquer(Melangeur* son, Bruiteur*) const {
    const auto niveau = [](int n) { return float(n * n) / 100; };                  // l'oreille entend en puissance
    if (son) { son->musique = niveau(reglages().musique); son->effets = niveau(reglages().effets); }
}

void Menus::pause(const EntetePartie& ici, const std::string& lieu, const std::string& heure, bool visite) {
    if (a_ecrire_) { a_ecrire_ = false; ecrans.reglages.ecrire(dossier_ + "reglages.txt"); }
    cache_jeu_ = false;
    InfosJeu& i = ecrans.infos;
    i = InfosJeu();
    i.temps = temps;
    i.lieu = lieu; i.heure = heure; i.visite = visite;
    i.carte_x = ici.ou.x; i.carte_z = ici.ou.z;
    if (monde_) {
        using M = Monde;
        i.points = monde_->points;
        i.chapitre = chapitre(*monde_);
        i.defi = monde_->defi_en_cours();
        i.mission = monde_->en_mission() && monde_->prochaine_mission() > 1; i.essai = monde_->mission_a_l_essai();
        if (monde_->histoire_active) i.objectifs.push_back("CHAPITRE " + std::to_string(monde_->chapitre()));
        const std::string o = monde_->objectif();
        for (size_t d = 0; d < o.size();) { const size_t f = std::min(o.find('\n', d), o.size()); i.objectifs.push_back(o.substr(d, f - d)); d = f + 1; }
        if (!monde_->consigne.empty()) i.objectifs.push_back(monde_->consigne);
        auto compte = [&](const char* nom, int n, int sur) { i.etat.push_back({nom, std::to_string(n) + "/" + std::to_string(sur)}); };
        i.etat.push_back({"POINTS HEROS", std::to_string(monde_->points)});
        compte("GRATTE-CIEL", monde_->jetons(M::GRATTE_CIEL), 150);
        compte("BALISES", monde_->jetons(M::BOUEE), 130);
        compte("SECRETS", monde_->jetons(M::SECRET), 75);
        compte("PHOTOS", monde_->jetons(M::PHOTO), 5);
        compte("DEFIS REUSSIS", monde_->defis_battus(1), M::DEFIS);
        compte("RECORDS", monde_->defis_battus(2), M::DEFIS);
    }
    copier();
    ecrans.pause();
}

void Menus::bilan(float temps, int gain) {
    cache_jeu_ = false;
    ecrans.infos = InfosJeu();
    ecrans.infos.bilan_temps = temps;
    ecrans.infos.bilan_gain = gain;
    ecrans.bilan();
}

void Menus::magasin(int choix) {
    if (!monde_) return;
    Magasin& g = monde_->magasin;
    g.demande = false;
    cache_jeu_ = false;
    ecrans.infos = InfosJeu();
    ecrans.infos.points = monde_->points;
    offres_ = g.au_comptoir();
    for (int k : offres_) {
        const Magasin::Article& a = g.articles()[size_t(k)];
        ecrans.infos.offres.push_back({monde_->texte(a.nom), monde_->texte(a.details), g.prix(k), g.etat(k), a.pret});
    }
    // Les images des articles sont dans une petite salle à part, la même derrière chaque magasin.
    if (vitrine_.ressources.empty() && (archive_.existe("CITY") || archive_.ouvrir(chemin_))) archive_.charger("F49I05", vitrine_);
    montre_ = -1;
    ecrans.comptoir(choix);
}

bool Menus::garder(int k, const EntetePartie& ici) {
    if (!monde_) return false;
    EntetePartie e = ici;
    e.nom = ecrans.nom_partie;
    e.points = monde_->points;
    e.chapitre = chapitre(*monde_);
    e.temps = temps;
    e.date = int64_t(std::time(nullptr));
    const bool ok = parties.garder(k, e, emballer(*monde_));
    if (ok) { monde_->a_garder = false; courant = k; }
    copier();
    return ok;
}

bool Menus::charger(EntetePartie& e) {
    Octets c;
    if (monde_ && parties.charger(ecrans.emplacement(), e, c) && deballer(*monde_, c)) { temps = e.temps; ecrans.nom_partie = e.nom; courant = ecrans.emplacement() ? ecrans.emplacement() : parties.libre(); return true; }
    ecrans.message(ecrans.texte ? ecrans.texte(24) : "ECHEC DU CHARGEMENT !", cache_jeu_ ? Ecrans::PRINCIPAL : Ecrans::PAUSE);
    return false;
}

void Menus::neuve() {
    if (monde_ && !depart_.empty()) deballer(*monde_, depart_);
    temps = 0;
    courant = ecrans.emplacement();
    ecrans.reglages.ecrire(dossier_ + "reglages.txt");            // le balancement vient d'être choisi
    if (monde_) garder(courant, EntetePartie());                  // elle existe dès maintenant, à côté des autres
}

Demande Menus::avancer(const Entrees& e, float dt, const EntetePartie& ici, Bruiteur* bruits) {
    // Première ouverture de la carte : les quartiers se posent un à un, puis le plan est gardé.
    if (ecrans.page() == Ecrans::CARTE && !plan_pret_) {
        if (!plan_.total()) { if (archive_.ouvrir(chemin_)) plan_.commencer(quartiers_); else plan_pret_ = true; }
        if (!plan_pret_) {
            const bool encore = plan_.etape(archive_);
            if (!encore || plan_.fait() % 8 == 0) rendu_.carte(plan_);
            if (!encore) { plan_.ecrire(dossier_ + "plan.bin"); ecrans.borner_carte(plan_.x0, plan_.z0, plan_.x1, plan_.z1); plan_pret_ = true; }
        }
    }
    const Demande d = ecrans.avancer(e, dt);
    if (ecrans.bruit() && bruits) bruits->bruit(ecrans.bruit(), 0.7f);
    if (d == Demande::REGLAGES) ecrans.reglages.ecrire(dossier_ + "reglages.txt");
    if (d == Demande::SAUVER) {
        const bool ok = garder(ecrans.emplacement(), ici);
        const std::string s = ecrans.texte ? ecrans.texte(ok ? 19 : 23) : "";
        ecrans.message(!s.empty() ? s : ok ? "SAUVEGARDE REUSSIE" : "ECHEC DE LA SAUVEGARDE !", Ecrans::PAUSE);
    }
    if (d == Demande::EFFACER) {
        if (parties.effacer(ecrans.emplacement())) copier();
        else ecrans.message(ecrans.texte ? ecrans.texte(25) : "ECHEC DE L'EFFACEMENT !", Ecrans::EMPLACEMENTS);
    }
    if (d == Demande::ACHETER) {
        const int k = ecrans.offre();
        if (monde_ && k >= 0 && size_t(k) < offres_.size()) monde_->magasin.acheter(offres_[size_t(k)]);
        magasin(k);
    }
    if (d == Demande::TITRE) cache_jeu_ = true;
    if (!ouvert() && !vitrine_.ressources.empty()) { vitrine_ = Paquet(); rendu_.fournir("ARTICLE", nullptr); }
    return d;
}

void Menus::dessiner(V3 joueur, float cap, const std::vector<ReperCarte>& reperes, int L, int H) {
    ecrans.composer(affiche_);
    if (!ouvert()) return;
    if (ecrans.page() == Ecrans::COMPTOIR && montre_ != ecrans.choix() && size_t(ecrans.choix()) < offres_.size()) {
        montre_ = ecrans.choix();
        const Ressource* r = vitrine_.trouver(monde_->magasin.articles()[size_t(offres_[size_t(montre_)])].image, R_TEXTURE);
        Image im;
        rendu_.fournir("ARTICLE", r && lire_texture(vitrine_.vue(*r), im) == Lecture::OK ? &im : nullptr);
    }
    if (affiche_.carte && !plan_pret_) {
        char s[48];
        std::snprintf(s, sizeof s, "PREPARATION DE LA CARTE %d/%d", plan_.fait(), plan_.total());
        affiche_.libelles.push_back({320, 240, 1.1f, 0, {255, 255, 255, 255}, Affiche::NEUE, s});
    }
    rendu_.dessiner(affiche_, joueur, cap, reperes, L, H);
}

}  // namespace sm2
