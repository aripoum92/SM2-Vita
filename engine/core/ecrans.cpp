#include "ecrans.hpp"
#include "garde_robe.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sm2 {

namespace {
const uint8_t JAUNE[4] = {230, 208, 63, 255}, GRIS[4] = {180, 180, 180, 255}, ETEINT[4] = {96, 100, 108, 255}, BLANC[4] = {255, 255, 255, 255}, BLEU[4] = {153, 166, 194, 255};
constexpr uint32_t SENS = B_HAUT | B_BAS | B_GAUCHE | B_DROITE;
constexpr float DEBUT_REPETE = 0.4f, REPETE = 0.11f, LEGAL_DUREE = 6, LEGAL_MIN = 0.7f, DEMO_APRES = 45;
constexpr float PRES = 120, LOIN = 2600;

// Codes des lignes ; ceux des emplacements sont 0 à 3.
enum { NOUVELLE = 10, CONTINUER, CHARGER, OPTIONS_, VISITE, QUITTER_, REPRENDRE_, CARTE_, OBJECTIFS, ETAT_, SAUVER_, ABANDON, REESSAI, PASSER_, LIEU_, HEURE_, VERS_TITRE,
       MUSIQUE, EFFETS, CADENCE, HAUT_BAS, COTES, AIDE, MESURES, FACILE, COSTUMES_, PREMIER_COSTUME = 200 };
const Ecrans::Page ONGLETS[] = {Ecrans::PAUSE, Ecrans::CARTE, Ecrans::MISSIONS, Ecrans::STATUT, Ecrans::OPTIONS, Ecrans::EMPLACEMENTS};
constexpr int NB_ONGLETS = 6;

std::string nombre(int n) {                    // 12 500
    std::string s = std::to_string(std::abs(n));
    for (int i = int(s.size()) - 3; i > 0; i -= 3) s.insert(size_t(i), " ");
    return n < 0 ? "-" + s : s;
}

// Lignes d'au plus `n` lettres, coupées aux espaces ; « \n » écrit en toutes lettres ou vrai retour : ligne suivante.
std::vector<std::string> couper(const std::string& s, size_t n) {
    std::vector<std::string> l(1);
    std::string mot;
    auto poser = [&] {
        if (mot.empty()) return;
        if (!l.back().empty() && l.back().size() + 1 + mot.size() > n) l.emplace_back();
        l.back() += (l.back().empty() ? "" : " ") + mot;
        mot.clear();
    };
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { poser(); l.emplace_back(); i++; }
        else if (s[i] == '\n') { poser(); l.emplace_back(); }
        else if (s[i] == ' ') poser();
        else mot += s[i];
    }
    poser();
    return l;
}
}  // namespace

bool Reglages::lire(const std::string& chemin) {
    FILE* f = std::fopen(chemin.c_str(), "r");
    if (!f) return false;
    char s[96], nom[33];
    int v;
    while (std::fgets(s, sizeof s, f)) {
        if (std::sscanf(s, "%32[a-z_]=%d", nom, &v) != 2) continue;
        const std::string n = nom;
        if (n == "musique" && v >= 0 && v <= 10) musique = v;
        if (n == "effets" && v >= 0 && v <= 10) effets = v;
        if (n == "cadence" && (v == 30 || v == 60)) cadence = v;
        if (n == "inverser_haut_bas") inverser_haut_bas = v == 1;
        if (n == "inverser_cotes") inverser_cotes = v == 1;
        if (n == "aide") aide = v != 0;
        if (n == "costume" && v >= 0 && v < NB_TENUES) costume = v;
        if (n == "mesures") mesures = v != 0;
        if (n == "balancement_facile") balancement_facile = v != 0;
    }
    std::fclose(f);
    return true;
}

bool Reglages::ecrire(const std::string& chemin) const {
    FILE* f = std::fopen(chemin.c_str(), "w");
    if (!f) return false;
    const bool ok = std::fprintf(f, "musique=%d\neffets=%d\ncadence=%d\ninverser_haut_bas=%d\ninverser_cotes=%d\naide=%d\nmesures=%d\nbalancement_facile=%d\ncostume=%d\n", musique, effets, cadence, inverser_haut_bas, inverser_cotes, aide, mesures, balancement_facile, costume) > 0;
    return !std::fclose(f) && ok;
}

std::string Ecrans::duree(double s) {
    const long n = long(std::max(0.0, std::min(s, 3.6e7)));
    char t[32];
    std::snprintf(t, sizeof t, "%ld:%02ld:%02ld", n / 3600, n / 60 % 60, n % 60);
    return t;
}

std::string Ecrans::t(int n, const char* secours) const {
    std::string s = texte ? texte(n) : "";
    if (s.empty()) return secours;
    if (const size_t i = s.find('%'); i != std::string::npos && !std::strchr(secours, '%')) return secours;     // un modèle inattendu ne s'affiche pas tel quel
    return s;
}

void Ecrans::aller(Page p, int choix) {
    page_ = p;
    choix_ = choix;
    tenu_ = 0; inactif_ = 0;
    const std::vector<Ligne> l = lignes();     // la première ligne qu'on peut choisir
    for (size_t i = 0; i < l.size(); i++) {
        const size_t k = (size_t(choix) + i) % l.size();
        if (l[k].actif) { choix_ = int(k); break; }
    }
    if (p == CARTE) { carte_x_ = infos.carte_x; carte_z_ = infos.carte_z; portee_ = 700; }
}

void Ecrans::demarrer() { en_jeu_ = false; temps_ = 0; avant_ = 0xFFFFFFFF; aller(LEGAL); }
void Ecrans::titre() { en_jeu_ = false; temps_ = 0; avant_ = 0xFFFFFFFF; aller(TITRE); }
void Ecrans::liste() { aller(MISSIONS); }
void Ecrans::pause() { en_jeu_ = true; avant_ = 0xFFFFFFFF; bruit_ = nullptr; aller(PAUSE); }
void Ecrans::comptoir(int k) { en_jeu_ = true; avant_ = 0xFFFFFFFF; bruit_ = nullptr; offre_ = k; aller(COMPTOIR, k); }
void Ecrans::fermer() { en_jeu_ = true; page_ = JEU; avant_ = 0xFFFFFFFF; }
void Ecrans::message(const std::string& s, Page apres) { phrase_ = s; aller(MESSAGE); apres_ = apres; }
void Ecrans::demander(const std::string& s, Demande d, Page non) { phrase_ = s; question_ = d; page_non_ = non; aller(QUESTION, 1); }

