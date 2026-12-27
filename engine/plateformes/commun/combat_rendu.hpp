// Ce que le combat ajoute à l'image : adversaires, ombres, fils de toile, repère de la rencontre, jauge et messages.
#pragma once
#include "../../core/combat.hpp"
#include "rendu.hpp"
#include "texte.hpp"
#include <cstdio>

namespace sm2 {

inline void montrer(Rendu& r, const Combat& c, V3 joueur) {
    constexpr int N = Combat::MONTRES;    // la rue, puis les tenues des scripts
    bool present[N] = {};
    for (const Adversaire& a : c.groupe) {
        const Personnage* p = c.personnage(a);
        if (!p || !a.visible || a.corps >= N) continue;
        Boite b;
        b.ajouter(a.pieds - V3{2, 1, 2}); b.ajouter(a.pieds + V3{2, 3, 2});
        r.mobile("ADVERSAIRE" + std::to_string(a.corps), c.corps(a)->lots, p->images, b);
        present[a.corps] = true;
    }
    for (int k = 0; k < N; k++) if (!present[k]) r.oublier("ADVERSAIRE" + std::to_string(k));
    for (const Adversaire& a : c.groupe) {
        if (!a.visible) continue;
        r.disque(V3{a.pieds.x, a.sur.y + 0.04f, a.pieds.z}, {0, 1, 0}, a.debout() ? 0.55f : 0.8f, 110);
        if (a.ligote) { const V3 p = c.os(a, "bip01 spine1"); r.cocon(p - V3{0, 0.36f, 0}, p + V3{0, 0.22f, 0}, 0.27f); }          // ficelé, les bras au corps
        else if (a.etat == Adversaire::ENGLUE) r.vignette(Rendu::E_COLLE, c.os(a, "bip01 head") + unite(joueur + V3{0, 1.6f, 0} - a.pieds - V3{0, 1.6f, 0}) * 0.16f, 0.42f, 0.3f, 255);
    }
    for (const Combat::Fil& f : c.fils) r.toile(f.a, f.b, 0.24f);
    for (const Combat::Fil& f : c.balles) r.toile(f.a, f.b, 0.035f, uint8_t(150 * f.reste / Combat::BALLE));
    for (const Combat::Etoile& x : c.etoiles) {
        if (x.relayee) continue;
        const float k = x.age / Combat::ETOILE, tour = x.p.x * 7 + x.p.z * 3;
        r.vignette(Rendu::E_ECLAT, x.p, x.taille * (0.55f + 0.6f * k), tour, uint8_t(255 * std::min(1.f, 2.2f * (1 - k))));
    }
}

inline void jauge(Texte& t, const Combat& c, V3 joueur, int largeur, bool du_jeu = false) {      // `du_jeu` : la vie est déjà montrée
    const float blanc[4] = {1, 1, 1, 1}, jaune[4] = {1, 0.85f, 0.3f, 1}, rouge[4] = {1, 0.35f, 0.25f, 1}, vide[4] = {0, 0, 0, 0.55f}, ombre[4] = {0, 0, 0, 0.75f};
    auto ligne = [&](float x, float y, float k, const std::string& s, const float* f) { t.ecrire(x + k * 0.6f, y + k * 0.6f, k, s, ombre); t.ecrire(x, y, k, s, f); };
    const int restants = c.restants();
    const float x = du_jeu ? 56 : float(largeur) - 340, haut = du_jeu ? 184.f : 48.f;
    if (!du_jeu && (restants || c.sante < Combat::SANTE || c.fete > 0)) {
        constexpr int CASES = 16;
        const int n = c.sante <= 0 ? 0 : std::max(1, int(c.sante / Combat::SANTE * CASES + 0.5f));
        for (int k = 0; k < 4; k++) {      // la jauge : des tirets empilés
            const float y = 12 + float(k) * 3;
            t.ecrire(x, y, 3, std::string(CASES, '-'), vide);
            if (n) t.ecrire(x, y, 3, std::string(size_t(n), '-'), c.sante > 35 ? blanc : rouge);
        }
    }
    char s[64];
    if (restants && !du_jeu) {                             // le jeu, lui, ne montre que ses repères
        const V3 e = c.centre() - joueur;
        const float d = std::sqrt(e.x * e.x + e.z * e.z);
        static const char* const NOMS[Combat::NB_SORTES + 1] = {"GUERRE DES GANGS", "BAGARRE", "VOL D'UN COMMERCE", "VOL A L'ARRACHE", "CAMBRIOLAGE"};
        if (d > 18) std::snprintf(s, sizeof s, "%s A %.0f M", c.sorte < 0 ? "BAGARRE" : NOMS[c.sorte], double(d));
        else std::snprintf(s, sizeof s, "ADVERSAIRES : %d", restants);
        ligne(x, haut, 2, s, jaune);
    } else if (c.fete > 0) ligne(x, haut, 2, "LA RUE EST CALME", jaune);
    if (c.a_terre() && !du_jeu) ligne(float(largeur) / 2 - 60, 260, 3, "A TERRE...", rouge);
}

}  // namespace sm2
