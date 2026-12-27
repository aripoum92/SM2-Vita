#include "facade.hpp"
#include <algorithm>

namespace sm2 {

namespace {

// Le segment a-b traverse-t-il un des triangles ?
bool traverse(const std::vector<V3>& tri, V3 a, V3 b) {
    const V3 d = b - a;
    for (size_t i = 0; i + 2 < tri.size(); i += 3) {
        V3 u = tri[i + 1] - tri[i], v = tri[i + 2] - tri[i], p = vect(d, v), w = a - tri[i];
        float det = scal(u, p);
        if (std::fabs(det) < 1e-9f) continue;
        float x = scal(w, p) / det;
        if (x < -0.001f || x > 1.001f) continue;
        V3 r = vect(w, u);
        float y = scal(d, r) / det, k = scal(v, r) / det;
        if (y >= -0.001f && x + y <= 1.001f && k >= 0 && k <= 1) return true;
    }
    return false;
}

}  // namespace

bool dans_emprise(const Immeuble& b, V3 p) {
    const float a = b.angle * 3.14159265f / 180, c = std::cos(a), s = std::sin(a), x = p.x - b.base.x, z = p.z - b.base.z;
    return std::fabs(x * c + z * s) < b.cote / 2 && std::fabs(z * c - x * s) < b.profondeur / 2;
}

int boucher_bas(Solide& s, const std::vector<Immeuble>& immeubles, size_t rang, Solide* vers, std::vector<V3>* pans) {
    constexpr float DEHORS = 1.5f, RUE = 4, CASE = 2.5f;
    const Immeuble& im = immeubles[rang];
    const float ouvert = im.ouvert, hx = im.cote / 2, hz = im.profondeur / 2;
    const float dedans = std::min(6.f, std::min(hx, hz) * 0.9f);           // une entrée peut être en retrait
    M4 t;
    const float an = im.angle * 3.14159265f / 180;
    t.m[0][0] = t.m[2][2] = std::cos(an);
    t.m[0][2] = std::sin(an); t.m[2][0] = -t.m[0][2];
    t.m[3][0] = im.base.x; t.m[3][2] = im.base.z;
    // Seulement les triangles proches du pied de l'immeuble.
    Boite zone;
    for (float x : {-hx - RUE, hx + RUE}) for (float z : {-hz - RUE, hz + RUE}) for (float y : {0.f, ouvert + 0.6f}) zone.ajouter(t.point({x, y, z}));
    std::vector<V3> pres;
    const std::vector<V3>& tous = s.avant_rangement();
    auto hors = [](float a, float b, float c, float mini, float maxi) { return (a < mini && b < mini && c < mini) || (a > maxi && b > maxi && c > maxi); };
    for (size_t i = 0; i + 2 < tous.size(); i += 3) {
        const V3 &a = tous[i], &b = tous[i + 1], &c = tous[i + 2];
        if (hors(a.x, b.x, c.x, zone.min.x, zone.max.x) || hors(a.z, b.z, c.z, zone.min.z, zone.max.z) || hors(a.y, b.y, c.y, zone.min.y, zone.max.y)) continue;
        pres.insert(pres.end(), {a, b, c});
    }
    int cases = 0;
    const int etages = std::max(1, int(std::ceil(ouvert / CASE)));
    const float haut = ouvert / float(etages);
    for (int face = 0; face < 4; face++) {
        const float demi = face & 1 ? hz : hx, loin = face & 1 ? hx : hz, sens = face < 2 ? 1.f : -1.f;
        auto place = [&](float u, float y, float d) { return t.point(face & 1 ? V3{sens * d, y, u} : V3{u, y, sens * d}); };
        const int n = std::max(1, int(std::ceil(2 * demi / CASE)));
        const float pas = 2 * demi / float(n);
        for (int i = 0; i < n; i++)
            for (int e = 0; e < etages; e++) {
                const float u = -demi + (float(i) + 0.5f) * pas, y = (float(e) + 0.5f) * haut;
                bool voisin = false;                                       // collé à un autre, ou tour posée sur un socle
                for (size_t k = 0; k < immeubles.size() && !voisin; k++) voisin = k != rang && dans_emprise(immeubles[k], place(u, y, loin + 0.3f));
                if (voisin || traverse(pres, place(u, y, loin + DEHORS), place(u, y, loin - dedans))) continue;
                // Campus en terrasse : ce mur serait sous le terrain. Un auvent, lui, ne va pas jusqu'à la rue.
                auto couvert = [&](float d) { return traverse(pres, place(u, y, loin + d), place(u, ouvert + 0.5f, loin + d)); };
                if (couvert(0.3f) && couvert(RUE - 0.1f)) continue;
                const V3 a = place(u - pas / 2, y - haut / 2, loin), b = place(u + pas / 2, y - haut / 2, loin);
                const V3 c = place(u - pas / 2, y + haut / 2, loin), d = place(u + pas / 2, y + haut / 2, loin);
                (vers ? *vers : s).ajouter(a, b, c);
                (vers ? *vers : s).ajouter(c, b, d);
                if (pans) pans->insert(pans->end(), {a, b, c, d});
                cases++;
            }
    }
    return cases;
}

}  // namespace sm2