void Ecrans::refuser() { aller(page_non_, page_non_ == EMPLACEMENTS ? emplacement_ : page_non_ == COMPTOIR ? offre_ : 0); }

std::vector<Ecrans::Ligne> Ecrans::lignes() const {
    std::vector<Ligne> l;
    auto n = [&](const std::string& nom, int code, bool actif = true, const std::string& valeur = "", int niveau = -1) { l.push_back({nom, valeur, code, actif, niveau}); };
    int derniere = 0;                          // sans partie, ni « continuer » ni « charger »
    for (const EntetePartie& e : parties) derniere += e.etat == EntetePartie::PRETE;
    const std::string oui = t(181, "ON"), non = t(182, "OFF");
    switch (page_) {
    case PRINCIPAL:
        if (derniere) n("CONTINUER", CONTINUER);
        n(t(173, "NOUVELLE PARTIE"), NOUVELLE);
        n(t(172, "CHARGER"), CHARGER, derniere > 0);
        n("COSTUMES", COSTUMES_);
        n(t(163, "OPTIONS"), OPTIONS_);
        n("VISITE LIBRE", VISITE);
        n("QUITTER", QUITTER_);
        break;
    case PAUSE:
        n(t(3, "REPRENDRE"), REPRENDRE_);
        if (infos.defi) n("ABANDONNER LE DEFI", ABANDON);
        if (infos.mission) n(t(39, "REESSAYER MISSION"), REESSAI);
        if (infos.essai) n("PASSER LA MISSION", PASSER_);
        n(t(165, "CARTE"), CARTE_);
        n(t(164, "MISSIONS"), OBJECTIFS);
        n(t(167, "STATUT"), ETAT_);
        n("COSTUMES", COSTUMES_, true, tenue(reglages.costume).nom);
        n(t(163, "OPTIONS"), OPTIONS_);
        n(t(171, "SAUVEGARDER"), SAUVER_);
        n(infos.visite ? "JOUER SPIDER-MAN" : "VISITE LIBRE", VISITE);
        n("CHANGER DE LIEU", LIEU_, !infos.defi, infos.lieu);
        n("CHANGER L'HEURE", HEURE_, !infos.defi, infos.heure);
        n("RETOUR AU TITRE", VERS_TITRE);
        break;
    case COSTUMES:
        for (int k = 0; k < NB_TENUES; k++) n(tenue(k).nom, PREMIER_COSTUME + k, true, k == reglages.costume ? "PORTE" : "");
        break;
    case OPTIONS:
        n(t(179, "MUSIQUE"), MUSIQUE, true, "", reglages.musique);
        n(t(178, "AUDIO JEU"), EFFETS, true, "", reglages.effets);
        n("IMAGES PAR SECONDE", CADENCE, true, reglages.cadence == 60 ? "60 AU PLUS" : "30, REGULIERES");
        n(t(113, "INVERSER CAMERA HAUT/BAS"), HAUT_BAS, true, reglages.inverser_haut_bas ? oui : non);
        n(t(114, "INVERSER CAMERA GCHE/DTE"), COTES, true, reglages.inverser_cotes ? oui : non);
        n(t(115, "BALANCEMENT FACILE"), FACILE, true, reglages.balancement_facile ? oui : non);
        n("RAPPEL DES BOUTONS", AIDE, true, reglages.aide ? oui : non);
        n("IMAGES PAR SECONDE", MESURES, true, reglages.mesures ? oui : non);
        break;
    case EMPLACEMENTS:
        for (int k = 0; k < Sauvegardes::NOMBRE; k++) {
            const EntetePartie& e = parties[k];
            n((k ? std::to_string(k) + ". " + (e.nom.empty() ? "PARTIE" : e.nom) : e.nom.empty() ? "AUTOMATIQUE" : "AUTO. " + e.nom), k, sauver_ ? k != Sauvegardes::AUTO : e.etat == EntetePartie::PRETE);
        }
        break;
    case QUESTION: n(t(36, "OUI"), 1); n(t(37, "NON"), 0); break;
    case MESSAGE: n(t(38, "OK"), 1); break;
    case COMPTOIR:
        for (const InfosJeu::Offre& o : infos.offres)
            n(o.nom, int(l.size()), true, o.etat == 2 ? t(68, "ACHETE") : o.etat == 1 && o.pret ? nombre(o.prix) : "--", o.etat == 1 && o.pret ? (o.prix <= infos.points ? 2 : 1) : 0);
        break;
    default: break;
    }
    return l;
}

void Ecrans::regler(int code, int sens) {
    auto jauge = [&](int& v) { v = std::max(0, std::min(10, v + sens)); };
    if (code == MUSIQUE) jauge(reglages.musique);
    if (code == EFFETS) jauge(reglages.effets);
    if (code == CADENCE) reglages.cadence = 90 - reglages.cadence;
    if (code == HAUT_BAS) reglages.inverser_haut_bas = !reglages.inverser_haut_bas;
    if (code == COTES) reglages.inverser_cotes = !reglages.inverser_cotes;
    if (code == AIDE) reglages.aide = !reglages.aide;
    if (code == MESURES) reglages.mesures = !reglages.mesures;
    if (code == FACILE) reglages.balancement_facile = !reglages.balancement_facile;
    regle_ = true;
    bruit_ = "FX_TOGGLE";
}

