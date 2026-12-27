#include "carte_rendu.hpp"
#include "gl.hpp"
#include <algorithm>
#include <cstddef>

namespace sm2 {

namespace {
constexpr float TOUR = 6.2831853f;
const uint8_t EAU[4] = {24, 52, 86, 255}, PIECE[4] = {126, 118, 128, 200}, BORD[4] = {10, 10, 14, 255}, LISERE[4] = {205, 210, 220, 255};
const uint8_t JOUEUR[4] = {230, 40, 40, 255}, BLANC[4] = {255, 255, 255, 255};
}  // namespace

void CarteRendu::preparer() { v_.reserve(8192); plan_.reserve(8192); }

void CarteRendu::nord(const Image& n) {
    if (n.l > 0 && n.l <= 32 && n.h > 0 && n.h <= 32 && n.rgba.size() >= size_t(n.l) * size_t(n.h) * 4) nord_ = n;
}

namespace {
struct Cran { float portee, taille; };
constexpr Cran CRANS[] = {{200, 1}, {95, 1}, {620, 1.6f}};
constexpr float RAYON = 66;                  // place et inclinaison du jeu d'origine : centre à (502, 370) sur 640 x 480, disque vu de biais
constexpr float A_DROITE = 138, EN_BAS = 110, BIAIS = 0.75f;
constexpr float HAUTEUR = 0.42f;             // points de tige par mètre d'altitude
}  // namespace

void CarteRendu::avancer(float dt) {
    const Cran& c = CRANS[cran_];
    const float k = std::min(1.f, dt * 12);
    portee = std::fabs(c.portee - portee) < 2 ? c.portee : portee + (c.portee - portee) * k;
    taille = std::fabs(c.taille - taille) < 0.01f ? c.taille : taille + (c.taille - taille) * k;
}

bool CarteRendu::place(int L, int H, float& x, float& y) const {
    const float k = float(H) / 480, R = RAYON * taille * k;
    x = float(L) / 2; y = float(H) * 0.52f - R * BIAIS - 22 * k;
    return taille > 1.4f;
}

void CarteRendu::dessiner(const Carte& carte, V3 joueur, float cap_joueur, float cap_camera, const std::vector<ReperCarte>& reperes, int L, int H) {
    const float k = float(H) / 480;
    // Une boussole couchée ; agrandie, elle vient au milieu de l'écran.
    const float g = std::max(0.f, std::min(1.f, (taille - 1) / 0.6f)), biais = BIAIS;
    const float R = RAYON * taille * k, ech = R / portee;
    const float cx = float(L) - (A_DROITE * k * (1 - g) + float(L) * 0.5f * g), cy = float(H) - (EN_BAS * k * (1 - g) + float(H) * 0.48f * g);
    const float s = std::sin(cap_camera), c = std::cos(cap_camera);
    // La droite de la caméra est (cos, -sin), son avant (sin, cos) ; l'avant monte à l'écran.
    auto ecran = [&](float x, float z, float& ex, float& ey) {
        const float dx = x - joueur.x, dz = z - joueur.z;
        ex = cx + (dx * c - dz * s) * ech;
        ey = cy - (dx * s + dz * c) * ech * biais;
    };
    v_.clear();
    auto anneau = [&](float r0, float r1, const uint8_t col[4]) {
        for (int i = 0; i < Carte::COTES; i++) {
            const float a = float(i) * TOUR / Carte::COTES, b = float(i + 1) * TOUR / Carte::COTES;
            const float ax = std::sin(a), ay = -std::cos(a) * biais, bx = std::sin(b), by = -std::cos(b) * biais;
            triangle(cx + ax * r0, cy + ay * r0, cx + ax * r1, cy + ay * r1, cx + bx * r1, cy + by * r1, col);
            if (r0 > 0) triangle(cx + ax * r0, cy + ay * r0, cx + bx * r1, cy + by * r1, cx + bx * r0, cy + by * r0, col);
        }
    };
    anneau(0, R, dedans ? PIECE : EAU);
    // La découpe est refaite tous les deux mètres seulement : l'écart au bord reste sous le pixel.
    if (std::hypot(joueur.x - vu_x_, joueur.z - vu_z_) > portee / 50 || carte.nombre() != vues_ || portee != vu_portee_) {
        plan_.clear();
        carte.decouper(joueur.x, joueur.z, portee, 0, plan_);
        vu_x_ = joueur.x; vu_z_ = joueur.z; vues_ = carte.nombre(); vu_portee_ = portee;
        std::vector<SommetEcran> p;
        p.reserve(plan_.size());
        for (const SommetCarte& s : plan_) p.push_back({s.x - vu_x_, s.z - vu_z_, 0, {s.c[0], s.c[1], s.c[2], s.c[3]}});
        if (!tampon_) glGenBuffers(1, &tampon_);
        glBindBuffer(GL_ARRAY_BUFFER, tampon_);
        glBufferData(GL_ARRAY_BUFFER, p.size() * sizeof(SommetEcran), p.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    const int fond = int(v_.size());
    anneau(R - 1 * k, R + 3.5f * k, LISERE);
    anneau(R + 3.5f * k, R + 4.5f * k, BORD);

    if (nord_.l) {                          // le nord tourne à l'extérieur de l'anneau
        const float t = 0.9f * k, nx = cx - s * (R + 11 * k), ny = cy - c * (R + 11 * k) * biais;
        for (int y = 0; y < nord_.h; y++)
            for (int x = 0; x < nord_.l; x++) {
                const uint8_t* p = &nord_.rgba[size_t(y * nord_.l + x) * 4];
                if (p[3] < 32) continue;
                const float ax = nx + (float(x) - float(nord_.l) / 2) * t, ay = ny + (float(y) - float(nord_.h) / 2) * t;
                triangle(ax, ay, ax + t, ay, ax + t, ay + t, p);
                triangle(ax, ay, ax + t, ay + t, ax, ay + t, p);
            }
    }

    // Une épingle : une boule au bout d'une tige, d'autant plus haute que la chose est en altitude.
    auto boule = [&](float x, float y, float r, const uint8_t col[4]) {
        for (int i = 0; i < 10; i++) {
            const float a = float(i) * TOUR / 10, b = float(i + 1) * TOUR / 10;
            triangle(x, y, x + std::sin(a) * r, y - std::cos(a) * r, x + std::sin(b) * r, y - std::cos(b) * r, col);
        }
    };
    auto epingle = [&](float x, float y, float altitude, float r, const uint8_t col[4]) {
        const float h = std::min(190.f, std::max(0.f, altitude - 2) * HAUTEUR) * k * (1 - g), e = 1.1f * k;
        if (h > 2 * k) {
            triangle(x - e * 1.6f, y, x + e * 1.6f, y, x + e * 1.6f, y - h, BORD); triangle(x - e * 1.6f, y, x + e * 1.6f, y - h, x - e * 1.6f, y - h, BORD);
            triangle(x - e, y, x + e, y, x + e, y - h, col); triangle(x - e, y, x + e, y - h, x - e, y - h, col);
        }
        boule(x, y - h, r + 1.3f * k, BORD);
        boule(x, y - h, r, col);
    };
    for (const ReperCarte& r : reperes) {
        if (dedans && !r.au_bord) continue;               // les jetons et défis de la rue n'ont rien à faire ici
        float ex, ey;
        ecran(r.ou.x, r.ou.z, ex, ey);
        const float d = std::hypot(ex - cx, (ey - cy) / biais);
        if (d > R) {
            if (!r.au_bord) continue;
            ex = cx + (ex - cx) * R / d; ey = cy + (ey - cy) * R / d;
        }
        epingle(ex, ey, r.au_bord ? r.ou.y : 0, (r.au_bord ? 4.6f : 3.4f) * k, r.couleur);
    }

    // Le héros : au centre, et sa flèche au bout de la tige.
    const float a = cap_joueur - cap_camera, fx = std::sin(a), fy = -std::cos(a) * biais;
    const float haut = std::min(190.f, std::max(0.f, joueur.y - 2) * HAUTEUR) * k * (1 - g);
    if (haut > 2 * k) epingle(cx, cy, joueur.y, 2 * k, JOUEUR);
    auto fleche = [&](float t, const uint8_t col[4]) {
        const float y0 = cy - haut, px = cx + fx * 9 * t, py = y0 + fy * 9 * t, qx = cx - fx * 3 * t, qy = y0 - fy * 3 * t, lx = -std::cos(a), ly = -std::sin(a) * biais;
        for (float cote : {-1.f, 1.f}) triangle(px, py, cx - fx * 7 * t + lx * 6 * t * cote, y0 - fy * 7 * t + ly * 6 * t * cote, qx, qy, col);
    };
    fleche(1.3f * k, BLANC);
    fleche(0.95f * k, JOUEUR);

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, L, H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(SommetEcran), &v_[0].x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SommetEcran), v_[0].c);
    tracer_triangles(0, fond);
    if (!plan_.empty() && !dedans) {                  // du plan (x, z) à l'écran : décalage, rotation avec la caméra, échelle
        const float ox = vu_x_ - joueur.x, oz = vu_z_ - joueur.z;
        const float m[16] = {c * ech, -s * ech * biais, 0, 0, -s * ech, -c * ech * biais, 0, 0, 0, 0, 1, 0,
                             cx + (ox * c - oz * s) * ech, cy - (ox * s + oz * c) * ech * biais, 0, 1};
        glLoadMatrixf(m);
        glBindBuffer(GL_ARRAY_BUFFER, tampon_);
        glVertexPointer(3, GL_FLOAT, sizeof(SommetEcran), reinterpret_cast<const void*>(offsetof(SommetEcran, x)));
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SommetEcran), reinterpret_cast<const void*>(offsetof(SommetEcran, c)));
        tracer_triangles(0, int(plan_.size()));
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glLoadIdentity();
        glVertexPointer(3, GL_FLOAT, sizeof(SommetEcran), &v_[0].x);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SommetEcran), v_[0].c);
    }
    tracer_triangles(fond, int(v_.size()) - fond);
    appels = 3;
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);
    glEnable(GL_FOG);
    glEnable(GL_DEPTH_TEST);
}

}  // namespace sm2
