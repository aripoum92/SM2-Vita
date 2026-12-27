#include "bruiteur.hpp"
#include <algorithm>
#include <cstring>

namespace sm2 {

namespace {
float norme(V3 v) { return std::sqrt(scal(v, v)); }
bool passe(float avant, float apres, float t) { return avant <= apres ? avant < t && t <= apres : t > avant || t <= apres; }
}  // namespace

Endroit endroit(const std::vector<Emprise>& e, V3 p) {
    if (p.x > 3000) return Endroit::EAU;                  // la baie et ses îles
    bool ville = false;
    for (const Emprise& q : e) {
        if (p.x < q.x0 || p.x > q.x1 || p.z < q.z0 || p.z > q.z1) continue;
        if (q.nom == "F56" || q.nom == "G61" || q.nom == "G67") return Endroit::PARC;      // les trois quartiers sans immeuble
        ville = true;
    }
    return !ville ? Endroit::EAU : p.x > 1800 ? Endroit::SUD : Endroit::MIDTOWN;
}

size_t Bruiteur::preparer(const Personnage& h) {
    size_t n = paquet_.retenir("CITY") + paquet_.retenir("TIMED_ARENA_00") + paquet_.retenir("STREAMS_SFX", 200 * 1024);
    for (const char* v : {"SMJMP", "SMHIT"}) {            // cris d'effort et de douleur, dans la langue du paquet
        const std::vector<std::string> l = paquet_.noms(v);
        if (l.empty()) continue;
        n += paquet_.retenir(paquet_.trouver(l[0])->banque, 32 * 1024, v);
        versions_[std::string(v) + "_#"] = l;
    }
    const Squelette& s = h.squelette;
    const int pied[2] = {s.trouver("bip01 l toe0"), s.trouver("bip01 r toe0")};
    int sol = -1;
    for (const Squelette::Groupe& g : s.groupes) if (g.codec == Squelette::REEL1 && g.nombre) sol = g.decalage;
    if (pied[0] < 0 || pied[1] < 0) return n;
    std::vector<float> t(s.repos.size());
    std::vector<M4> os;
    for (const char* nom : {"SMWALK", "SMRUN18", "SM2SPRINT"}) {
        const Animation* a = h.animation(nom);
        if (!a) continue;
        constexpr int N = 48;
        float y[2][N], bas[2] = {1e9f, 1e9f}, appui[2] = {0, 0.5f};
        for (int i = 0; i < N; i++) {
            a->echantillon(s, a->duree * float(i) / N, true, t.data());
            s.poser(t.data(), os);
            for (int c = 0; c < 2; c++) {
                y[c][i] = os[size_t(pied[c])].m[3][1] + (sol < 0 ? 0 : t[size_t(sol)]);
                bas[c] = std::min(bas[c], y[c][i]);
            }
        }
        // Appui : le pied passe sous 3 cm après être monté le plus haut.
        for (int c = 0; c < 2; c++) {
            const int haut = int(std::max_element(y[c], y[c] + N) - y[c]);
            for (int k = 1; k < N; k++)
                if (y[c][(haut + k) % N] < bas[c] + 0.03f) { appui[c] = float((haut + k) % N) / N; break; }
        }
        appuis_[a] = {appui[0], appui[1]};
    }
    return n;
}

std::string Bruiteur::choisir(const std::string& nom) {
    if (nom.size() < 2 || nom.compare(nom.size() - 2, 2, "_#")) return nom;
    auto& v = versions_[nom];
    if (v.empty()) {
        const std::string debut = nom.substr(0, nom.size() - 1);
        for (const std::string& s : paquet_.noms(debut))
            if (s.find_first_not_of("0123456789", debut.size()) == std::string::npos) v.push_back(s);
        if (v.empty()) v.push_back("");
    }
    hasard_ = hasard_ * 1103515245u + 12345u;
    int k = int(hasard_ >> 16) % int(v.size());
    int& d = derniere_[nom];
    if (k + 1 == d) k = (k + 1) % int(v.size());          // jamais deux fois la même de suite
    d = k + 1;
    return v[size_t(k)];
}

int Bruiteur::bruit(const std::string& nom, float volume, float hauteur) { return son_.jouer(choisir(nom), volume, 0, hauteur); }

int Bruiteur::bruit(const std::string& nom, V3 ou, float volume, float portee, float hauteur) {
    const V3 d = ou - oreille_;
    const float l = norme(d);
    if (l > portee) return -1;
    const float k = 1 - l / portee, cote = l > 0.5f ? (d.x * std::cos(cap_) - d.z * std::sin(cap_)) / l : 0;
    return son_.jouer(choisir(nom), volume * k * k, cote * 0.8f, hauteur);
}

void Bruiteur::pas(const Joueur& j, const Animateur& a) {
    const Animation* x = a.animation();
    const float p = x && x->duree > 0 ? a.temps() / x->duree : 0;
    if (j.etat == Joueur::SOL) {
        auto i = appuis_.find(x);
        if (i != appuis_.end() && x == animation_) {
            const float v = std::min(1.f, 0.3f + norme(j.vitesse) * 0.05f);
            if (passe(phase_, p, i->second.gauche)) bruit("FS_SMONGROUND_L_#", 1.6f * v);
            if (passe(phase_, p, i->second.droite)) bruit("FS_SMONGROUND_R_#", 1.6f * v);
        }
    } else if (j.etat == Joueur::MUR && norme(j.vitesse) > 0.5f) {
        // Un demi-cycle par main : elle se pose quand l'animation change de côté.
        if (x != animation_ || p < phase_) {
            main_gauche_ = !main_gauche_;
            bruit(main_gauche_ ? "SMFS_WALLCRAWL_L_#" : "SMFS_WALLCRAWL_R_#", 1.6f);
        }
    }
    animation_ = x;
    phase_ = p;
}

void Bruiteur::avancer(const Joueur& j, const Animateur& a, V3 oreille, float cap, Endroit e, float dt) {
    oreille_ = oreille;
    cap_ = cap;
    if (etat_ < 0) { etat_ = j.etat; repeches_ = j.repeches; }
    if (j.a_l_eau != a_l_eau_) {
        a_l_eau_ = j.a_l_eau;
        if (a_l_eau_) bruit("SM_OCEANSPLASH", 1.f);
        repeches_ = j.repeches; etat_ = j.etat;
    }
    if (j.repeches != repeches_) {                        // sorti de l'eau
        repeches_ = j.repeches;
        bruit("SM_OCEANSPLASH", 0.8f);
        etat_ = j.etat;
    }
    const float vite = norme(j.vitesse);
    if (j.etat != etat_) {
        if (j.etat == Joueur::FIL) {
            bruit("SM_WEB_SHOT_#", 0.6f);
            bruit("SM_WEB_ATTACH_1", j.attache, 0.7f, 90);
        }
        if (etat_ == Joueur::FIL && j.etat != Joueur::FIL) bruit("SM_WEBSNAP", 0.4f);
        if (j.etat == Joueur::SOL && etat_ == Joueur::AIR) {
            if (chute_ > 22) bruit("SMFS_HARDLANDING_#", 0.9f);
            else if (chute_ > 3) bruit("FS_SMLANDING_#", std::min(0.8f, 0.3f + chute_ * 0.03f));
        }
        if (j.etat == Joueur::MUR && etat_ != Joueur::SOL) bruit("SM_WALLBUMP_LIGHT_#", std::min(0.8f, 0.35f + chute_ * 0.02f));
        if (j.etat == Joueur::AIR && etat_ != Joueur::FIL && j.vitesse.y > 14) bruit("SMJMP_#", 0.5f);
        montait_ = false;
    }
    // Bas de l'arc : la toile grince et l'air siffle.
    if (j.etat == Joueur::FIL) {
        const bool monte = j.vitesse.y > 0;
        if (monte && !montait_ && j.depuis > 0.2f && vite > 12) {
            bruit("SM_SWING_WHOOSH_#", std::min(1.5f, vite * 0.045f));
            bruit("SM_WEB_STRETCH_#", 1.6f);
        }
        montait_ = monte;
    }
    if (j.etat == Joueur::AIR) chute_ = std::max(0.f, -j.vitesse.y); else if (j.etat == Joueur::FIL) chute_ = vite;
    etat_ = j.etat;
    pas(j, a);
    ambiance(j, e, dt);
}

void Bruiteur::combat(const Combat& c, const Joueur& j) {
    if (c.coups_portes > portes_) {
        const V3 ou = j.centre() + j.avant;
        bruit(c.coups_portes % 4 ? "IMP_PUNCH_MED_#" : "IMP_PUNCH_HEAVY_#", ou, 0.9f, 60);
    }
    if (c.coups_recus > recus_) { bruit("SM_TAKEHIT_#", 0.9f); bruit("SMHIT_#", 0.6f); }
    if (c.fils.size() > fils_) bruit("SM_WEBBALL_THROW", 0.7f);
    if (c.victoires > victoires_) bruit("FX_HEROPOINTS", 0.7f);
    if (c.tirs != tirs_) { bruit(c.rafale ? "WEAPO003" : "WEAPO001", c.ou_tir, 0.8f, 90); if (c.tirs % 3 == 0) bruit("WEAPO00" + std::to_string(4 + c.tirs % 5), c.ou_tir, 0.5f, 60); }
    tirs_ = c.tirs;
    portes_ = c.coups_portes; recus_ = c.coups_recus; victoires_ = c.victoires; fils_ = c.fils.size();
}

void Bruiteur::ambiance(const Joueur& j, Endroit e, float dt) {
    // Trois étages comme les noms des sons : rue, mi-hauteur, au-dessus des toits.
    const float y = j.pieds.y;
    const int etage = y < 22 ? 0 : y < 95 ? 1 : 2;
    static const char* const SONS[4][3] = {{"BG_MT_DAY_STREET", "BG_MT_DAY_MEDHIGH", "BG_MT_HIGH"},
                                           {"BG_DT_DAY_STREET", "BG_DT_DAY_MEDHIGH", "BG_DT_DAY_HIGH"},
                                           {"BG_CENTRALPARK_DAY", "BG_CENTRALPARK_DAY", "BG_MT_HIGH"},
                                           {"BG_OCEAN_LOW", "BG_OCEAN_MEDHIGH", "BG_OCEAN_HIGH"}};
    const std::string voulu = SONS[int(e)][etage];
    attente_ = voulu == fond_voulu_ ? attente_ + dt : 0;
    fond_voulu_ = voulu;
    if (voulu == fond_ && son_.en_cours(Melangeur::AMBIANCE)) return;
    if (attente_ < 1.5f && !fond_.empty()) return;        // on ne change pas d'ambiance à chaque arc
    if (voulu != fond_ && son_.en_cours(Melangeur::AMBIANCE)) { son_.arreter(Melangeur::AMBIANCE, 0.8f); return; }
    fond_ = voulu;
    son_.lancer(Melangeur::AMBIANCE, voulu, 1, 1.5f);
}

Bruiteur::Genre Bruiteur::genre(const std::string& nom) const {
    const Son* s = paquet_.trouver(nom);
    if (!s) return INCONNU;
    if (s->banque == "STREAMS_MUSIC") return MUSIQUE_;
    for (const char* b : {"STREAMS_VOICE", "STREAMS_MISC", "STREAMS_SCENE"}) if (!s->banque.compare(0, std::strlen(b), b)) return VOIX;
    return BRUIT;
}

int Bruiteur::jouer(const std::string& nom, float volume, const V3* ou, bool boucle) {
    const std::string n = choisir(nom);
    const Son* s = paquet_.trouver(n);
    if (!s) return -1;
    float k = 1, cote = 0;
    if (ou) {
        const V3 d = *ou - oreille_;
        const float l = norme(d);
        if (l > 40 && !boucle) return -1;
        k = std::max(0.f, 1 - l / 40);
        k *= k;
        cote = l > 0.5f ? (d.x * std::cos(cap_) - d.z * std::sin(cap_)) / l * 0.8f : 0;
    }
    if (s->canaux != 1 || (!s->donnees && s->octets > Melangeur::COURT)) { if (k > 0.02f) son_.lancer(Melangeur::LONG, n, volume * k, 0.05f, boucle ? n : ""); return -1; }
    return son_.jouer(n, volume * k, cote, 1, boucle);
}

void Bruiteur::suivre(int voix, V3 ou, float volume, float portee) {
    const V3 d = ou - oreille_;
    const float l = norme(d), k = std::max(0.f, 1 - l / portee);
    son_.regler(voix, volume * k * k, l > 0.5f ? (d.x * std::cos(cap_) - d.z * std::sin(cap_)) / l * 0.8f : 0);
}

void Bruiteur::jouer_musique(const std::string& nom, float volume, float fondu) {
    if (std::getenv("MUSIQUE")) std::printf("MUSIQUE %s volume %.2f fondu %.1f\n", nom.c_str(), volume, fondu);
    const Son* s = paquet_.trouver(nom);
    if (s) son_.lancer(Melangeur::MUSIQUE, nom, MUSIQUE_FORTE * volume, fondu, s->boucle ? nom : "");
}

void Bruiteur::pause(bool oui) { son_.gel = oui; }

}  // namespace sm2