Demande Ecrans::valider(int code) {
    const bool perdue = en_jeu_;               // charger ou recommencer efface ce qui n'est pas gardé
    if (page_ == QUESTION) {
        const Demande d = question_;
        if (!code) { refuser(); return Demande::RIEN; }
        if (neuve_ && d == Demande::RIEN) { neuve_ = false; if (nom_.empty()) nom_ = t(30, "JOUEUR 1"); ligne_ = colonne_ = 0; aller(NOM); return Demande::RIEN; }
        if (d == Demande::EFFACER) aller(EMPLACEMENTS, emplacement_);
        if (d == Demande::NOUVELLE || d == Demande::CHARGER) fermer();
        if (d == Demande::TITRE) titre();
        if (d == Demande::SAUVER) aller(EMPLACEMENTS, emplacement_);
        return d;
    }
    if (page_ == MESSAGE) {
        if (apres_ == JEU) fermer(); else aller(apres_);
        return Demande::RIEN;
    }
    if (page_ == EMPLACEMENTS) {
        emplacement_ = code;
        const bool prise = parties[code].etat != EntetePartie::VIDE;
        if (neuve_) { demander(t(146, "ECRASER CE FICHIER SAUVEGARDE ?"), Demande::RIEN, EMPLACEMENTS); return Demande::RIEN; }
        if (sauver_) {
            if (!prise) return Demande::SAUVER;
            demander(t(146, "ECRASER CE FICHIER SAUVEGARDE ?"), Demande::SAUVER, EMPLACEMENTS);
            return Demande::RIEN;
        }
        if (!perdue) { fermer(); return Demande::CHARGER; }
        demander(t(48, "TOUTE PROGRESSION NON SAUVEGARDEE SERA PERDUE EN CHARGEANT UNE NOUVELLE PARTIE. CONTINUER ?"), Demande::CHARGER, EMPLACEMENTS);
        return Demande::RIEN;
    }
    if (page_ == OPTIONS) { regler(code, 1); return Demande::RIEN; }
    if (page_ == COSTUMES) { reglages.costume = code - PREMIER_COSTUME; return Demande::REGLAGES; }
    if (page_ == COMPTOIR) {
        const InfosJeu::Offre& o = infos.offres[size_t(code)];
        if (o.etat != 1 || !o.pret || o.prix > infos.points) { bruit_ = "FX_DONTBUYTHAT"; return Demande::RIEN; }
        offre_ = code;
        demander(t(60, "ACHETER AMELIORATION ?") + "\n" + o.nom + "\n" + nombre(o.prix) + " POINTS", Demande::ACHETER, COMPTOIR);
        return Demande::RIEN;
    }
    switch (code) {
    case NOUVELLE:                             // chaque partie a son emplacement : le premier libre, ou celui que le joueur sacrifie
        emplacement_ = 0;
        for (int k = Sauvegardes::NOMBRE - 1; k > 0; k--) if (parties[k].etat == EntetePartie::VIDE) emplacement_ = k;
        if (!emplacement_) { neuve_ = sauver_ = true; aller(EMPLACEMENTS, 1); break; }
        neuve_ = false;
        if (nom_.empty()) nom_ = t(30, "JOUEUR 1");
        ligne_ = colonne_ = 0;
        aller(NOM);
        break;
    case CONTINUER:
        emplacement_ = 0;
        for (int k = 1; k < Sauvegardes::NOMBRE; k++)
            if (parties[k].etat == EntetePartie::PRETE && (parties[emplacement_].etat != EntetePartie::PRETE || parties[k].numero > parties[emplacement_].numero)) emplacement_ = k;
        fermer();
        return Demande::CHARGER;
    case CHARGER:
        sauver_ = neuve_ = false;
        {
            int recente = 1;                   // on arrive sur la dernière partie jouée
            for (int k = 0; k < Sauvegardes::NOMBRE; k++) if (parties[k].etat == EntetePartie::PRETE && (parties[recente].etat != EntetePartie::PRETE || parties[k].numero > parties[recente].numero)) recente = k;
            aller(EMPLACEMENTS, recente);
        }
        break;
    case SAUVER_: sauver_ = true; neuve_ = false; aller(EMPLACEMENTS, std::max(1, emplacement_)); break;
    case OPTIONS_: aller(OPTIONS); break;
    case COSTUMES_: aller(COSTUMES, reglages.costume); break;
    case CARTE_: aller(CARTE); break;
    case OBJECTIFS: aller(MISSIONS); break;
    case ETAT_: aller(STATUT); break;
    case VISITE: fermer(); return Demande::VISITE_LIBRE;
    case QUITTER_: return Demande::QUITTER;
    case REPRENDRE_: fermer(); return Demande::REPRENDRE;
    case ABANDON: fermer(); return Demande::ABANDONNER;
    case REESSAI: fermer(); return Demande::REESSAYER;
    case PASSER_: fermer(); return Demande::PASSER;
    case LIEU_: fermer(); return Demande::LIEU;
    case HEURE_: return Demande::HEURE;
    case VERS_TITRE: demander(t(50, "VOULEZ-VOUS VRAIMENT CONTINUER SANS SAUVEGARDER ?"), Demande::TITRE, PAUSE); break;
    default: break;
    }
    return Demande::RIEN;
}

namespace {
const char* const TOUCHES[4] = {"ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ0123", "456789-'.!"};
constexpr int LETTRES = 12;
int grande_touche(int colonne) { return colonne * 3 / 10; }        // dernière ligne : espace, retour arrière, entrée
}

// Le clavier du début d'une partie, puis le choix du balancement, dans l'ordre du jeu.
Demande Ecrans::saisir(uint32_t appuis) {
    if (page_ == BALANCEMENT) {
        if (appuis & SENS) { choix_ = 1 - choix_; bruit_ = "FX_CURSOROVER"; }
        else if (appuis & B_RETOUR) { bruit_ = "FX_CLEAR"; aller(NOM); }
        else if (appuis & (B_VALIDER | B_START)) { bruit_ = "FX_CLEAR"; reglages.balancement_facile = choix_ == 1; fermer(); return Demande::NOUVELLE; }
        return Demande::RIEN;
    }
    auto effacer = [&] { if (!nom_.empty()) { nom_.pop_back(); bruit_ = "FX_TOGGLE"; } else bruit_ = "FX_WRONGBUTTON"; };
    auto entrer = [&] {
        while (!nom_.empty() && nom_.back() == ' ') nom_.pop_back();
        if (nom_.empty()) { bruit_ = "FX_WRONGBUTTON"; return; }
        nom_partie = nom_;
        bruit_ = "FX_CLEAR";
        aller(BALANCEMENT, reglages.balancement_facile ? 1 : 0);
    };
    if (appuis & B_START) entrer();
    else if (appuis & B_RETOUR) { bruit_ = "FX_CLEAR"; aller(PRINCIPAL); }
    else if (appuis & B_CARRE) effacer();
    else if (appuis & SENS) {
        bruit_ = "FX_CURSOROVER";
        ligne_ = (ligne_ + (appuis & B_BAS ? 1 : 0) + (appuis & B_HAUT ? 4 : 0)) % 5;
        const int pas = (appuis & B_DROITE ? 1 : 0) - (appuis & B_GAUCHE ? 1 : 0);
        if (ligne_ < 4) colonne_ = (colonne_ + pas + 10) % 10;
        else if (pas) { static const int MILIEU[3] = {1, 5, 8}; colonne_ = MILIEU[(grande_touche(colonne_) + pas + 3) % 3]; }
    } else if (appuis & B_VALIDER) {
        const int k = ligne_ < 4 ? -1 : grande_touche(colonne_);
        if (k == 2) entrer();
        else if (k == 1) effacer();
        else if (int(nom_.size()) >= LETTRES) bruit_ = "FX_WRONGBUTTON";
        else { nom_ += k == 0 ? ' ' : TOUCHES[ligne_][colonne_]; bruit_ = "FX_TOGGLE"; }
    }
    return Demande::RIEN;
}

