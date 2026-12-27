// L'affichage du jeu à l'écran : jauges du disque, et ce qu'elles doivent montrer. Un appel d'affichage par image, deux d'ordinaire.
#pragma once
#include "../../core/jauges.hpp"
#include "../../core/monde.hpp"
#include "gl.hpp"
#include "rendu.hpp"
#include "texte.hpp"

namespace sm2 {

class JaugesRendu {
public:
    // Faux si le disque n'a pas l'affichage du jeu : l'appelant garde alors ses propres jauges.
    bool preparer(Archive& a) {
        std::map<std::string, Image> images;
        const bool ok = jauges.preparer(a, images);
        for (auto& i : images) {
            unsigned& t = textures_[i.first];
            glGenTextures(1, &t);
            glBindTexture(GL_TEXTURE_2D, t);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, i.second.l, i.second.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, i.second.rgba.data());
            for (auto f : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, f, GL_LINEAR);
            for (auto f : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, f, GL_CLAMP_TO_EDGE);
        }
        return ok;
    }
    bool pret() const { return jauges.pret(); }

    void observer(const Monde& m, const Combat& c, const Joueur& j, float dt) {
        etat = EtatJauges();
        heros_ = j.pieds;
        etat.sante = c.sante / Combat::SANTE;
        etat.elan = j.charge;
        etat.heros = c.heros;
        etat.reflexes = c.reflexes;
        etat.boss = m.jauge_boss(etat.icone);
        etat.voiture = m.jauge_vehicule();
        etat.mysterio = m.grande_vie;
        etat.poursuite = m.poursuite;
        if (m.bandeau.chapitre) etat.bandeau = std::min({1.f, m.bandeau.t / 0.6f, (Monde::BANDEAU - m.bandeau.t) / 0.5f});
        etat.cadre = !m.consigne.empty() || (m.bulle_reste > 0 && !m.bulle.empty());
        if (m.chrono.visible) {
            const bool course = m.defi_en_cours() && m.defi_objectif() > 0;
            etat.chrono = m.chrono.t;
            etat.teinte = course ? (m.chrono.t > m.defi_objectif() ? 2 : 0) : m.chrono.teinte;
            etat.compte = course ? std::max(0.f, 1 - m.chrono.t / m.defi_objectif()) : m.chrono.rebours && m.chrono.plein > 0 ? std::min(1.f, m.chrono.t / m.chrono.plein) : -1;
        }
        etat.pizzas = m.pizzas;
        etat.etat_pizzas = m.etat_pizzas;
        etat.bonus = m.bonus.icone;
        if (m.compteurs[1].visible && !m.arcade()) etat.compteur = 2;
        etat.cadre_vert = m.marques_visibles ? EtatJauges::MARQUES : m.coups_visibles ? EtatJauges::COUPS : m.compteurs[0].visible && !m.arcade() && etat.boss < 0 ? EtatJauges::COMPTE : EtatJauges::SANS;
        etat.coups = m.coups_encaisses();
        etat.invite = m.invite_courte();
        etat.nu = m.sans_jauges();
        jauges.avancer(etat, dt);
    }

