#include "ecrans_rendu.hpp"
#include "gl.hpp"
#include <algorithm>
#include <cmath>

namespace sm2 {

namespace {
constexpr float LV = 640, HV = 480;
const uint8_t MER[4] = {24, 52, 86, 255};

unsigned envoyer(const Image& im) {
    unsigned t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, im.l, im.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}
}  // namespace

bool EcransRendu::preparer(Archive& a) {
    for (Texte& t : polices_) t.preparer();
    glGenBuffers(1, &tampon_);
    Paquet p;
    if (!a.charger("GAME", p)) return false;
    bool tout = true;
    const char* const POLICES[3] = {"I_NEUE", "I_SERPENTINE", "I_BUTTON_ICONS"};
    for (int i = 0; i < 3; i++) {
        const Ressource *f = p.trouver(POLICES[i], R_POLICE), *x = p.trouver(POLICES[i], R_TEXTURE);
        Police police;
        Image im;
        if (!f || !x || !police.lire(p.vue(*f)) || lire_texture(p.vue(*x), im) != Lecture::OK) { tout = false; continue; }
        if (i == 2) {                          // des dessins, pas des lettres : l'un d'eux sert de hauteur de référence
            if (!police.glyphe('H') && !police.glyphe('0')) { tout = false; continue; }
        }
        if (!polices_[i].employer(police, im)) { tout = false; continue; }
        const Glyphe* g = police.glyphe('H') ? police.glyphe('H') : police.glyphe('0');
        montee_[i] = float(g->h - 1);
        police_[i] = true;
    }
    for (const char* n : {"I_CREDITS_SM2_LOGO", "I_MENU_ITEMS_A", "I_BAR_FADE", "I_MAP_COMPASS"}) {
        const Ressource* r = p.trouver(n, R_TEXTURE);
        Image im;
        if (!r || lire_texture(p.vue(*r), im) != Lecture::OK) { tout = false; continue; }
        images_[n] = {envoyer(im), float(im.l), float(im.h)};
    }
    // Les images du démarrage sont dans un paquet à part.
    if (const auto q = a.partage("SPIDERMANLOGO")) for (const char* n : {"I_LOADING_SCREEN_BKG", "I_LOA_BKG_BLU", "I_SO_ICON_EASY", "I_SO_ICON_NORMAL"}) {
        const Ressource* r = q->trouver(n, R_TEXTURE);
        Image im;
        if (r && lire_texture(q->vue(*r), im) == Lecture::OK) images_[n] = {envoyer(im), float(im.l), float(im.h)};
    }
    auto panneau = [&](const char* n, Panneaux& ou) {
        const Ressource* r = p.trouver(n, 0x0E);
        if (!r || !ou.lire(p.vue(*r))) tout = false;
    };
    panneau("PM_ALL", pause_); panneau("MAIN_MAP", carte_); panneau("PM_SPIDER", araignee_);
    return tout;
}

void EcransRendu::fournir(const std::string& nom, const Image* i) {
    if (const unsigned t = image(nom)) glDeleteTextures(1, &t);
    images_.erase(nom);
    if (i) images_[nom] = {envoyer(*i), float(i->l), float(i->h)};
}

void EcransRendu::carte(const PlanVille& p) {
    struct S { float x, y, z; uint8_t c[4]; };
    std::vector<S> v;
    v.reserve(p.sommets.size());
    for (const SommetCarte& s : p.sommets) v.push_back({s.x, s.z, 0, {s.c[0], s.c[1], s.c[2], s.c[3]}});
    sommets_carte_ = int(v.size());
    if (v.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, tampon_);
    glBufferData(GL_ARRAY_BUFFER, long(v.size() * sizeof(S)), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

// Le fichier des panneaux ne nomme pas les images : celles-ci sont retrouvées d'après leur place et leur allure.
std::string EcransRendu::image_de(const std::string& n) const {
    if (n == "sl_spidey_icon") return "I_MENU_ITEMS_A";
    if (n == "top04" || n == "top_main_bar_05" || n == "sl_bar_hilite") return "I_BAR_FADE";
    if (n == "map_igo_compass") return "I_MAP_COMPASS";
    return "";
}

void EcransRendu::quad(unsigned t, const Point& a, const Point& b, const Point& c, const Point& d) {
    if (lots_.empty() || lots_.back().texture != t) lots_.push_back({t, {}});
    std::vector<Point>& v = lots_.back().v;
    v.insert(v.end(), {a, b, c, c, b, d});
}

void EcransRendu::aplat(float x, float y, float l, float h, const uint8_t c[4]) {
    auto p = [&](float px, float py) { return Point{px * ex_, py * ey_, 0, 0, 0, {c[0], c[1], c[2], c[3]}}; };
    quad(0, p(x, y), p(x, y + h), p(x + l, y), p(x + l, y + h));
}

// Étirés à la largeur de l'écran, comme le voudrait un téléviseur 16:9.
void EcransRendu::panneaux(const Panneaux& p, const std::vector<std::string>& debuts) {
    struct Choisi { const Panneau* e; const Piece* m; };
    std::vector<Choisi> l;
    for (const Panneau& e : p.elements)
        for (const std::string& d : debuts) if (e.nom.compare(0, d.size(), d) == 0) { for (const Piece& m : e.pieces) l.push_back({&e, &m}); break; }
    std::stable_sort(l.begin(), l.end(), [](const Choisi& a, const Choisi& b) { return a.m->fond > b.m->fond; });
    for (const Choisi& c : l) {
        const unsigned t = c.m->texturee ? image(image_de(c.e->nom)) : 0;
        if (c.m->texturee && !t && c.e->nom != "top04" && c.e->nom != "top_main_bar_05") continue;
        Point q[4];
        for (int i = 0; i < 4; i++) {
            const Piece::Point& s = c.m->p[i];
            q[i] = {s.x * ex_, s.y * ey_, 0, s.u, s.v, {s.c[0], s.c[1], s.c[2], s.c[3]}};
        }
        quad(t, q[0], q[1], q[2], q[3]);
    }
}

void EcransRendu::vider() {
    for (const Lot& l : lots_) {
        if (l.texture) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, l.texture); glEnableClientState(GL_TEXTURE_COORD_ARRAY); }
        else { glDisable(GL_TEXTURE_2D); glDisableClientState(GL_TEXTURE_COORD_ARRAY); }
        glVertexPointer(3, GL_FLOAT, sizeof(Point), &l.v[0].x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(Point), &l.v[0].u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Point), l.v[0].c);
        tracer_triangles(0, int(l.v.size()));
        appels++;
    }
    lots_.clear();
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
}

