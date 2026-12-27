#include "jauges.hpp"
#include <algorithm>
#include <cmath>

namespace sm2 {

constexpr float Jauges::PALIERS[3];

namespace {
constexpr float PI = 3.14159265f;
constexpr float FLECHE = PI / 2;                                // la flèche du disque vise vers le haut
const uint8_t BLANC[4] = {255, 255, 255, 255};
// Couleurs que l'exécutable donne à la jauge (0x374D00), rangées bleu, vert, rouge : la vie qui vient de partir, puis les trois paliers
// et le reflet de la jauge des réflexes d'araignée. Bleue, comme sur les captures du joueur (30, 42, 120).
const uint8_t PERDUE[4] = {205, 154, 164, 255};
const uint8_t HEROS[4][4] = {{25, 45, 130, 255}, {60, 82, 138, 255}, {69, 139, 162, 255}, {136, 180, 200, 255}};

Jauges::Trace& vers(std::vector<Jauges::Trace>& l, const std::string& image) {
    if (l.empty() || l.back().image != image) l.push_back({image, {}});
    return l.back();
}
}  // namespace

const uint8_t* teinte_indice(int icone) {
    static const uint8_t T[Indice::SORTES][4] = {{70, 240, 96, 255}, {250, 236, 80, 255}, {236, 44, 48, 255}, {250, 236, 80, 255}, {116, 186, 255, 255},
                                                 {250, 236, 80, 255}, {250, 236, 80, 255}, {250, 236, 80, 255}, {250, 236, 80, 255}, {240, 240, 240, 255}};
    return T[icone >= 0 && icone < Indice::SORTES ? icone : int(Indice::ROND)];
}

bool Jauges::preparer(Archive& a, std::map<std::string, Image>& images) {
    auto prendre = [&](const char* paquet, const char* panneau, const char* image, Panneaux& ou) {
        Paquet p;
        if (!a.charger(paquet, p)) return false;
        const Ressource *r = p.trouver(panneau, 0x0E), *t = p.trouver(image, R_TEXTURE);
        Image im;
        if (!r || !t || !ou.lire(p.vue(*r)) || lire_texture(p.vue(*t), im) != Lecture::OK) { ou = Panneaux(); return false; }
        images[image] = std::move(im);
        return true;
    };
    const bool ok = prendre("GAME", "IGO_GAUGE", "I_IGO_GAUGE", base_);
    if (ok) {
        Paquet p;
        if (a.charger("GAME", p)) if (const Ressource* r = p.trouver("CHAPTER_TITLES", 0x0E)) chapitre_.lire(p.vue(*r));
        for (const char* n : {"I_POI_01", "I_POI_02", "I_BC_DISTANCE_GAUGE"}) {
            const Ressource* t = p.trouver(n, R_TEXTURE);
            Image im;
            if (t && lire_texture(p.vue(*t), im) == Lecture::OK) images[n] = std::move(im);
        }
    }
    Paquet p;
    if (a.charger("GAME", p)) {
        const Ressource *f = p.trouver("I_ZEROES", R_POLICE), *t = p.trouver("I_ZEROES", R_TEXTURE);
        Image im;
        if (f && t && zeros_.lire(p.vue(*f)) && lire_texture(p.vue(*t), im) == Lecture::OK) { zeros_l_ = std::max(1, im.l); zeros_h_ = std::max(1, im.h); images["I_ZEROES"] = std::move(im); }
        if (const Ressource* r = p.trouver("IGO_3D_BONUS_ICON_GAUGE", 0x0E)) bonus_.lire(p.vue(*r));
        for (const char* n : {"I_PIZZA_COUNTER", "I_3D_BONUS_ICONS", "I_GREEN_BOX_TRIM"}) {
            const Ressource* q = p.trouver(n, R_TEXTURE);
            Image i;
            if (q && lire_texture(p.vue(*q), i) == Lecture::OK) images[n] = std::move(i);
        }
    }
    if (a.charger("PK_LM_PIZZA_DELIV", p = Paquet())) {
        if (const Ressource* r = p.trouver("IGO_PIZZA_COUNTER", 0x0E)) compteur_.lire(p.vue(*r));
        for (const char* n : {"I_PIZZA_COUNTER_ICON", "I_PIZZA_COUNTER_ICON_LEV", "I_MONITOR_COUNTER_ICON", "I_CAMERA_COUNTER_ICON"}) {
            const Ressource* q = p.trouver(n, R_TEXTURE);
            Image i;
            if (q && lire_texture(p.vue(*q), i) == Lecture::OK) images[n] = std::move(i);
        }
    }
    // Ces deux-là sont rangés avec les missions qui s'en servent ; les copies sont les mêmes.
    prendre("PK_STORY_05B", "IGO_GAUGE_BOSS", "I_IGO_GAUGE_BOSS", boss_);
    prendre("PK_VM_CARJACK_00", "IGO_CAR_HEALTH_METER", "I_CAR_HEALTH_METER", voiture_);
    p = Paquet();
    const Ressource* r = a.charger("PK_STORY_29", p) ? p.trouver("IGO_MYSTERIO_HB", 0x0E) : nullptr;
    if (r && mysterio_.lire(p.vue(*r)))
        for (const char* n : {"I_MYSTERIO_HB_FRAME", "I_MYSTERIO_HB_BAR"}) {
            const Ressource* t = p.trouver(n, R_TEXTURE);
            Image im;
            if (t && lire_texture(p.vue(*t), im) == Lecture::OK) images[n] = std::move(im);
        }
    return ok;
}

void Jauges::avancer(const EtatJauges& e, float dt) {
    temps_ += dt;
    auto suivre = [&](float& t, float v) { t = v >= t ? v : std::max(v, t - 0.35f * dt); };
    suivre(traine_, e.sante);
    suivre(traine_boss_, e.boss < 0 ? 1 : e.boss);
}

Jauges::Pose Jauges::pose(Bord b, int L, int H) {
    const float k = float(H) / 480;
    return {k, b == GAUCHE ? 0 : b == DROITE ? float(L) - 640 * k : (float(L) - 640 * k) / 2, 0};
}

void Jauges::secteur(const Panneau& p, float debut, float fin, const uint8_t c[4], const Pose& q, std::vector<Trace>& l, const std::string& image) {
    const Panneau::Rond& r = p.rond;
    if (!r.oui || std::fabs(fin - debut) < 0.002f) return;
    std::vector<Point>& v = vers(l, image).p;
    const int n = std::max(2, int(std::fabs(fin - debut) / 0.16f) + 1);
    const float large = 1 / std::cos((fin - debut) / float(n) / 2);      // la corde passe au ras de l'arc, pas dedans
    auto point = [&](float a, float k) {
        const float x = std::cos(a) * k, y = std::sin(a) * k;
        return Point{q.ox + (r.x + x * r.rx) * q.k, q.oy + (r.y + y * r.ry) * q.k, r.u + x * r.ru, r.v + y * r.rv, {c[0], c[1], c[2], c[3]}};
    };
    const Point m = point(0, 0);
    for (int i = 0; i < n; i++) {
        v.push_back(m);
        v.push_back(point(debut + (fin - debut) * float(i) / float(n), large));
        v.push_back(point(debut + (fin - debut) * float(i + 1) / float(n), large));
    }
}

void Jauges::droit(const Panneau& p, const Pose& q, std::vector<Trace>& l, const std::string& image, const uint8_t* c, float part) {
    for (const Piece& m : p.pieces) {
        std::vector<Point>& v = vers(l, m.texturee ? image : std::string()).p;
        Point t[4];
        for (int i = 0; i < 4; i++) {
            const Piece::Point& s = m.p[i];
            const float x = i < 2 ? s.x : m.p[i - 2].x + (s.x - m.p[i - 2].x) * part;
            t[i] = {q.ox + x * q.k, q.oy + s.y * q.k, s.u, s.v, {s.c[0], s.c[1], s.c[2], s.c[3]}};
            if (c) for (int j = 0; j < 4; j++) t[i].c[j] = uint8_t(int(t[i].c[j]) * c[j] / 255);
        }
        v.insert(v.end(), {t[0], t[1], t[2], t[2], t[1], t[3]});
    }
}

// Les chiffres penchés du chronomètre ; `bas` : le pied de la ligne.
void Jauges::chiffres(std::vector<Trace>& l, const std::string& s, float x, float bas, float k, const uint8_t c[4]) const {
    std::vector<Point>& v = vers(l, "I_ZEROES").p;
    for (char q : s) {
        const Glyphe* g = zeros_.glyphe(uint8_t(q));
        if (!g) continue;
        const float x0 = x + float(g->gx) * k, y0 = bas + (float(g->gy) - float(zeros_.hauteur)) * k, x1 = x0 + float(g->l) * k, y1 = y0 + float(g->h) * k;
        const float u0 = float(g->x) / float(zeros_l_), v0 = float(g->y) / float(zeros_h_), u1 = float(g->x + g->l) / float(zeros_l_), v1 = float(g->y + g->h) / float(zeros_h_);
        const Point t[4] = {{x0, y0, u0, v0, {c[0], c[1], c[2], c[3]}}, {x1, y0, u1, v0, {c[0], c[1], c[2], c[3]}}, {x0, y1, u0, v1, {c[0], c[1], c[2], c[3]}}, {x1, y1, u1, v1, {c[0], c[1], c[2], c[3]}}};
        v.insert(v.end(), {t[0], t[1], t[2], t[2], t[1], t[3]});
        x += float(g->avance) * k;
    }
}

// Ordre du fond vers l'avant, d'après les profondeurs du fichier : ombre, élan, vie, jauge de héros, cadre, araignée.
void Jauges::dialogue(int L, int H, std::vector<Trace>& l) const {
    l.clear();
    if (!pret()) return;
    const Pose q = pose(CENTRE, L, H);
    auto poser = [&](const std::string& n) { if (const Panneau* p = base_.trouver(n)) droit(*p, q, l, "I_IGO_GAUGE"); };
    poser("db_back");
    for (int k = 1; k <= 10; k++) poser(std::string("db_frame_") + (k < 10 ? "0" : "") + std::to_string(k));
}

void Jauges::composer(const EtatJauges& e, int L, int H, std::vector<Trace>& l) const {
    l.clear();
    if (e.bandeau >= 0) {                                  // seul à l'écran, d'un bord à l'autre
        const float ky = float(H) / 480, kx = float(L) / 640;
        for (const char* n : {"blue_box", "line"}) if (const Panneau* p = chapitre_.trouver(n)) {
            droit(*p, {1, 0, 0}, l, "");
            for (size_t i = l.back().p.size() - p->pieces.size() * 6; i < l.back().p.size(); i++) { Point& q = l.back().p[i]; q.x *= kx * std::min(1.f, e.bandeau * 1.5f); q.y *= ky; q.c[3] = uint8_t(float(q.c[3]) * std::min(1.f, e.bandeau)); }
        }
        return;
    }
    auto de = [&](const Panneaux& p, const std::string& n, auto&& f) { if (const Panneau* x = p.trouver(n)) f(*x); };
    if (pret()) {
        const Pose q = pose(GAUCHE, L, H);
        const std::string im = "I_IGO_GAUGE";
        for (const Indice& x : e.indices) {
            static const char* const NOMS[Indice::SORTES] = {"civ_talk", "civ_trouble", "badguy", "objective", "story", "voluntary", "shenanigan", "emergency_vehicle", "camera", "misc_circle"};
            if (x.icone < 0 || x.icone >= Indice::SORTES) continue;
            const uint8_t* c = teinte_indice(x.icone);
            const bool pointille = x.cache, seconde = x.icone >= Indice::HISTOIRE && x.icone != Indice::URGENCE;
            constexpr float TAILLE = 1.05f;
            // Tous sont décrits autour de (160, 240) ; tourner n'a de sens que pour la flèche.
            auto autour = [&](const std::string& n, const std::string& image, const uint8_t* teinte, float taille, float angle) {
                const Panneau* p = base_.trouver(n);
                if (!p) return;
                const float ca = std::cos(angle), sa = std::sin(angle), k = q.k * taille;
                for (const Piece& m : p->pieces) {
                    Point t[4];
                    for (int i = 0; i < 4; i++) {
                        const float dx = (m.p[i].x - 160) * k, dy = (m.p[i].y - 240) * k;
                        t[i] = {x.x + dx * ca - dy * sa, x.y + dx * sa + dy * ca, m.p[i].u, m.p[i].v, {teinte[0], teinte[1], teinte[2], teinte[3]}};
                    }
                    std::vector<Point>& v = vers(l, image).p;
                    v.insert(v.end(), {t[0], t[1], t[2], t[2], t[1], t[3]});
                }
            };
            // Le cercle d'un bandit blessé, taillé en parts : jaune en haut, rouge pour ce qu'il lui reste.
            auto entame = [&](const char* n, const std::string& image) {
                const Panneau* p = base_.trouver(n);
                if (!p) return;
                const uint8_t* perte = teinte_indice(Indice::OBJECTIF);
                for (const Piece& m : p->pieces) {
                    const float ex = m.p[1].x - m.p[0].x + m.p[2].x - m.p[0].x, ey = m.p[1].y - m.p[0].y + m.p[2].y - m.p[0].y;
                    if (std::fabs(ex) < 0.01f || std::fabs(ey) < 0.01f) continue;
                    const bool droite = std::fabs(m.p[1].x - m.p[0].x) > std::fabs(m.p[1].y - m.p[0].y);
                    const Piece::Point &h = m.p[droite ? 1 : 2], &w = m.p[droite ? 2 : 1];
                    auto point = [&](float a, float r, const uint8_t* t) {
                        const float px = 160 + std::sin(a) * r, py = 240 - std::cos(a) * r, s = (px - m.p[0].x) / ex, u = (py - m.p[0].y) / ey;
                        return Point{x.x + (px - 160) * q.k * TAILLE, x.y + (py - 240) * q.k * TAILLE, m.p[0].u + (h.u - m.p[0].u) * s + (w.u - m.p[0].u) * u, m.p[0].v + (h.v - m.p[0].v) * s + (w.v - m.p[0].v) * u, {t[0], t[1], t[2], t[3]}};
                    };
                    std::vector<Point>& v = vers(l, image).p;
                    const float r = std::fabs(ex) / 2;
                    for (int cote = -1; cote <= 1; cote += 2) for (int part = 0; part < 2; part++) {
                        const float d = part ? x.perdu * PI : 0, f = part ? PI : x.perdu * PI;
                        const int parts = std::max(1, int((f - d) / 0.5f) + 1);
                        const uint8_t* t = part ? c : perte;
                        for (int i = 0; i < parts && f > d; i++) {
                            const float a = (d + (f - d) * float(i) / float(parts)) * float(cote), z = (d + (f - d) * float(i + 1) / float(parts)) * float(cote);
                            v.insert(v.end(), {point(0, 0, t), point(a, r * 1.04f, t), point(z, r * 1.04f, t)});
                        }
                    }
                }
            };
            const float taille = pointille ? 1.45f : TAILLE;
            if (x.dehors) autour(x.derriere ? "poi_asset_offscreen_behind" : "poi_asset_offscreen", im, c, taille * 0.85f, x.angle + FLECHE);
            if (pointille) autour("poi_asset_circle_dotted", im, c, taille, 0);
            else if (x.perdu > 0) entame("poi_asset_circle", "I_POI_01");
            else autour("poi_asset_circle", "I_POI_01", c, taille, 0);
            autour(std::string("poi_icon_") + NOMS[x.icone], seconde ? "I_POI_02" : "I_POI_01", c, taille * 0.8f, 0);
        }
        // La poursuite : une barre, le but à droite, et l'araignée qui s'en éloigne vers la gauche.
        if (e.poursuite >= 0) {
            const Pose d = pose(DROITE, L, H);
            for (const char* n : {"bc_distant_marker_b", "bc_distant_marker_c", "bc_distant_marker_a"}) de(base_, n, [&](const Panneau& p) { droit(p, d, l, "I_BC_DISTANCE_GAUGE"); });
            de(base_, "bc_icon_blackcat", [&](const Panneau& p) { droit(p, d, l, im); });
            Pose a = d;
            a.ox += (1 - e.poursuite) * 189 * d.k;
            de(base_, "bc_icon_spidey", [&](const Panneau& p) { droit(p, a, l, im); });
        }
        if (!e.nu) {
        de(base_, "gauge_frame_hero", [&](const Panneau& p) { droit(p, q, l, im); });
        // L'élan monte dans le croissant de gauche, large d'environ 48 degrés de part et d'autre.
        if (e.elan > 0) de(base_, "gauge_charge", [&](const Panneau& p) { const float a = 0.85f; secteur(p, PI - a, PI - a + 2 * a * std::min(1.f, e.elan), BLANC, q, l, im); });
        // La vie occupe la moitié haute, de la pointe gauche à la droite ; bas, elle palpite.
        de(base_, "gauge_life", [&](const Panneau& p) {
            const float s = std::max(0.f, std::min(1.f, e.sante));
            uint8_t c[4] = {255, 255, 255, 255};
            if (s < 0.3f) { const float k = 0.7f + 0.3f * std::sin(temps_ * 9); for (int i = 0; i < 3; i++) c[i] = uint8_t(255 * k); }
            if (traine_ > s) secteur(p, PI * (1 + s), PI * (1 + traine_), PERDUE, q, l, im);
            secteur(p, PI, PI * (1 + s), c, q, l, im);
        });
        // La jauge de héros, moitié basse : chaque palier recouvre le précédent de sa couleur.
        float bas = 0;
        for (int k = 0; k < 3; k++) {
            const float part = std::max(0.f, std::min(1.f, (e.heros - bas) / (PALIERS[k] - bas)));
            bas = PALIERS[k];
            if (part > 0) de(base_, "gauge_hero_0" + std::to_string(k + 1), [&](const Panneau& p) { secteur(p, PI, PI * (1 - part), HEROS[k], q, l, im); });
            // Le bord de la jauge brille ; plus large quand elle se vide.
            if (part > 0 && part < 1) de(base_, "gauge_hero_hilite", [&](const Panneau& p) { const float f = PI * (1 - part); secteur(p, std::min(PI, f + (e.reflexes ? 0.25f : 0.07f)), f, HEROS[3], q, l, im); });
        }
        de(base_, "gauge_frame", [&](const Panneau& p) { droit(p, q, l, im); });
        de(base_, "gauge_icon_spidey", [&](const Panneau& p) { droit(p, q, l, im); });
        }
        if (e.cadre) {
            const Pose bas_gauche{q.k, 0, 0};
            de(base_, "text_game_box", [&](const Panneau& p) { droit(p, bas_gauche, l, im); });
            for (int k = 1; k <= 10; k++) de(base_, "text_game_box_frame_" + std::string(k < 10 ? "0" : "") + std::to_string(k), [&](const Panneau& p) { droit(p, bas_gauche, l, im); });
        }
        // Le temps : quatre chiffres et deux séparateurs, chacun à sa place, au-dessus de sa barre.
        static const uint8_t TEMPS[4][4] = {{104, 250, 84, 255}, {250, 236, 80, 255}, {240, 52, 48, 255}, {240, 52, 48, 255}};
        const uint8_t* temps = TEMPS[std::max(0, std::min(3, e.teinte))];
        if (e.chrono >= 0 && !zeros_.glyphes.empty() && !(e.teinte == 3 && std::fmod(temps_, 0.5f) > 0.3f)) {
            const Pose c = pose(CENTRE, L, H);
            const int d = int(e.chrono * 10), m = std::min(9, d / 600);
            const struct { float x; char q; } P[6] = {{267, char('0' + m)}, {288, ':'}, {297, char('0' + d / 100 % 6)}, {319, char('0' + d / 10 % 10)}, {340, '.'}, {349, char('0' + d % 10)}};
            for (const auto& q : P) chiffres(l, std::string(1, q.q), c.ox + q.x * c.k, c.oy + 102 * c.k, c.k, temps);
        }
        // Les pizzas à livrer : le cadre vert, et la pizza de plus en plus abîmée.
        if ((e.pizzas > 0 || e.compteur) && !compteur_.elements.empty()) {
            const Pose d = pose(DROITE, L, H);
            de(compteur_, "pizza_counter_a", [&](const Panneau& p) { droit(p, d, l, "I_PIZZA_COUNTER"); });
            if (e.compteur) de(compteur_, e.compteur == 1 ? "camera_counter_icon" : "monitor_counter_icon", [&](const Panneau& p) { droit(p, d, l, e.compteur == 1 ? "I_CAMERA_COUNTER_ICON" : "I_MONITOR_COUNTER_ICON"); });
            else if (e.etat_pizzas <= 0) de(compteur_, "pizza_counter_icon", [&](const Panneau& p) { droit(p, d, l, "I_PIZZA_COUNTER_ICON"); });
            else de(compteur_, "pizza_counter_icon_lev_" + std::to_string(std::min(5, e.etat_pizzas + 1)), [&](const Panneau& p) { droit(p, d, l, "I_PIZZA_COUNTER_ICON_LEV"); });
        }
        if (e.invite) { const Pose c = pose(CENTRE, L, H); de(base_, "btn_hlp_txt_box", [&](const Panneau& p) { droit(p, c, l, "I_PIZZA_COUNTER"); }); }
        if (e.cadre_vert != EtatJauges::SANS) {
            const Pose d = pose(DROITE, L, H);
            de(base_, e.cadre_vert == EtatJauges::COMPTE ? "story_14_textbox" : e.cadre_vert == EtatJauges::MARQUES ? "quentin_lv1_textbox" : "quentin_lv2_textbox", [&](const Panneau& p) { droit(p, d, l, "I_GREEN_BOX_TRIM"); });
            if (e.cadre_vert == EtatJauges::COUPS) for (int k = 1; k <= 3; k++) {
                de(base_, "quentin_lv2_icon_life_0" + std::to_string(k), [&](const Panneau& p) { droit(p, d, l, im); });
                if (k <= e.coups) de(base_, "quentin_lv2_icon_X_0" + std::to_string(k), [&](const Panneau& p) { droit(p, d, l, im); });
            }
        }
        if (e.bonus >= 0 && !bonus_.elements.empty()) {
            static const char* const DESSINS[8] = {"blackcat", "buoy", "camera", "helicopter", "hideout", "longjump", "secret", "skyscraper"};
            de(bonus_, "bi_counter", [&](const Panneau& p) { droit(p, q, l, "I_PIZZA_COUNTER"); });
            de(bonus_, std::string("bi_counter_icon_") + DESSINS[std::min(7, e.bonus)], [&](const Panneau& p) { droit(p, q, l, "I_3D_BONUS_ICONS"); });
        }
        if (e.compte >= 0) {
            const Pose c = pose(CENTRE, L, H);
            de(base_, "counter_bar_frame", [&](const Panneau& p) { droit(p, c, l, ""); });
            de(base_, "counter_bar_fade", [&](const Panneau& p) { droit(p, c, l, ""); });
            de(base_, "counter_bar_hilite", [&](const Panneau& p) { const size_t avant = vers(l, "").p.size(); droit(p, c, l, "", nullptr, std::min(1.f, e.compte)); std::vector<Point>& v = vers(l, "").p; for (size_t i = avant; i < v.size(); i++) for (int j = 0; j < 4; j++) v[i].c[j] = temps[j]; });
        }
    }
    if (e.mysterio >= 0) {
        const Pose c = pose(CENTRE, L, H);
        const uint8_t couches[3][4] = {{200, 40, 36, 255}, {222, 176, 48, 255}, {96, 176, 72, 255}};      // couleurs à nous
        de(mysterio_, "i_mysterio_hb_bar_back", [&](const Panneau& p) { droit(p, c, l, "I_MYSTERIO_HB_BAR"); });
        for (int k = 0; k < 3; k++) if (e.mysterio > float(k)) de(mysterio_, "i_mysterio_hb_bar", [&](const Panneau& p) { droit(p, c, l, "I_MYSTERIO_HB_BAR", couches[k], std::min(1.f, e.mysterio - float(k))); });
        de(mysterio_, "i_mysterio_hb_frame", [&](const Panneau& p) { droit(p, c, l, "I_MYSTERIO_HB_FRAME"); });
    }
    const Pose d = pose(DROITE, L, H);
    if (e.boss >= 0 && !boss_.elements.empty()) {
        const std::string im = "I_IGO_GAUGE_BOSS";
        const float s = std::max(0.f, std::min(1.f, e.boss));
        de(boss_, "gauge_boss_faded_back", [&](const Panneau& p) { droit(p, d, l, im); });
        de(boss_, "gauge_boss_1_life", [&](const Panneau& p) {
            if (traine_boss_ > s) secteur(p, 2 * PI * (1 - s), 2 * PI * (1 - traine_boss_), PERDUE, d, l, im);
            secteur(p, 2 * PI, 2 * PI * (1 - s), BLANC, d, l, im);
        });
        de(boss_, "gauge_boss_1_frame", [&](const Panneau& p) { droit(p, d, l, im); });
        if (!e.icone.empty()) de(boss_, "gauge_boss_icon_" + e.icone, [&](const Panneau& p) { droit(p, d, l, im); });
    } else if (e.voiture >= 0 && !voiture_.elements.empty()) {
        const std::string im = "I_CAR_HEALTH_METER";
        de(voiture_, "car_health_meter_b", [&](const Panneau& p) { droit(p, d, l, im); });
        de(voiture_, "car_health_meter_c", [&](const Panneau& p) { secteur(p, 2 * PI, 2 * PI * (1 - std::max(0.f, std::min(1.f, e.voiture))), BLANC, d, l, im); });
        de(voiture_, "car_health_meter_a", [&](const Panneau& p) { droit(p, d, l, im); });
        de(voiture_, "car_icon_car", [&](const Panneau& p) { droit(p, d, l, im); });
    }
}

}  // namespace sm2