Demande Ecrans::avancer(const Entrees& recues, float dt) {
    Entrees e = recues;
    if (page_ != CARTE) {                      // le manche vaut la croix ; sur la carte, il la déplace en douceur
        if (std::fabs(e.x) > 0.6f && std::fabs(e.x) > std::fabs(e.y)) e.boutons |= e.x > 0 ? B_DROITE : B_GAUCHE;
        else if (std::fabs(e.y) > 0.6f) e.boutons |= e.y > 0 ? B_HAUT : B_BAS;
    }
    bruit_ = nullptr;
    if (page_ == JEU) return Demande::RIEN;
    temps_ += dt;
    uint32_t appuis = e.boutons & ~avant_;
    // Manche ou croix tenus : la ligne avance toute seule.
    const uint32_t tenus = e.boutons & avant_ & SENS;
    if (tenus && avant_ != 0xFFFFFFFF) {
        tenu_ += dt;
        if (tenu_ >= DEBUT_REPETE) { appuis |= tenus; tenu_ = DEBUT_REPETE - REPETE; }
    } else tenu_ = 0;
    avant_ = e.boutons;
    inactif_ = e.boutons || std::fabs(e.x) + std::fabs(e.y) > 0.1f ? 0 : inactif_ + dt;

    if (page_ == LEGAL) {
        if (temps_ > LEGAL_DUREE || (temps_ > LEGAL_MIN && appuis & (B_VALIDER | B_START))) aller(TITRE);
        return Demande::RIEN;
    }
    if (page_ == TITRE) {
        if (appuis & (B_START | B_VALIDER)) { bruit_ = "FX_CLEAR"; aller(PRINCIPAL); }
        else if (inactif_ > DEMO_APRES) { inactif_ = 0; return Demande::DEMO; }
        return Demande::RIEN;
    }
    if (page_ == CARTE) {
        const float v = portee_ * 1.4f * dt;   // un écran en un peu plus d'une seconde, quel que soit le zoom
        const float dx = e.x + (e.boutons & B_DROITE ? 1.f : 0.f) - (e.boutons & B_GAUCHE ? 1.f : 0.f);
        const float dz = e.y + (e.boutons & B_HAUT ? 1.f : 0.f) - (e.boutons & B_BAS ? 1.f : 0.f);
        carte_x_ = std::max(bornes_[0], std::min(bornes_[2], carte_x_ + dx * v));
        carte_z_ = std::max(bornes_[1], std::min(bornes_[3], carte_z_ + dz * v));
        const float z = e.zoom + (e.boutons & B_VALIDER ? 1.f : 0.f) - (e.boutons & B_CARRE ? 1.f : 0.f);
        portee_ = std::max(PRES, std::min(LOIN, portee_ * std::exp(-z * 1.6f * dt)));
        if (appuis & B_SELECT) { carte_x_ = infos.carte_x; carte_z_ = infos.carte_z; }
        appuis &= ~(SENS | B_VALIDER);
    }
    if (page_ == NOM || page_ == BALANCEMENT) return saisir(appuis);
    const Page avant = page_;
    const std::vector<Ligne> l = lignes();
    Demande d = Demande::RIEN;
    if (dans_pause() && appuis & (B_L | B_R)) {
        int k = 0;
        while (k < NB_ONGLETS && ONGLETS[k] != page_) k++;
        k = (k + (appuis & B_R ? 1 : NB_ONGLETS - 1)) % NB_ONGLETS;
        sauver_ = true;
        aller(ONGLETS[k]);
        bruit_ = "FX_SCROLL";
    } else if (appuis & B_START && en_jeu_ && page_ != QUESTION && page_ != MESSAGE) { fermer(); bruit_ = "FX_CLEAR"; d = Demande::REPRENDRE; }
    else if (page_ == BILAN && appuis & (B_VALIDER | B_TRIANGLE)) { fermer(); bruit_ = "FX_CLEAR"; d = Demande::REPRENDRE; }
    else if (appuis & B_RETOUR) {
        bruit_ = "FX_CLEAR";
        if (page_ == QUESTION) refuser();
        else if (page_ == MESSAGE) valider(1);
        else if (page_ == PAUSE || page_ == COMPTOIR || page_ == BILAN) { fermer(); d = Demande::REPRENDRE; }
        else if (page_ == PRINCIPAL) aller(TITRE);
        else aller(en_jeu_ ? PAUSE : PRINCIPAL);
    } else if (appuis & B_TRIANGLE && page_ == EMPLACEMENTS && !neuve_ && choix_ >= 0 && choix_ < Sauvegardes::NOMBRE && parties[choix_].etat != EntetePartie::VIDE) {
        emplacement_ = choix_;
        demander(t(33, "EFFACER") + " ?\n" + (parties[choix_].nom.empty() ? "PARTIE " + std::to_string(choix_) : parties[choix_].nom), Demande::EFFACER, EMPLACEMENTS);
        bruit_ = "FX_SELECT";
    } else if (appuis & B_CARRE && page_ == EMPLACEMENTS && en_jeu_) { sauver_ = !sauver_; aller(EMPLACEMENTS, choix_); bruit_ = "FX_TOGGLE"; }
    else if (!l.empty()) {
        const int n = int(l.size());
        if (appuis & (B_HAUT | B_BAS)) {
            const int pas = appuis & B_BAS ? 1 : n - 1, avant_choix = choix_;
            for (int i = 0; i < n; i++) { choix_ = (choix_ + pas) % n; if (l[size_t(choix_)].actif) break; }
            if (choix_ != avant_choix) bruit_ = "FX_CURSOROVER";
        } else if (appuis & (B_GAUCHE | B_DROITE) && page_ == OPTIONS) regler(l[size_t(choix_)].code, appuis & B_DROITE ? 1 : -1);
        else if (appuis & (B_GAUCHE | B_DROITE) && page_ == QUESTION) { choix_ = 1 - choix_; bruit_ = "FX_CURSOROVER"; }
        else if (appuis & (B_VALIDER | (page_ == PRINCIPAL || page_ == MESSAGE ? uint32_t(B_START) : 0u)) && choix_ < n) {
            if (l[size_t(choix_)].actif) { if (page_ != OPTIONS) bruit_ = "FX_CLEAR"; d = valider(l[size_t(choix_)].code); }
            else bruit_ = "FX_WRONGBUTTON";
        }
    }
    if (regle_ && avant == OPTIONS && d == Demande::RIEN) { regle_ = false; return Demande::REGLAGES; }
    return d;
}