void EcransRendu::dessiner(const Affiche& a, V3 joueur, float cap, const std::vector<ReperCarte>& reperes, int L, int H) {
    appels = 0;
    ex_ = float(L) / LV; ey_ = float(H) / HV;
    polices_[0].debut(L, H);
    // Rendu::preparer laisse les images à deux fois leur couleur, à la mode de la PS2 ; ici, chacune garde la sienne.
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (a.noir > 0) {
        const uint8_t mer[4] = {MER[0], MER[1], MER[2], 255}, voile[4] = {4, 5, 9, uint8_t(255 * std::min(1.f, a.noir))};
        aplat(0, 0, LV, HV, a.carte ? mer : voile);
    }
    if (a.fond) if (const unsigned t = image(a.fond)) {
        const float l = LV * ex_, h = HV * ey_;
        auto p = [&](float px, float py, float u, float v) { return Point{px, py, 0, u, v, {255, 255, 255, 255}}; };
        quad(t, p(0, 0, 0, 0), p(0, h, 0, 1), p(l, 0, 1, 0), p(l, h, 1, 1));
        vider();
    }
    if (a.araignee) {                          // centrée, aux trois quarts de la hauteur, dans ses proportions
        const float e = float(H) / 2589 * 1.15f;
        std::vector<const Piece*> l;
        for (const Panneau& p : araignee_.elements) for (const Piece& m : p.pieces) l.push_back(&m);
        std::stable_sort(l.begin(), l.end(), [](const Piece* x, const Piece* y) { return x->fond > y->fond; });
        for (const Piece* m : l) {
            Point q[4];
            for (int i = 0; i < 4; i++) q[i] = {float(L) / 2 + m->p[i].x * e, float(H) / 2 + m->p[i].y * e, 0, 0, 0, {m->p[i].c[0], m->p[i].c[1], m->p[i].c[2], uint8_t(m->p[i].c[3] * 0.75f)}};
            quad(0, q[0], q[1], q[2], q[3]);
        }
    }
    if (a.carte) {
        vider();
        const float e = float(H) / 2 / std::max(1.f, a.carte_portee), cx = float(L) / 2, cy = float(H) / 2;
        // Le nord (+z) en haut, l'est (+x) à droite : comme la caméra quand son cap est nul.
        if (sommets_carte_) {
            glPushMatrix();
            glTranslatef(cx, cy, 0);
            glScalef(e, -e, 1);
            glTranslatef(-a.carte_x, -a.carte_z, 0);
            glDisable(GL_TEXTURE_2D);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisable(GL_CULL_FACE);
            glBindBuffer(GL_ARRAY_BUFFER, tampon_);
            glVertexPointer(3, GL_FLOAT, 16, nullptr);
            glColorPointer(4, GL_UNSIGNED_BYTE, 16, reinterpret_cast<const void*>(12));
            tracer_triangles(0, sommets_carte_);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glPopMatrix();
            appels++;
        }
        auto vu = [&](V3 p, float& x, float& y) { x = cx + (p.x - a.carte_x) * e; y = cy - (p.z - a.carte_z) * e; };
        auto losange = [&](float x, float y, float r, const uint8_t c[4]) {
            auto p = [&](float px, float py) { return Point{px, py, 0, 0, 0, {c[0], c[1], c[2], c[3]}}; };
            quad(0, p(x, y - r), p(x - r, y), p(x + r, y), p(x, y + r));
        };
        const uint8_t noir[4] = {10, 10, 14, 255}, blanc[4] = {255, 255, 255, 255}, rouge[4] = {230, 40, 40, 255};
        for (const ReperCarte& r : reperes) {
            float x, y;
            vu(r.ou, x, y);
            if (x < -10 || y < -10 || x > float(L) + 10 || y > float(H) + 10) continue;
            losange(x, y, 7, noir); losange(x, y, 5, r.couleur);
        }
        float x, y;
        vu(joueur, x, y);
        const float fx = std::sin(cap), fy = -std::cos(cap);
        auto fleche = [&](float g, const uint8_t c[4]) {
            auto p = [&](float u, float v) { return Point{x + fx * u * g - fy * v * g, y + fy * u * g + fx * v * g, 0, 0, 0, {c[0], c[1], c[2], c[3]}}; };
            quad(0, p(12, 0), p(-9, -8), p(-9, 8), p(-4, 0));
        };
        fleche(1.4f, blanc); fleche(1, rouge);
    }
    panneaux(pause_, a.panneaux);
    panneaux(carte_, a.panneaux_carte);
    const bool nu = (a.panneaux.size() && pause_.elements.empty()) || (a.panneaux_carte.size() && carte_.elements.empty());
    if (nu) {                                  // sans les panneaux du disque : trois aplats
        const uint8_t barre[4] = {60, 66, 84, 235}, fond[4] = {12, 16, 26, 205};
        aplat(50, 40, 540, 30, barre); aplat(50, 410, 540, 30, barre);
        if (!a.carte) aplat(70, 80, 500, 320, fond);
    }
    for (const Affiche::Aplat& r : a.aplats) aplat(r.x, r.y, r.l, r.h, r.c);
    for (const Affiche::Icone& i : a.icones) {
        const unsigned t = image(i.image);
        if (!t) continue;
        const float x = i.x * ex_, y = i.y * ey_, l = i.l * ey_ / 2, h = i.h * ey_ / 2;      // même échelle dans les deux sens
        const uint8_t c[4] = {255, 255, 255, uint8_t(255 * i.alpha)};
        auto p = [&](float px, float py, float u, float v) { return Point{px, py, 0, u, v, {c[0], c[1], c[2], c[3]}}; };
        quad(t, p(x - l, y - h, 0, 0), p(x - l, y + h, 0, 1), p(x + l, y - h, 1, 0), p(x + l, y + h, 1, 1));
    }
    for (const Affiche::Aplat& r : a.voiles) aplat(r.x, r.y, r.l, r.h, r.c);
    vider();
    for (const Affiche::Libelle& b : a.libelles) {
        if (b.s.empty() || (b.police == Affiche::BOUTONS && !police_[2])) continue;
        Texte& t = polices_[b.police];
        const float cap_h = (police_[b.police] ? montee_[b.police] : b.police == Affiche::TITRE ? 14.f : 9.f) * b.k * ey_, taille = cap_h / 7;
        const float large = t.largeur(taille, b.s), x = b.x * ex_ - (b.cote < 0 ? 0 : b.cote ? large : large / 2), y = b.y * ey_ - cap_h / 2;
        const float c[4] = {b.c[0] / 255.f, b.c[1] / 255.f, b.c[2] / 255.f, b.c[3] / 255.f};
        t.ecrire(x, y, taille, b.s, c);
        appels++;
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    polices_[0].fin();
}

}  // namespace sm2