    // Les repères des scripts et les adversaires, projetés à l'écran ; hors champ, tenus au bord avec leur flèche. Après `observer`.
    void reperer(const Monde& m, const Combat& c, const Camera& cam, const Collision& murs, int L, int H) {
        etat.indices.clear();
        const V3 av = cam.avant(), dr = cam.droite(), ha = vect(av, dr);
        const float f = float(H) / 2 / std::tan(cam.champ * 3.14159265f / 360), mx = float(L) / 2 - float(H) * 0.11f, my = float(H) / 2 - float(H) * 0.12f;
        auto poser = [&](V3 p, int icone, bool metres = false, float perdu = 0) {
            const V3 d = p - cam.oeil;
            const float x = scal(d, dr), y = scal(d, ha), z = scal(d, av);
            Indice i;
            i.icone = icone;
            i.perdu = perdu;
            // Un seul rayon par image, à tour de rôle : ce qui est masqué, ou trop loin pour qu'on en juge, a son cercle en pointillés.
            // Chacun garde son état tant que trois rayons de suite n'ont pas dit le contraire : le cercle ne clignote pas au ras d'un mur.
            const size_t rang = etat.indices.size();
            size_t q = 0;
            while (q < masques_.size() && !(masques_[q].icone == icone && !masques_[q].vu && ecart(masques_[q].p - p) < 6)) q++;
            const bool neuf = q == masques_.size();
            if (neuf) masques_.push_back({p, icone, true, false, 0});
            Masque& k_ = masques_[q];
            k_.p = p; k_.vu = true;
            if (rang == tour_ || neuf) {
                const float l = std::sqrt(scal(d, d));
                Impact im;
                const bool cache = l > 160 || (l > 3 && murs.rayon(cam.oeil, d, l - 1.5f, im));
                k_.contre = cache == k_.cache ? 0 : k_.contre + 1;
                if (neuf || k_.contre >= 3) { k_.cache = cache; k_.contre = 0; }
            }
            i.cache = k_.cache;
            if (metres || icone == Indice::HISTOIRE || icone == Indice::OBJECTIF) i.metres = ecart(p - heros_);
            if (z > 0.5f && std::fabs(x / z * f) < mx && std::fabs(y / z * f) < my) { i.x = float(L) / 2 + x / z * f; i.y = float(H) / 2 - y / z * f; }
            else {
                const float n = std::max(0.01f, std::sqrt(x * x + y * y)), a = x / n, b = -y / n;
                i.dehors = true; i.derriere = z < 0;
                i.angle = std::atan2(b, a);
                const float k = 1 / std::sqrt(a * a / (mx * mx) + b * b / (my * my));
                i.x = float(L) / 2 + a * k; i.y = float(H) / 2 + b * k;
                if (i.x < float(H) * 0.36f && i.y < float(H) * 0.38f) i.y = float(H) * 0.38f;                  // pas sur la jauge
            }
            etat.indices.push_back(i);
        };
        if (cam.champ <= 0) return;
        for (const Monde::Poi& p : m.pois()) if (p.icone >= 0 && p.icone < Indice::SORTES ) poser(p.ou + V3{0, p.pose ? 0 : 1.6f, 0}, p.icone, p.metres);
        V3 la;
        std::string nom;
        if (!m.delit_en_cours() && m.rendez_vous(la, nom)) poser(la + V3{0, 1.6f, 0}, Indice::ROND);                                      // la tâche du chapitre : aller là
        if (V3 q; m.demande_en_ville(q)) for (V3 la : m.appels()) poser(la + V3{0, 2.2f, 0}, Indice::PARLER);                                      // quelqu'un appelle à l'aide
        int n = 0;
        for (const Adversaire& a : c.groupe) if (a.etat != Adversaire::HORS_COMBAT && !a.gele && n < 6) {
            const V3 d = a.pieds - cam.oeil;
            if (scal(d, d) < 45 * 45 && scal(a.pieds - heros_, a.pieds - heros_) < 40 * 40) {      // de plus loin, le script ne montre que le lieu
                poser(a.pieds + V3{0, 2.35f, 0}, Indice::BANDIT, false, std::min(1.f, std::max(0.f, 1 - a.sante / 100))); n++; }
        }
        for (size_t q = 0; q < masques_.size();) { if (masques_[q].vu) masques_[q++].vu = false; else masques_.erase(masques_.begin() + long(q)); }
        if (++tour_ >= etat.indices.size()) tour_ = 0;
    }

    // Entre Texte::debut et Texte::fin de l'appelant exclus : le repère en points est posé ici.
    void dessiner(int L, int H) { jauges.composer(etat, L, H, traces_); poser(L, H); }
    void dialogue(int L, int H) { jauges.dialogue(L, H, traces_); poser(L, H); }

    Jauges jauges;
    EtatJauges etat;
    int appels = 0;

private:
    void poser(int L, int H) {
        appels = 0;
        if (traces_.empty()) return;
        glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, L, H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
        for (const Jauges::Trace& t : traces_) {
            auto i = textures_.find(t.image);
            if (!t.image.empty() && i == textures_.end()) continue;
            points_.clear();
            for (const Jauges::Point& p : t.p) points_.push_back({p.x, p.y, 0, p.u, p.v, {p.c[0], p.c[1], p.c[2], p.c[3]}});
            if (i != textures_.end()) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, i->second); glEnableClientState(GL_TEXTURE_COORD_ARRAY); }
            else { glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY); }
            glVertexPointer(3, GL_FLOAT, sizeof(Point), &points_[0].x);
            glTexCoordPointer(2, GL_FLOAT, sizeof(Point), &points_[0].u);
            glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Point), points_[0].c);
            tracer_triangles(0, int(points_.size()));
            appels++;
        }
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);      // le réglage de la ville
    }
    static float ecart(V3 v) { return std::sqrt(scal(v, v)); }
    V3 heros_;
    struct Point { float x, y, z, u, v; uint8_t c[4]; };
    std::map<std::string, unsigned> textures_;
    std::vector<Jauges::Trace> traces_;
    std::vector<Point> points_;
    struct Masque { V3 p; int icone; bool cache, vu; int contre; };
    std::vector<Masque> masques_;
    size_t tour_ = 0;
};

}  // namespace sm2
