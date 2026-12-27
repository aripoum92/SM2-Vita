// Ce que les scripts du jeu ajoutent à l'image : jetons, marqueurs, bouées, lueurs ; puis leurs textes à l'écran.
#pragma once
#include "../../core/jauges.hpp"
#include "../../core/monde.hpp"
#include "../../core/police.hpp"
#include "carte_rendu.hpp"
#include "rendu.hpp"
#include "texte.hpp"
#include <algorithm>

namespace sm2 {

// Un arc électrique change de tracé vingt fois par seconde ; un faisceau reste droit. Un halo large, un cœur clair.
inline void arc(Rendu& r, const Monde::Corde& k, V3 oeil) {
    const V3 d = k.b - k.a, milieu = (k.a + k.b) * 0.5f - oeil;
    const float l = std::sqrt(scal(d, d));
    if (l < 0.05f || scal(milieu, milieu) > 150 * 150) return;
    const auto octet = [](float x) { return uint8_t(255 * std::min(1.f, std::max(0.f, x))); };
    const uint8_t halo[4] = {octet(k.teinte.x), octet(k.teinte.y), octet(k.teinte.z), 80}, coeur[4] = {octet(0.5f + k.teinte.x * 0.5f), octet(0.5f + k.teinte.y * 0.5f), octet(0.5f + k.teinte.z * 0.5f), 235};
    if (k.genre == Monde::Corde::FAISCEAU) { r.trait(k.a, k.b, 2 * k.epais, halo); r.trait(k.a, k.b, 0.6f * k.epais, coeur); return; }
    const V3 u = d * (1 / l), v = unite(vect(u, std::fabs(u.y) > 0.9f ? V3{1, 0, 0} : V3{0, 1, 0})), w = vect(u, v);
    uint32_t h = uint32_t(r.temps * 20) * 2654435761u + uint32_t(k.a.x * 31 + k.a.z * 17 + k.b.x * 13);
    const auto hasard = [&h] { h ^= h << 13; h ^= h >> 17; h ^= h << 5; return float(h & 0xFFFF) / 32768 - 1; };
    const int n = std::min(14, std::max(4, int(l)));
    const float jeu = std::min(0.22f * k.epais, 0.12f * l);
    for (int brin = 0; brin < 2; brin++) {
        V3 avant = k.a;
        for (int i = 1; i <= n; i++) {
            const float t = float(i) / float(n), large = jeu * (i == n ? 0.f : 1.f) * (brin ? 1.6f : 1.f);
            const V3 p = k.a + d * t + v * (hasard() * large) + w * (hasard() * large);
            if (!brin) r.trait(avant, p, 0.34f, halo);
            r.trait(avant, p, brin ? 0.05f : 0.1f, coeur);
            avant = p;
        }
    }
}

inline void montrer(Rendu& r, Monde& m, const Camera& cam) {
    const V3 oeil = cam.oeil;
    m.cadrer(cam.droite(), vect(cam.avant(), cam.droite()), cam.avant());
    m.montrer(oeil, cam.cap);
    for (const Objet& o : m.objets()) r.objet(o);
    for (const Lueur& l : m.lueurs()) r.lueur(l.centre, l.rayon, l.couleur);
    const size_t planches = m.particules.dessiner(oeil, cam.avant(), cam.droite(), vect(cam.avant(), cam.droite()));
    for (size_t k = 0; k < planches; k++) { const Particules::Planche& p = m.particules.planche(k); r.planche(p.lot, p.systeme->images, p.additif); }
    for (const Monde::Ruban& k : m.rubans()) {
        const auto octet = [](float x) { return uint8_t(255 * std::min(1.f, std::max(0.f, x))); };
        const uint8_t c[4] = {octet(k.teinte.x), octet(k.teinte.y), octet(k.teinte.z), octet(k.opaque)};
        r.ruban(k.points, k.epais, c);
    }
    for (const Monde::Corde& k : m.cordes()) {
        if (k.genre) { if (static const bool dit = std::getenv("ARCS") != nullptr; dit) std::printf("ARC %d %.1f %.1f %.1f > %.1f %.1f %.1f epais %.2f\n", k.genre, k.a.x, k.a.y, k.a.z, k.b.x, k.b.y, k.b.z, k.epais); arc(r, k, oeil); continue; }
        // une ficelle un peu molle
        const uint8_t blanc[4] = {118, 116, 110, 235};
        const V3 milieu = (k.a + k.b) * 0.5f - V3{0, 0.06f, 0};
        r.trait(k.a, milieu, 0.014f, blanc);
        r.trait(milieu, k.b, 0.014f, blanc);
    }
    V3 c;
    if (m.cible(c) && m.defi_en_cours()) {                      // la prochaine étape d'un défi se voit de loin
        const uint8_t colonne[4] = {100, 205, 255, 170};
        const V3 d = c - oeil;
        r.trait(c + V3{0, 1.5f, 0}, c + V3{0, 45, 0}, std::max(0.35f, std::sqrt(scal(d, d)) * 0.006f), colonne);
    }
}

// La police et le « N » du jeu, s'ils sont lisibles ; sinon, la petite police dessinée pour ce projet.
inline bool police_du_jeu(Archive& a, Texte& t, CarteRendu& c) {
    Paquet p;
    if (!a.charger("GAME", p)) return false;
    Image im;
    if (const Ressource* n = p.trouver("I_MINIMAP_N", R_TEXTURE)) if (lire_texture(p.vue(*n), im) == Lecture::OK) c.nord(im);
    Police police;
    Image lettres;
    const Ressource *f = p.trouver("I_NEUE", R_POLICE), *x = p.trouver("I_NEUE", R_TEXTURE);
    const bool ok = f && x && police.lire(p.vue(*f)) && lire_texture(p.vue(*x), lettres) == Lecture::OK && t.employer(police, lettres);
    Police boutons;
    Image dessins;
    f = p.trouver("I_BUTTON_ICONS", R_POLICE); x = p.trouver("I_BUTTON_ICONS", R_TEXTURE);
    if (f && x && boutons.lire(p.vue(*f)) && lire_texture(p.vue(*x), dessins) == Lecture::OK) t.boutons(boutons, dessins);
    return ok;
}

// L'écran d'ouverture d'un chapitre : textes aux places du disque, alignés à droite, dans la police des titres.
inline bool police_des_titres(Archive& a, Texte& t) {
    Police police;
    Image lettres;
    const auto p = a.partage("GAME");
    const Ressource *f = p ? p->trouver("I_SERPENTINE", R_POLICE) : nullptr, *x = p ? p->trouver("I_SERPENTINE", R_TEXTURE) : nullptr;
    return f && x && police.lire(p->vue(*f)) && lire_texture(p->vue(*x), lettres) == Lecture::OK && t.employer(police, lettres);
}
inline void titre_de_chapitre(Texte& t, const Monde& m, int L, int H) {
    const Monde::Bandeau& b = m.bandeau;
    if (!b.chapitre) return;
    const float kx = float(L) / 640, ky = float(H) / 480, vu = std::max(0.f, std::min({1.f, (b.t - 0.35f) / 0.4f, (Monde::BANDEAU - b.t) / 0.4f}));
    const float bleu[4] = {0.6f, 0.65f, 0.76f, vu}, jaune[4] = {0.9f, 0.82f, 0.25f, vu}, ombre[4] = {0, 0, 0, 0.7f * vu};
    auto droite = [&](float y, float taille, const std::string& s, const float* c) {
        while (taille > 1.5f && t.largeur(taille, s) > float(L) - 80) taille -= 0.1f;
        const float x = 590 * kx - t.largeur(taille, s);
        t.ecrire(x + 2, y * ky + 2, taille, s, ombre);
        t.ecrire(x, y * ky, taille, s, c);
    };
    droite(357, 2.7f, "CHAPITRE " + std::to_string(b.chapitre), bleu);
    droite(386, 4.1f, b.titre, jaune);
    droite(414, 2.6f, b.taches[0] + (b.taches[1].empty() ? "" : "   " + b.taches[1]), bleu);
}
// Le héros vu de face, d'en bas, pendant ce temps-là.
inline void camera_de_chapitre(Camera& c, const Joueur& j, const Terrain& t, float temps) {
    const V3 av = unite(V3{j.avant.x, 0, j.avant.z}), dr{av.z, 0, -av.x}, but = j.pieds + V3{0, 1.05f, 0} + dr * 0.28f;
    V3 d = av * (2.5f + temps * 0.05f) + dr * 0.75f + V3{0, -0.55f, 0};
    const float l = std::sqrt(scal(d, d));
    Impact i;
    if (t.collision.rayon(but, d, l + 0.3f, i)) d = d * std::max(0.35f, (i.distance - 0.3f) / l);
    c.oeil = but + d;
    c.cap = std::atan2(-d.x, -d.z);
    c.pente = std::asin(std::max(-1.f, std::min(1.f, -d.y / std::max(0.01f, std::sqrt(scal(d, d))))));
    c.champ = 52; c.roulis = 0; c.proche = 0.2f;
}

// Ce que montre la mini-carte ; les adversaires sont ramenés au bord quand ils sont loin.
inline void reperes(const Monde& m, const Combat& c, float portee, std::vector<ReperCarte>& l, bool tout = true) {
    static const uint8_t COULEURS[6][4] = {{255, 205, 40, 255}, {70, 225, 90, 255}, {90, 130, 255, 255}, {255, 90, 40, 255}, {100, 215, 255, 255}, {215, 110, 255, 255}};      // le dernier : les magasins
    static std::vector<Monde::Point> points;
    m.points_du_plan(portee, points, tout);
    l.clear();
    for (const Monde::Point& p : points) {
        const uint8_t* k = p.icone >= 0 ? teinte_indice(p.icone) : COULEURS[p.marque];
        l.push_back({p.ou, {k[0], k[1], k[2], k[3]}, p.marque == Monde::M_DELIT || p.marque == Monde::M_CIBLE});
    }
    const V3 h = m.pieds();
    auto ici = [&](V3 p) { p = p - h; return scal(p, p) < 40 * 40; };      // de plus loin, on ne voit que le lieu du délit
    const uint8_t* k = teinte_indice(Indice::BANDIT);
    for (const Adversaire& a : c.groupe) if (a.etat != Adversaire::HORS_COMBAT && (tout || ici(a.pieds))) l.push_back({a.pieds, {k[0], k[1], k[2], k[3]}, true});
}

// Coupe un texte en lignes d'au plus `n` lettres, aux espaces et aux « \n » écrits en toutes lettres dans les textes du jeu.
inline std::vector<std::string> couper(const std::string& s, size_t n) {
    std::vector<std::string> l;
    std::string ligne;
    size_t i = 0;
    while (i < s.size()) {
        const size_t j = std::min(s.find(' ', i), s.size());
        const std::string mot = s.substr(i, j - i);
        if (mot.compare(0, 2, "\\n") == 0) {
            if (!ligne.empty()) l.push_back(ligne);
            ligne.clear();
            i += 2;
            if (i < s.size() && s[i] == ' ') i++;
            continue;
        }
        if (!ligne.empty() && ligne.size() + 1 + mot.size() > n) { l.push_back(ligne); ligne.clear(); }
        if (!mot.empty()) ligne += (ligne.empty() ? "" : " ") + mot;
        i = j + 1;
    }
    if (!ligne.empty()) l.push_back(ligne);
    return l;
}

// Le cadre des textes du disque (text_game_box : 360 x 80 en bas à gauche) : la plus grande taille qui tient.
inline void texte_encadre(Texte& t, const std::string& s, int H, const float* c, const std::string& pied = "") {
    const float k = float(H) / 480, x = 46 * k, y = 354 * k, l = 348 * k, h = (pied.empty() ? 72.f : 62.f) * k;
    std::vector<std::string> lignes;
    float taille = 2.4f;
    for (; ; taille -= 0.1f) {
        lignes = couper(s, size_t(std::max(8.f, l / std::max(1.f, t.largeur(taille, s) / float(std::max<size_t>(1, s.size()))) * 1.02f)));
        bool tient = float(lignes.size()) * (7 * taille + 5) <= h + 5;
        for (const std::string& q : lignes) tient = tient && t.largeur(taille, q) <= l;
        if (tient || taille < 1.15f) break;
    }
    const float ombre[4] = {0, 0, 0, 0.8f}, jaune[4] = {0.9f, 0.82f, 0.25f, 1};
    for (size_t i = 0; i < lignes.size(); i++) { const float b = y + float(i) * (7 * taille + 5); t.ecrire(x + 1, b + 1, taille, lignes[i], ombre); t.ecrire(x, b, taille, lignes[i], c); }
    if (!pied.empty()) t.ecrire(x + l - t.largeur(1.3f, pied), y + 64 * k, 1.3f, pied, jaune);
}

// Un message du jeu au milieu de l'écran : le titre penché, le texte, puis OK, ou OUI et NON. `cadre` : le fond du disque est déjà posé.
inline void dialogue(Texte& t, Texte& titres, const Monde& m, int L, int H, bool cadre) {
    const Monde::Dialogue& d = m.dialogue;
    const float k = float(H) / 480, cx = float(L) / 2, large = 296 * k, taille = 2.05f * k, pas = 22 * k;
    const float blanc[4] = {0.94f, 0.94f, 0.94f, 1}, vif[4] = {1, 1, 1, 1}, jaune[4] = {1, 0.95f, 0.3f, 1}, terne[4] = {0.55f, 0.6f, 0.72f, 1}, fond[4] = {0.05f, 0.07f, 0.14f, 0.85f}, ombre[4] = {0, 0, 0, 0.8f};
    std::vector<std::string> lignes(1);
    for (size_t i = 0; i < d.texte.size();) {                     // mot à mot, à la largeur du panneau ; un saut de ligne du disque coupe aussi
        size_t f = d.texte.find_first_of(" \n", i);
        if (f == std::string::npos) f = d.texte.size();
        const std::string mot = d.texte.substr(i, f - i);
        if (!mot.empty()) {
            if (!lignes.back().empty() && t.largeur(taille, lignes.back() + " " + mot) > large) lignes.push_back("");
            lignes.back() += (lignes.back().empty() ? "" : " ") + mot;
        }
        if (f < d.texte.size() && d.texte[f] == '\n') lignes.push_back("");
        i = f + 1;
    }
    const float haut = (d.titre.empty() ? 0 : 40 * k) + float(lignes.size()) * pas + 38 * k;
    float y = float(H) / 2 - haut / 2;
    auto milieu = [&](Texte& p, float x, float yy, float g, const std::string& s, const float* c) { const float a = x - p.largeur(g, s) / 2; p.ecrire(a + k, yy + k, g, s, ombre); p.ecrire(a, yy, g, s, c); };
    if (!cadre) { t.debut(L, H); t.panneau(cx - 172 * k, float(H) / 2 - 136 * k, 344 * k, 272 * k, fond); t.fin(); }
    float g = 2.3f * k;
    while (g > k && titres.largeur(g, d.titre) > large) g -= 0.1f * k;
    const float bas = y + haut - 16 * k;
    titres.debut(L, H);
    if (!d.titre.empty()) milieu(titres, cx, y, g, d.titre, vif);
    if (d.question) for (int i = 0; i < 2; i++) milieu(titres, cx + (i ? 60 : -60) * k, bas, 2.2f * k, i ? m.texte(-177) : m.texte(-178), i == d.choix ? jaune : terne);
    else milieu(titres, cx, bas, 2.2f * k, m.texte(-176), jaune);
    titres.fin();
    if (!d.titre.empty()) y += 40 * k;
    t.debut(L, H);
    for (const std::string& s : lignes) { milieu(t, cx, y, taille, s, blanc); y += pas; }
    t.fin();
}

// Pendant une cinématique, en bas à droite : le bouton qui la passe.
inline void pour_passer(Texte& t, Texte& titres, const Monde& m, int L, int H) {
    std::string s = m.texte(-170);                                // « ~cross POUR PASSER »
    const size_t e = s.find(' ');
    if (e == std::string::npos) return;
    s = s.substr(e + 1);
    const float k = float(H) / 480, g = 1.8f * k, c[4] = {0.86f, 0.86f, 0.86f, 1}, blanc[4] = {1, 1, 1, 1}, ombre[4] = {0, 0, 0, 0.8f};
    const float x = 0.925f * float(L) - titres.largeur(g, s), y = 0.894f * float(H) - 3.5f * g;
    titres.debut(L, H); titres.ecrire(x + k, y + k, g, s, ombre); titres.ecrire(x, y, g, s, c); titres.fin();
    t.debut(L, H); t.ecrire(x - 34 * k, 0.894f * float(H) - 3.5f * 2.4f * k, 2.4f * k, T_CROIX, blanc); t.fin();
}

// `du_jeu` : les jauges du disque sont affichées ; les textes vont alors dans leur cadre.
// La gerbe d'une chute dans l'eau : une couronne qui monte et retombe, des gouttes, et deux ronds qui s'élargissent.
inline void gerbe(Rendu& r, const Monde& m) {
    if (m.eau.phase != 1 || m.eau.relayee) return;
    const float t = m.eau.t;
    const V3 o = m.eau.ou;
    for (int k = 0; k < 2; k++) if (const float a = t - 0.22f * float(k); a > 0 && a < 1.3f) r.flaque(o + V3{0, 0.03f * float(k + 1), 0}, 1.2f + 6 * a, float(k) * 1.3f, uint8_t(235 * (1 - a / 1.3f)));
    if (t < 0.8f) {
        const float h = 3.4f * t * (1 - t / 0.85f) * 2;
        r.vignette(Rendu::E_GERBE, o + V3{0, 0.35f + h * 0.6f, 0}, 1.5f + 3.6f * std::sqrt(t), 0.4f, uint8_t(255 * std::min(1.f, 3 * (0.8f - t))));
    }
    for (int k = 0; k < 18; k++) {
        const float a = float(k) * 2.399f, v = 1.6f + 0.13f * float(k % 7), y = (4.2f + 0.5f * float(k * 5 % 9)) * t - 6 * t * t;
        if (y > -0.2f) r.vignette(Rendu::E_ANNEAU, o + V3{std::sin(a) * v * t, y, std::cos(a) * v * t}, 0.22f + 0.02f * float(k % 5), a, 235);
    }
}

// Sous la jauge, en jaune : le total des points, et dessous ceux qui viennent de tomber.
inline void points_du_heros(Texte& t, const Monde& m, int H) {
    if (m.gain_reste <= 0) return;
    const float k = float(H) / 480, taille = 1.9f * k, ombre[4] = {0, 0, 0, 0.8f}, jaune[4] = {0.9f, 0.82f, 0.25f, std::min(1.f, m.gain_reste)};
    const std::string s[2] = {std::to_string(m.points), std::to_string(m.gain)};
    for (int i = 0; i < 2; i++) {
        const float x = 160 * k - t.largeur(taille, s[i]), y = (171 + 21 * float(i)) * k;
        t.ecrire(x + k, y + k, taille, s[i], ombre);
        t.ecrire(x, y, taille, s[i], jaune);
    }
}

// Ce qui s'écrit dans les cadres verts : les pizzas ou les écrans qui restent, le jeton ramassé. Et le nom du district, avec ses échos qui le rejoignent d'en haut.
inline void cadres_verts(Texte& t, const Monde& m, const EtatJauges& e, int L, int H) {
    const float k = float(H) / 480, ox = float(L) - 640 * k;
    auto centre = [&](float x, float y, float taille, const std::string& s, const float* c) {
        const float ombre[4] = {0, 0, 0, 0.8f * c[3]}, g = x - t.largeur(taille, s) / 2, h = y - 7 * taille;
        t.ecrire(g + 1.3f * k, h + 1.3f * k, taille, s, ombre);
        t.ecrire(g, h, taille, s, c);
    };
    const float jaune[4] = {0.9f, 0.82f, 0.25f, 1};
    if (e.pizzas > 0) centre(ox + 550 * k, 139 * k, 2.6f * k, std::to_string(e.pizzas), jaune);
    else if (e.compteur && !m.compteurs[1].texte.empty()) centre(ox + 550 * k, 139 * k, 2.6f * k, m.compteurs[1].texte, jaune);
    if (e.bonus >= 0) {
        float taille = 1.8f * k;
        while (taille > k && t.largeur(taille, m.bonus.nom) > 104 * k) taille -= 0.1f * k;
        centre(105 * k, 309 * k, taille, m.bonus.nom, jaune);
        centre(105 * k, 331 * k, 2 * k, std::to_string(m.bonus.n) + "/" + std::to_string(m.bonus.total), jaune);
    }
    auto marque = [&](float x, float y, const std::string& s) { centre(ox + x * k, (y + 9) * k, 2.4f * k, s, jaune); };
    if (e.cadre_vert == EtatJauges::COMPTE) marque(544, 58, m.compteurs[0].texte);
    if (e.cadre_vert == EtatJauges::MARQUES) { marque(555, 58, std::to_string(m.marques[0])); marque(555, 88, std::to_string(m.marques[1])); }
    const Monde::Pancarte& p = m.pancarte;
    if (p.t < Monde::PANCARTE && !p.nom.empty() && m.annonce.empty()) {
        const float vu = std::max(0.f, std::min({1.f, p.t / 0.25f, (Monde::PANCARTE - p.t) / 0.3f})), c = std::fmod(p.t, 1.15f) / 0.9f, taille = 2.6f * k;
        for (int i = 2; i > 0 && c < 1; i--) {
            const float f[4] = {1, 1, 1, vu * 0.4f * (1 - c)};
            t.ecrire(float(L) / 2 - t.largeur(taille, p.nom) / 2, (39 - 18 * float(i) * (1 - c)) * k, taille, p.nom, f);
        }
        const float blanc[4] = {1, 1, 1, vu};
        centre(float(L) / 2, 39 * k + 7 * taille, taille, p.nom, blanc);
    }
}

// Leurs libellés, dans la police droite.
inline void libelles_verts(Texte& t, const Monde& m, const EtatJauges& e, int L, int H) {
    const float k = float(H) / 480, ox = float(L) - 640 * k, ombre[4] = {0, 0, 0, 0.8f}, blanc[4] = {1, 1, 1, 1};
    auto ecrire = [&](float x, float y, float cote, const std::string& s, float place) {      // cote : 1 calé à droite, 0,5 centré
        float taille = 2.1f * k;
        while (taille > k && t.largeur(taille, s) > place * k) taille -= 0.1f * k;
        const float g = ox + x * k - t.largeur(taille, s) * cote, h = y * k - 3.5f * taille;
        t.ecrire(g + 1.2f * k, h + 1.2f * k, taille, s, ombre);
        t.ecrire(g, h, taille, s, blanc);
    };
    if (e.cadre_vert == EtatJauges::COMPTE) ecrire(502, 59, 1, m.compteurs[0].nom, 144);
    if (e.cadre_vert == EtatJauges::MARQUES) { ecrire(522, 58, 1, "SPIDER-MAN", 114); ecrire(522, 89, 1, "QUENTIN BECK", 114); }
    if (e.cadre_vert == EtatJauges::COUPS) ecrire(443, 66, 0.5f, "COUPS", 54);
}

// La distance au-dessus de chaque repère, en mètres avec une décimale, de sa couleur.
inline void metres(Texte& t, const std::vector<Indice>& l, int H) {
    const float k = float(H) / 480, taille = 1.7f * k, ombre[4] = {0, 0, 0, 0.8f};
    for (const Indice& i : l) {
        if (i.metres < 0) continue;
        char s[16];
        std::snprintf(s, sizeof s, "%.1f", double(i.metres));
        const uint8_t* c = teinte_indice(i.icone);
        const float f[4] = {float(c[0]) / 255, float(c[1]) / 255, float(c[2]) / 255, 1}, x = i.x - t.largeur(taille, s) / 2, y = i.y - 25 * k - 7 * taille / 2;
        t.ecrire(x + 1.2f * k, y + 1.2f * k, taille, s, ombre);
        t.ecrire(x, y, taille, s, f);
    }
}

inline void messages(Texte& t, const Monde& m, V3 pieds, float cap, int L, int H, bool du_jeu = false) {
    const float blanc[4] = {1, 1, 1, 1}, jaune[4] = {1, 0.85f, 0.3f, 1}, rouge[4] = {1, 0.35f, 0.25f, 1}, fond[4] = {0.02f, 0.04f, 0.1f, 0.72f}, ombre[4] = {0, 0, 0, 0.75f};
    const float l = float(L), h = float(H);
    if (const float reste = du_jeu ? -1 : m.jauge_vehicule(); reste >= 0) {      // ce que tient encore la voiture à arrêter
        const float large = 220, x = (l - large) / 2, plein[4] = {1, 0.45f + 0.4f * reste, 0.2f, 0.95f};
        t.panneau(x - 4, 18, large + 8, 18, fond);
        t.panneau(x, 22, large * reste, 10, plein);
    }
    auto milieu = [&](float y, float k, const std::string& s, const float* c) {
        const float large = t.largeur(k, s), x = (l - large) / 2;
        t.panneau(x - 10, y - 8, large + 20, 7 * k + 16, fond);
        t.ecrire(x + k * 0.6f, y + k * 0.6f, k, s, ombre);
        t.ecrire(x, y, k, s, c);
    };
    auto plusieurs = [&](float bas, float k, const std::string& s, const float* c, size_t large = 66) {      // lignes empilées, la dernière à `bas`
        const std::vector<std::string> lignes = couper(s, large);
        for (size_t i = 0; i < lignes.size(); i++) milieu(bas - float(lignes.size() - 1 - i) * (7 * k + 12), k, lignes[i], i ? blanc : c);
    };
    char s[96];
    for (const auto& k : m.compteurs)                     // sous le temps s'il court, sinon à sa place
        if (k.visible && !k.texte.empty() && !(du_jeu && !m.arcade())) { milieu(m.chrono.visible ? 56.f : 16.f, 3, k.texte, blanc); break; }
    if (m.chrono.visible && !du_jeu) {
        const int c = int(m.chrono.t * 100), o = int(m.defi_objectif());
        if (m.defi_en_cours()) std::snprintf(s, sizeof s, "%d:%02d.%02d / %d:%02d", c / 6000, c / 100 % 60, c % 100, o / 60, o % 60);
        else std::snprintf(s, sizeof s, "%d:%02d", c / 6000, c / 100 % 60);
        milieu(16, 3, s, m.defi_en_cours() ? (m.chrono.t <= float(o) ? blanc : rouge) : m.chrono.teinte >= 2 ? rouge : m.chrono.teinte == 1 ? jaune : blanc);
        V3 c3;
        if (m.cible(c3)) {
            const V3 d = c3 - pieds;
            const float devant = d.x * std::sin(cap) + d.z * std::cos(cap), droite = d.x * std::cos(cap) - d.z * std::sin(cap);
            const char* ou = devant > std::fabs(droite) ? "" : std::fabs(droite) > -devant ? (droite > 0 ? ", A DROITE" : ", A GAUCHE") : ", DERRIERE";
            std::snprintf(s, sizeof s, "%s A %.0f M%s", m.defi_en_cours() ? "ETAPE" : "BUT", double(std::sqrt(scal(d, d))), ou);
            milieu(56, 2, s, jaune);
        }
    }
    const bool bulle = m.bulle_reste > 0 && !m.bulle.empty();
    if (du_jeu && (bulle || !m.consigne.empty())) texte_encadre(t, bulle ? m.bulle : m.consigne, H, blanc, bulle ? T_CARRE " : FERMER" : "");
    else if (!m.consigne.empty()) plusieurs(h - 60, 2, m.consigne, jaune);
    if (m.grand_reste > 0 && !m.grand.empty()) milieu(h * 0.36f, 5, m.grand, jaune);
    if (!m.annonce.empty() && !(du_jeu && m.bonus.icone >= 0)) milieu(du_jeu && m.chrono.visible ? 130.f : 96.f, 3, m.annonce, jaune);
    if (m.gain_reste > 0 && !du_jeu) milieu(m.annonce.empty() ? 96 : 138, 2, "+" + std::to_string(m.gain) + "   TOTAL " + std::to_string(m.points) + " POINTS", blanc);
    if (bulle && !du_jeu) {
        const std::vector<std::string> lignes = couper(m.bulle, 66);
        const float haut = float(lignes.size()) * 20 + 40, y = h - 24 - haut, x = (l - 66 * 12) / 2;
        t.panneau(x - 16, y, 66 * 12 + 32, haut, fond);
        for (size_t i = 0; i < lignes.size(); i++) t.ecrire(x, y + 14 + float(i) * 20, 2, lignes[i], blanc);
        t.ecrire(x + 66 * 12 - 118, y + haut - 16, 1.4f, T_CARRE " : FERMER", jaune);
    } else if (!bulle && m.invite.empty() && m.consigne.empty() && !m.conseil.empty()) plusieurs(h - 60, 2, m.conseil, jaune, 44);
    else if (du_jeu && m.invite_courte()) {               // le cartouche vert du jeu : le bouton à gauche, le mot à droite
        const float k = h / 480, ox = (l - 640 * k) / 2, texte[4] = {0.93f, 0.90f, 0.35f, 1};
        const size_t deux = m.invite.find(" : ");
        std::string mot = deux == std::string::npos ? m.invite : m.invite.substr(deux + 3), bouton = deux == std::string::npos ? "" : m.invite.substr(0, deux);
        float taille = 2.1f * k;
        while (taille > k && t.largeur(taille, mot) > 116 * k) taille -= 0.1f * k;
        const float tx = ox + 341 * k - t.largeur(taille, mot) / 2, ty = 135 * k - 3.5f * taille, gros = 2.7f * k;
        t.ecrire(ox + 258 * k - t.largeur(gros, bouton) / 2, 135 * k - 3.5f * gros, gros, bouton, blanc);
        t.ecrire(tx + 1.2f * k, ty + 1.2f * k, taille, mot, ombre);
        t.ecrire(tx, ty, taille, mot, texte);
    }
    else if (!bulle && !m.invite.empty()) plusieurs(h - 110, m.invite.size() > 40 ? 2.f : 3.f, m.invite, jaune);
}

}  // namespace sm2
