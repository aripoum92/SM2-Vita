#include "garde_robe.hpp"
#include <algorithm>
#include <cmath>

namespace sm2 {

namespace {

struct Couleur { float r, v, b; };
Couleur meler(Couleur a, Couleur b, float k) { k = std::min(1.f, std::max(0.f, k)); return {a.r + (b.r - a.r) * k, a.v + (b.v - a.v) * k, a.b + (b.b - a.b) * k}; }
Couleur fois(Couleur a, float k) { return {a.r * k, a.v * k, a.b * k}; }
// 1 sur le trait, 0 à côté, avec un bord doux.
float trait(float d, float large) { return std::min(1.f, std::max(0.f, (large - std::fabs(d)) / 0.004f + 0.5f)); }
float palier(float a, float b, float x) { const float k = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return k * k * (3 - 2 * k); }

// Repères du corps, en mètres depuis le bassin : tête au-dessus de 0,62 ; bras le long de x à partir de 0,24 ; bottes sous -0,86.
struct Point { float x, y, z; V3 n; bool tete, bras; };
Point placer(V3 p, V3 n) { const float x = std::fabs(p.x); return {x, p.y, p.z, n, p.y > 0.61f && x < 0.14f, x > 0.24f && p.y > 0.4f}; }

// « Nuit cuivrée » : sergé graphite, flancs plus sombres, coutures de cuivre, et une fente ambrée à la place des yeux.
Couleur nuit(const Point& p) {
    const Couleur graphite{46, 48, 56}, ombre{27, 28, 34}, ardoise{66, 74, 92}, cuivre{206, 124, 66}, ambre{255, 186, 74};
    const float grain = 1 + 0.10f * std::sin((p.x + p.y + p.z) * 330) * (p.tete ? 0.4f : 1);
    Couleur c = graphite;
    if (!p.tete && !p.bras) c = meler(c, ombre, palier(0.55f, 0.85f, std::fabs(p.n.x)));
    if (p.bras) c = meler(c, ombre, palier(0.2f, 0.7f, -p.n.y));
    if ((p.bras && p.x > 0.80f) || p.y < -0.86f) c = ardoise;                                 // gants et bottes
    c = fois(c, grain);
    float t = 0;
    if (p.tete) {
        if (p.n.z < 0.1f) t = std::max(t, trait(p.x, 0.007f));                                // une arête, du front à la nuque
        t = std::max(t, trait(p.y - 0.655f - 0.25f * std::max(0.f, p.z), 0.005f));           // la mâchoire
        const float milieu = 0.785f + 0.22f * p.x, haut = 0.020f - 0.09f * p.x;               // la fente se referme vers les tempes
        const float d = std::fabs(p.y - milieu);
        if (p.z > 0.02f && p.x < 0.10f && haut > 0) {
            if (d < haut + 0.012f) { c = {14, 14, 17}; t = 0; }
            if (d < haut) c = meler(ambre, {255, 236, 190}, 1 - d / haut);
        }
    } else if (p.bras) {
        for (float x : {0.42f, 0.80f}) t = std::max(t, trait(p.x - x, 0.007f));
        t = std::max(t, trait(p.z + 0.02f, 0.004f) * (p.n.y > 0.3f && p.x < 0.80f ? 1.f : 0.f));
    } else {
        if (p.y > 0.15f) t = std::max(t, trait(p.y - 0.30f - 1.05f * p.x, 0.007f));           // un grand V, devant comme dans le dos
        if (p.y > 0.15f && p.y < 0.31f) t = std::max(t, trait(p.x, 0.005f));
        t = std::max(t, trait(p.y - 0.055f, 0.012f));                                         // la ceinture
        if (p.y < -0.05f) t = std::max(t, trait(p.y + 0.56f - 0.6f * std::max(0.f, p.z), 0.006f));      // le genou, en pointe
        t = std::max(t, trait(p.y + 0.86f, 0.008f));
        if (p.y < -0.86f && p.z > 0) t = std::max(t, trait(p.x - 0.105f, 0.004f));
    }
    return meler(c, cuivre, t);
}

// Une grille de losanges allongés : distance au bord du plus proche.
float losanges(float u, float v) {
    const float a = u * 9 + v * 6, b = u * 9 - v * 6;
    return std::min(std::fabs(a - std::round(a)), std::fabs(b - std::round(b)));
}

// « Horizon » : porcelaine en haut, nuit marine au bout des membres, une aube entre les deux, un demi-soleil sur la poitrine.
Couleur horizon(const Point& p) {
    const Couleur porcelaine{196, 202, 206}, joint{160, 174, 182}, turquoise{38, 188, 184}, marine{22, 36, 66}, corail{255, 132, 78};
    const float bout = p.bras ? palier(0.40f, 0.90f, p.x) : p.tete ? 0 : palier(0.02f, 0.95f, -p.y);
    Couleur c = bout < 0.5f ? meler(porcelaine, turquoise, bout * 2) : meler(turquoise, marine, bout * 2 - 1);
    const float g = p.bras ? losanges(p.z, p.x) : losanges(p.x, p.y);
    if (!p.tete) c = meler(c, bout < 0.35f ? joint : fois(c, 0.78f), g < 0.05f ? 1.f : 0.f);
    if (p.tete) {
        if (p.n.z < 0.35f) c = meler(c, turquoise, trait(p.x, 0.014f));
        // Une visière pleine, plus haute au centre, cernée de turquoise.
        const float bas = 0.735f + 0.30f * p.x, haut = 0.842f - 0.35f * p.x;
        if (p.z > 0.0f && haut > bas) {
            if (p.y > bas - 0.010f && p.y < haut + 0.010f) c = turquoise;
            if (p.y > bas && p.y < haut) c = meler(marine, {84, 132, 190}, palier(bas, haut, p.y) * 0.8f);
        }
        return c;
    }
    if (p.bras) return meler(c, corail, trait(p.x - 0.90f, 0.006f));
    if (p.z > 0 && p.y > 0.2f) {                                                             // l'emblème : trois arcs au-dessus d'une ligne
        const float d = std::hypot(p.x, p.y - 0.415f);
        if (p.y > 0.415f) for (float r : {0.075f, 0.102f}) c = meler(c, corail, trait(d - r, 0.006f));
        if (p.y > 0.415f && d < 0.05f) c = corail;
        if (p.x < 0.135f) c = meler(c, turquoise, trait(p.y - 0.409f, 0.006f));
    }
    if (p.z < 0 && p.y > 0.1f && p.x < 0.012f) c = turquoise;
    return meler(c, marine, trait(p.y - 0.03f, 0.016f));
}

}  // namespace

const Tenue& tenue(int n) {
    static const Tenue T[NB_TENUES] = {
        {"CLASSIQUE", "LE COSTUME DE TON DISQUE", {{176, 30, 36, 255}, {34, 58, 122, 255}, {20, 20, 24, 255}}},
        {"NUIT CUIVREE", "GRAPHITE, COUTURES DE CUIVRE ET FENTE AMBREE", {{46, 48, 56, 255}, {206, 124, 66, 255}, {255, 186, 74, 255}}},
        {"HORIZON", "PORCELAINE, TURQUOISE ET MARINE, DU MATIN A LA NUIT", {{232, 236, 238, 255}, {38, 188, 184, 255}, {22, 36, 66, 255}}},
        {"CUIVRE ET SAPIN", "LA TENUE DE TON DISQUE, EN CUIVRE ET VERT SAPIN", {{204, 122, 60, 255}, {26, 92, 70, 255}, {20, 20, 24, 255}}},
        {"VIOLET ET LAGON", "LA TENUE DE TON DISQUE, EN VIOLET ET BLEU LAGON", {{132, 62, 176, 255}, {22, 124, 134, 255}, {20, 20, 24, 255}}},
        {"ORANGE ET ARDOISE", "LA TENUE DE TON DISQUE, EN ORANGE ET GRIS ARDOISE", {{226, 118, 30, 255}, {66, 74, 90, 255}, {20, 20, 24, 255}}}};
    return T[n > 0 && n < NB_TENUES ? n : 0];
}

std::shared_ptr<const Image> peindre_tenue(int n, const std::vector<Morceau>& corps, int l, int h) {
    if (n <= 0 || n >= NB_PEINTES || l <= 0 || h <= 0) return nullptr;
    auto im = std::make_shared<Image>();
    im->l = l; im->h = h;
    im->rgba.assign(size_t(l) * h * 4, 0);
    std::vector<uint8_t> fait(size_t(l) * h, 0);
    auto poser = [&](int x, int y, Couleur c) {
        uint8_t* o = &im->rgba[(size_t(y) * l + x) * 4];
        o[0] = uint8_t(std::min(255.f, std::max(0.f, c.r))); o[1] = uint8_t(std::min(255.f, std::max(0.f, c.v))); o[2] = uint8_t(std::min(255.f, std::max(0.f, c.b))); o[3] = 255;
    };
    for (const Morceau& m : corps)
        for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
            const Sommet* s[3];
            float u[3], v[3];
            for (int k = 0; k < 3; k++) { s[k] = &m.sommets[m.indices[i + size_t(k)]]; u[k] = s[k]->u * l; v[k] = s[k]->v * h; }
            const float d = (u[1] - u[0]) * (v[2] - v[0]) - (u[2] - u[0]) * (v[1] - v[0]);
            if (std::fabs(d) < 1e-6f) continue;
            const int x0 = std::max(0, int(std::floor(std::min(u[0], std::min(u[1], u[2]))))), x1 = std::min(l - 1, int(std::ceil(std::max(u[0], std::max(u[1], u[2])))));
            const int y0 = std::max(0, int(std::floor(std::min(v[0], std::min(v[1], v[2]))))), y1 = std::min(h - 1, int(std::ceil(std::max(v[0], std::max(v[1], v[2])))));
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                const float px = float(x) + 0.5f - u[0], py = float(y) + 0.5f - v[0];
                const float b = (px * (v[2] - v[0]) - py * (u[2] - u[0])) / d, c = (py * (u[1] - u[0]) - px * (v[1] - v[0])) / d, a = 1 - b - c;
                if (a < -0.001f || b < -0.001f || c < -0.001f) continue;
                const Point p = placer(s[0]->p * a + s[1]->p * b + s[2]->p * c, s[0]->n * a + s[1]->n * b + s[2]->n * c);
                poser(x, y, n == 1 ? nuit(p) : horizon(p));
                fait[size_t(y) * l + x] = 1;
            }
        }
    // Les bords débordent un peu, pour que les coutures du modèle ne laissent pas de trait vide.
    for (int tour = 0; tour < 4; tour++) {
        std::vector<uint8_t> avant = fait;
        for (int y = 0; y < h; y++) for (int x = 0; x < l; x++) {
            if (avant[size_t(y) * l + x]) continue;
            for (const auto& q : {std::pair<int, int>{x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}}) {
                if (q.first < 0 || q.second < 0 || q.first >= l || q.second >= h || !avant[size_t(q.second) * l + q.first]) continue;
                for (int k = 0; k < 4; k++) im->rgba[(size_t(y) * l + x) * 4 + k] = im->rgba[(size_t(q.second) * l + q.first) * 4 + k];
                fait[size_t(y) * l + x] = 1;
                break;
            }
        }
    }
    for (size_t k = 3; k < im->rgba.size(); k += 4) im->rgba[k] = 255;
    return im;
}

std::shared_ptr<const Image> reteindre(int n, const Image& disque) {
    if (n < NB_PEINTES || n >= NB_TENUES || disque.rgba.empty()) return nullptr;
    auto im = std::make_shared<Image>(disque);
    const Tenue& t = tenue(n);
    auto part = [](float x) { return std::min(1.f, std::max(0.f, x * 2.4f - 0.25f)); };
    for (size_t i = 0; i + 3 < im->rgba.size(); i += 4) {
        uint8_t* o = &im->rgba[i];
        const float r = o[0], v = o[1], b = o[2], haut = std::max({r, v, b, 1.f});
        const float rouge = part((r - std::max(v, b)) / haut), bleu = part((b - std::max(r, v)) / haut);
        for (int c = 0; c < 3; c++) {
            const float neuf = float(t.teintes[0][c]) * r / 176 * rouge + float(t.teintes[1][c]) * b / 122 * bleu;
            o[c] = uint8_t(std::min(255.f, float(o[c]) * (1 - rouge - bleu) + neuf));
        }
    }
    return im;
}

}  // namespace sm2