void Ecrans::libelle(Affiche& a, float x, float y, float k, int cote, const uint8_t* c, const std::string& s, Affiche::Police p) const {
    a.libelles.push_back({x, y, k, cote, {c[0], c[1], c[2], c[3]}, p, s});
}

// Barre du bas : le dessin d'un bouton (police I_BUTTON_ICONS), puis ce qu'il fait.
void Ecrans::aide(Affiche& a, const std::vector<std::pair<char, std::string>>& l) const {
    const float pas = 480.f / float(std::max<size_t>(1, l.size()));
    for (size_t i = 0; i < l.size(); i++) {
        const float x = 80 + pas * float(i);
        if (l[i].first == 'L') libelle(a, x + 12, 425, 0.8f, 0, BLEU, "L / R");
        else libelle(a, x + 10, 425, 0.6f, 0, BLANC, std::string(1, l[i].first), Affiche::BOUTONS);
        libelle(a, x + (l[i].first == 'L' ? 34.f : 24.f), 425, 0.8f, -1, GRIS, l[i].second);
    }
}

void Ecrans::composer(Affiche& a) const {
    a = Affiche();
    if (page_ == JEU) return;
    const std::vector<Ligne> l = lignes();
    if (page_ == LEGAL) {
        a.noir = 1;
        const float k = std::min(1.f, std::min(temps_ / 0.5f, (LEGAL_DUREE - temps_) / 0.5f));
        const uint8_t g[4] = {180, 180, 180, uint8_t(255 * std::max(0.f, k))}, j[4] = {230, 208, 63, g[3]};
        libelle(a, 320, 130, 1.1f, 0, j, "PORTAGE PERSONNEL, NON OFFICIEL");
        float y = 180;
        for (const char* s : {"CE PROGRAMME NE CONTIENT AUCUNE DONNEE DU JEU.", "IMAGES, SONS ET TEXTES SONT LUS SUR LA COPIE",
                              "DE TON PROPRE DISQUE.", "", "SPIDER-MAN ET SPIDER-MAN 2 APPARTIENNENT", "A LEURS PROPRIETAIRES RESPECTIFS.", "NE PAS DIFFUSER CES DONNEES."}) {
            libelle(a, 320, y, 1, 0, g, s);
            y += 24;
        }
        return;
    }
    const bool accueil = !en_jeu_ && (page_ == TITRE || page_ == PRINCIPAL);
    a.noir = en_jeu_ ? (page_ == CARTE ? 1.f : 0.45f) : 1.f;
    a.araignee = page_ != CARTE;
    if (!en_jeu_) { a.araignee = false; a.fond = accueil ? "I_LOADING_SCREEN_BKG" : "I_LOA_BKG_BLU"; }
    if (page_ == NOM) {
        a.aplats.push_back({96, 74, 448, 330, {8, 12, 24, 205}});
        libelle(a, 320, 94, 0.95f, 0, JAUNE, t(29, "ENTRER UN NOM POUR UNE NOUV. PARTIE"));
        a.aplats.push_back({170, 112, 300, 34, {40, 54, 84, 235}});
        libelle(a, 320, 129, 1.4f, 0, BLANC, nom_ + (int(temps_ * 2.5f) % 2 ? "_" : " "));
        for (int y = 0; y < 5; y++)
            for (int x = 0; x < (y < 4 ? 10 : 3); x++) {
                const bool ici = y == ligne_ && (y < 4 ? x == colonne_ : x == grande_touche(colonne_));
                const float large = y < 4 ? 38 : 130, cx = y < 4 ? 126 + float(x) * 43.1f : 172 + float(x) * 148, cy = 176 + float(y) * 44;
                a.aplats.push_back({cx - large / 2, cy - 18, large, 36, {uint8_t(ici ? 150 : 34), uint8_t(ici ? 30 : 46), uint8_t(ici ? 24 : 74), 235}});
                static const char* const GRANDES[3] = {"ESPACE", "RET. ARR.", "ENTREE"};
                libelle(a, cx, cy, y < 4 ? 1.3f : 0.95f, 0, ici ? BLANC : GRIS, y < 4 ? std::string(1, TOUCHES[y][x]) : t(32 + (x == 1 ? -1 : x), GRANDES[x]));
            }
        aide(a, {{'"', t(7, "SELECT.")}, {'#', t(31, "RET. ARR.")}, {'%', t(8, "RETOUR")}});
        return;
    }
    if (page_ == BALANCEMENT) {
        a.aplats.push_back({70, 84, 500, 316, {8, 12, 24, 205}});
        for (int k = 0; k < 2; k++) {
            const float x = k ? 445.f : 195.f;
            const bool ici = k == choix_;
            a.aplats.push_back({x - 60, 110, 120, 156, {uint8_t(ici ? 230 : 40), uint8_t(ici ? 208 : 54), uint8_t(ici ? 63 : 84), 255}});
            a.icones.push_back({k ? "I_SO_ICON_EASY" : "I_SO_ICON_NORMAL", x, 188, 148, 148, 1});
            if (!ici) a.voiles.push_back({x - 56, 114, 112, 148, {6, 8, 14, 130}});
            libelle(a, x, 288, ici ? 0.85f : 0.75f, 0, ici ? JAUNE : GRIS, t(116 + k, k ? "BALANCEMENT FACILE" : "BALANCEMENT NORMAL"), Affiche::TITRE);
        }
        const std::vector<std::string> phrase = couper(t(118 + choix_, choix_ ? "UNE SIMPLE PRESSION POUR SE BALANCER ET SAUTER AUTOMATIQUEMENT" : "CONTROLE MANUEL TOTAL POUR UNE PRECISION MAXIMALE"), 44);
        for (size_t i = 0; i < phrase.size() && i < 2; i++) libelle(a, 320, 322 + float(i) * 18, 1, 0, BLANC, phrase[i]);
        libelle(a, 320, 376, 0.85f, 0, BLEU, t(120, "CETTE OPTION EST MODIFIABLE DANS LE MENU OPTIONS"));
        aide(a, {{'.', t(9, "CHANGER")}, {'"', t(7, "SELECT.")}, {'%', t(8, "RETOUR")}});
        return;
    }
    if (accueil) {
        if (page_ == TITRE) {
            const uint8_t j[4] = {230, 208, 63, uint8_t(150 + 105 * std::sin(temps_ * 3.2f))};
            a.aplats.push_back({170, 392, 300, 34, {4, 6, 12, 150}});
            libelle(a, 320, 409, 0.9f, 0, j, t(12, "APPUYER SUR START"), Affiche::TITRE);
            return;
        }
        float y = 392 - 30 * float(l.size());
        a.aplats.push_back({160, y - 20, 320, 30 * float(l.size()) + 10, {4, 6, 14, 165}});
        for (size_t i = 0; i < l.size(); i++, y += 30) {
            const bool ici = int(i) == choix_;
            if (ici) a.aplats.push_back({160, y - 14, 320, 28, {150, 26, 22, 200}});
            libelle(a, 320, y, ici ? 0.95f : 0.8f, 0, !l[i].actif ? ETEINT : ici ? JAUNE : GRIS, l[i].nom, Affiche::TITRE);
        }
        aide(a, {{'/', t(9, "CHANGER")}, {'"', t(7, "SELECT.")}, {'%', t(8, "RETOUR")}});
        return;
    }

    // Le cadre du menu pause du jeu ; hors d'une partie, sans les onglets.
    static const char* const ONGLET[NB_ONGLETS] = {"PAUSE", "CARTE", "MISSIONS", "STATUT", "OPTIONS", "SAUV./CHARG."};
    static const int NUMERO[NB_ONGLETS] = {-1, 165, 164, 167, 163, 166};
    auto nom_onglet = [&](int k) { k = (k + NB_ONGLETS) % NB_ONGLETS; return NUMERO[k] < 0 ? std::string(ONGLET[k]) : t(NUMERO[k], ONGLET[k]); };
    int k = 0;
    while (k < NB_ONGLETS && ONGLETS[k] != page_) k++;
    if (page_ == QUESTION || page_ == MESSAGE || page_ == COMPTOIR || page_ == COSTUMES || page_ == BILAN) k = -1;
    if (page_ == COSTUMES) libelle(a, 320, 54.5f, 1, 0, BLANC, "COSTUMES");
    if (page_ != CARTE) a.panneaux = {"top", "bottom", "frame", "line_", "reticle", "bkg_blue"};
    else a.panneaux_carte = {"top_main", "top_sub", "top_reticle", "btm_main", "btm_sub"};
    if (k >= 0 && k < NB_ONGLETS) {
        if (en_jeu_ && page_ != CARTE) a.panneaux.push_back("arrow");
        libelle(a, 320, 54.5f, 1, 0, BLANC, nom_onglet(k));
        if (en_jeu_) { libelle(a, 165, 54.5f, 0.85f, 0, BLEU, nom_onglet(k - 1)); libelle(a, 475, 54.5f, 0.85f, 0, BLEU, nom_onglet(k + 1)); }
    }
    const auto onglets = std::make_pair('L', std::string("ONGLET"));
    if (page_ == CARTE) {
        a.carte = true;
        a.carte_x = carte_x_; a.carte_z = carte_z_; a.carte_portee = portee_;
        aide(a, {{'0', t(1, "DEPLACER")}, {'"', "PLUS PRES"}, {'#', "PLUS LOIN"}, {'1', "SPIDER-MAN"}, {'%', t(8, "RETOUR")}});
        return;
    }
    if (en_jeu_ && page_ != QUESTION && page_ != MESSAGE && page_ != BILAN) {
        libelle(a, 80, 115.5f, 0.9f, -1, BLEU, page_ == COMPTOIR ? t(69, "POINTS HEROS EN COURS") : infos.chapitre > 0 ? "CHAPITRE " + std::to_string(infos.chapitre) : infos.lieu);
        libelle(a, 560, 115.5f, 0.9f, 1, JAUNE, nombre(infos.points) + " POINTS");
    }
    auto sans_ligne_basse = [&] { a.panneaux[3] = "line_bright_01"; a.panneaux.insert(a.panneaux.end(), {"line_dark_01", "line_bright_02", "line_dark_02"}); };
    switch (page_) {
    case PAUSE: {
        sans_ligne_basse();
        const float pas = std::min(26.f, 256.f / float(l.size()));
        float y = 146;
        for (size_t i = 0; i < l.size(); i++, y += pas) {
            const bool ici = int(i) == choix_;
            if (ici) a.aplats.push_back({71, y - pas / 2, 498, pas - 1, {40, 54, 84, 200}});
            const uint8_t* c = !l[i].actif ? ETEINT : ici ? JAUNE : GRIS;
            libelle(a, 90, y, 1, -1, c, l[i].nom);
            if (!l[i].valeur.empty()) libelle(a, 550, y, 1, 1, ici ? BLANC : ETEINT, l[i].valeur);
        }
        aide(a, {{'/', t(9, "CHANGER")}, {'"', t(7, "SELECT.")}, onglets, {'%', t(3, "REPRENDRE")}});
        break;
    }
    case COSTUMES: {                           // le nom, une phrase, et ses trois couleurs
        sans_ligne_basse();
        float y = 170;
        for (size_t i = 0; i < l.size(); i++, y += 66) {
            const bool ici = int(i) == choix_;
            const Tenue& q = tenue(int(i));
            if (ici) a.aplats.push_back({71, y - 28, 498, 58, {40, 54, 84, 200}});
            for (int c = 0; c < 3; c++) a.aplats.push_back({86 + float(c) * 24, y - 18, 21, 36, {q.teintes[c][0], q.teintes[c][1], q.teintes[c][2], 255}});
            libelle(a, 172, y - 10, 1, -1, ici ? JAUNE : GRIS, q.nom);
            libelle(a, 172, y + 12, 0.72f, -1, ici ? BLANC : ETEINT, q.texte);
            if (!l[i].valeur.empty()) libelle(a, 550, y - 10, 0.9f, 1, BLEU, l[i].valeur);
        }
        aide(a, {{'/', t(9, "CHANGER")}, {'"', "PORTER"}, {'%', t(8, "RETOUR")}});
        break;
    }
    case OPTIONS: {
        sans_ligne_basse();
        float y = 160;
        for (size_t i = 0; i < l.size(); i++, y += 36) {
            const bool ici = int(i) == choix_;
            if (ici) a.aplats.push_back({71, y - 15, 498, 30, {40, 54, 84, 200}});
            libelle(a, 310, y, 1, 1, ici ? JAUNE : GRIS, l[i].nom);
            if (l[i].niveau < 0) { libelle(a, 335, y, 1, -1, ici ? BLANC : JAUNE, l[i].valeur); continue; }
            for (int j = 0; j < 10; j++) {
                const bool plein = j < l[i].niveau;
                a.aplats.push_back({335 + float(j) * 21, y - 5, 18, 10, {uint8_t(plein ? 30 : 96), uint8_t(plein ? 170 : 19), uint8_t(plein ? 60 : 19), 255}});
            }
        }
        aide(a, {{'/', t(9, "CHANGER")}, {'.', t(6, "REGLER")}, {'%', t(8, "RETOUR")}});
        break;
    }
    case EMPLACEMENTS: {
        sans_ligne_basse();
        for (const char* s : {"sl_box_bkg", "sl_frame"}) a.panneaux.push_back(s);
        libelle(a, 320, 88.5f, 0.9f, 0, BLANC, neuve_ ? t(173, "NOUVELLE PARTIE") : sauver_ ? t(171, "SAUVEGARDER") : t(172, "CHARGER"));
        for (size_t i = 0; i < l.size(); i++) {
            const EntetePartie& e = parties[i];
            const float y = 208 + float(i) * 26;
            const bool ici = int(i) == choix_, prete = e.etat == EntetePartie::PRETE;
            if (ici) { a.aplats.push_back({130, y - 12, 380, 24, {40, 54, 84, 220}}); a.icones.push_back({"I_MENU_ITEMS_A", 100, y, 18, 18, 1}); }
            const uint8_t* c = !l[i].actif ? ETEINT : ici ? JAUNE : GRIS;
            libelle(a, 142, y, 1, -1, c, l[i].nom);
            libelle(a, 498, y, 1, 1, c, !prete ? (e.etat == EntetePartie::VIDE ? t(153, "FICHIER VIDE") : std::string("FICHIER ABIME"))
                                               : (e.chapitre ? "CHAPITRE " + std::to_string(e.chapitre) + "   " : std::string()) + nombre(e.points) + " POINTS");
        }
        if (choix_ < Sauvegardes::NOMBRE && parties[choix_].etat == EntetePartie::PRETE) {
            const EntetePartie& e = parties[choix_];
            char s[64];
            const int h = int(e.heure), m = int((e.heure - float(h)) * 60);
            libelle(a, 80, 148, 1, -1, GRIS, "TEMPS DE JEU"); libelle(a, 560, 148, 1, 1, BLANC, duree(e.temps));
            std::snprintf(s, sizeof s, "%d H %02d", h % 24, m);
            libelle(a, 80, 167, 1, -1, GRIS, "DANS LA VILLE, IL EST"); libelle(a, 560, 167, 1, 1, BLANC, s);
        }
        if (en_jeu_) aide(a, {{'"', t(7, "SELECT.")}, {'#', sauver_ ? t(172, "CHARGER") : t(171, "SAUVEGARDER")}, {'$', t(33, "EFFACER")}, onglets, {'%', t(8, "RETOUR")}});
        else aide(a, {{'/', t(9, "CHANGER")}, {'"', t(7, "SELECT.")}, {'$', t(33, "EFFACER")}, {'%', t(8, "RETOUR")}});
        break;
    }
    case MISSIONS: {
        a.panneaux.push_back("mi_line_goal");
        libelle(a, 80, 146, 0.8f, -1, JAUNE, t(169, "OBJECTIF MISSION EN COURS"));
        const std::vector<std::string> phrase = couper(infos.objectifs.empty() ? "AUCUNE MISSION EN COURS." : infos.objectifs[0], 58);
        for (size_t i = 0; i < phrase.size() && i < 4; i++) libelle(a, 80, 166 + float(i) * 17, 1, -1, BLANC, phrase[i]);
        for (size_t i = 1; i < infos.objectifs.size() && i < 9; i++) {
            const std::string num = "0" + std::to_string(i);
            const bool fait = i < infos.faits.size() && infos.faits[i];
            a.panneaux.push_back("mi_goal_square_" + num); a.panneaux.push_back("mi_goal_square_back_" + num);
            if (fait) a.panneaux.push_back("mi_goal_X_" + num);
            libelle(a, 100, 245 + float(i - 1) * 20, 1, -1, fait ? ETEINT : GRIS, infos.objectifs[i]);
        }
        aide(a, {onglets, {'%', t(8, "RETOUR")}});
        break;
    }
    case STATUT: {
        sans_ligne_basse();
        float y = 148;
        libelle(a, 80, y, 1, -1, GRIS, "TEMPS DE JEU"); libelle(a, 560, y, 1, 1, BLANC, duree(infos.temps));
        for (size_t i = 0; i < infos.etat.size() && i < 12; i++) {
            y += 20;
            libelle(a, 80, y, 1, -1, GRIS, infos.etat[i].first); libelle(a, 560, y, 1, 1, JAUNE, infos.etat[i].second);
        }
        aide(a, {onglets, {'%', t(8, "RETOUR")}});
        break;
    }
    case BILAN: {
        sans_ligne_basse();
        char s[16];
        std::snprintf(s, sizeof s, "%02d.%02d", int(infos.bilan_temps) / 60, int(infos.bilan_temps) % 60);
        a.panneaux.erase(std::remove(a.panneaux.begin(), a.panneaux.end(), "reticle"), a.panneaux.end());      // un titre, pas un onglet
        libelle(a, 320, 46, 1.27f, 0, BLANC, t(72, "MISSION TERMINEE"), Affiche::TITRE);
        libelle(a, 80, 81, 1, -1, BLANC, t(73, "STATISTIQUES MISSION"), Affiche::TITRE);
        libelle(a, 80, 110, 1, -1, GRIS, t(76, "TEMPS PASSE SUR LA MISSION")); libelle(a, 560, 110, 1, 1, JAUNE, s);
        libelle(a, 80, 142, 1, -1, BLANC, t(74, "POINTS HEROS"), Affiche::TITRE);
        libelle(a, 80, 164, 1, -1, GRIS, "RECOMPENSE MISSION"); libelle(a, 560, 164, 1, 1, JAUNE, nombre(infos.bilan_gain));
        libelle(a, 80, 336, 1, -1, BLANC, t(75, "TOTAL POINTS HEROS GAGNES"), Affiche::TITRE); libelle(a, 560, 336, 1, 1, BLANC, nombre(infos.bilan_gain), Affiche::TITRE);
        aide(a, {{'"', t(3, "REPRENDRE")}});
        break;
    }
    case COMPTOIR: {                           // la liste à gauche, l'image de l'article à droite, son explication dessous
        sans_ligne_basse();
        libelle(a, 320, 54.5f, 1, 0, BLANC, t(59, "MAGASIN D'AMELIORATIONS"));
        aide(a, {{'/', t(9, "CHANGER")}, {'"', t(71, "ACHETER")}, {'%', t(8, "RETOUR")}});
        if (l.empty()) { libelle(a, 320, 240, 1, 0, GRIS, t(61, "AUCUN OBJET DISPONIBLE")); break; }
        constexpr int VUES = 9;
        const int n = int(l.size()), premier = std::max(0, std::min(choix_ - VUES / 2, n - VUES));
        for (int i = premier; i < n && i < premier + VUES; i++) {
            const Ligne& x = l[size_t(i)];
            const float y = 146 + float(i - premier) * 22;
            const bool ici = i == choix_, achete = infos.offres[size_t(i)].etat == 2;
            if (ici) a.aplats.push_back({71, y - 11, 335, 21, {40, 54, 84, 200}});
            libelle(a, 80, y, 0.85f, -1, ici ? JAUNE : x.niveau == 2 || achete ? GRIS : ETEINT, x.nom);
            libelle(a, 398, y, 0.85f, 1, achete ? BLEU : x.niveau == 2 ? BLANC : ETEINT, x.valeur);
        }
        if (n > VUES) {                        // où l'on en est dans la liste
            const float h = VUES * 22.f;
            a.aplats.push_back({411, 135, 4, h, {40, 54, 84, 160}});
            a.aplats.push_back({411, 135 + h * float(premier) / float(n), 4, h * float(VUES) / float(n), {153, 166, 194, 255}});
        }
        const InfosJeu::Offre& o = infos.offres[size_t(std::min(choix_, n - 1))];
        a.icones.push_back({"ARTICLE", 492, 206, 128, 128, 1});
        const std::string cout = t(66, "COUTE %d POINTS");
        const size_t d = cout.find("%d");
        libelle(a, 492, 292, 0.85f, 0, o.etat == 1 && o.pret && o.prix > infos.points ? ETEINT : JAUNE,
                o.etat == 2 ? t(68, "ACHETE") : !o.pret ? "ABSENT DE CE PORTAGE" : o.etat != 1 ? t(67, "NON DISPONIBLE A L'ACHAT") : d == std::string::npos ? nombre(o.prix) : cout.substr(0, d) + nombre(o.prix) + cout.substr(d + 2));
        a.aplats.push_back({71, 338, 498, 1, {96, 108, 136, 160}});
        const std::vector<std::string> phrase = couper(o.details, 66);
        for (size_t i = 0; i < phrase.size() && i < 4; i++) libelle(a, 80, 351 + float(i) * 16, 0.85f, -1, BLANC, phrase[i]);
        break;
    }
    case QUESTION: case MESSAGE: {
        sans_ligne_basse();
        const std::vector<std::string> phrase = couper(phrase_, 50);
        float y = 230 - float(phrase.size()) * 11;
        for (const std::string& s : phrase) { libelle(a, 320, y, 1, 0, BLANC, s); y += 22; }
        y += 24;
        const float ecart = l.size() > 1 ? 70.f : 0.f;
        for (size_t i = 0; i < l.size(); i++) {
            const float x = 320 + (i ? ecart : -ecart);
            const bool ici = int(i) == choix_;
            if (ici) a.aplats.push_back({x - 45, y - 14, 90, 28, {40, 54, 84, 220}});
            libelle(a, x, y, 1, 0, ici ? JAUNE : GRIS, l[i].nom);
        }
        if (l.size() > 1) aide(a, {{'.', t(9, "CHANGER")}, {'"', t(7, "SELECT.")}, {'%', t(8, "RETOUR")}});
        else aide(a, {{'"', t(38, "OK")}});
        break;
    }
    default: break;
    }
}

void Ecrans::attendre(Affiche& a, float part) const {
    a = Affiche();
    a.noir = 1;
    a.fond = "I_LOADING_SCREEN_BKG";
    part = std::max(0.f, std::min(1.f, part));
    a.aplats.push_back({200, 404, 240, 36, {4, 6, 12, 165}});
    libelle(a, 320, 415, 0.8f, 0, BLANC, "CHARGEMENT  " + std::to_string(int(part * 100)) + " %", Affiche::TITRE);
    a.aplats.push_back({212, 428, 216, 5, {52, 58, 74, 255}});
    a.aplats.push_back({212, 428, 216 * part, 5, {230, 208, 63, 255}});
}

}  // namespace sm2
