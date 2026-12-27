#include "carte.hpp"
#include <algorithm>

namespace sm2 {

namespace {

SommetCarte entre(const SommetCarte& a, const SommetCarte& b, float k) {
    SommetCarte s{a.x + (b.x - a.x) * k, a.z + (b.z - a.z) * k, {}};
    for (int i = 0; i < 4; i++) s.c[i] = uint8_t(float(a.c[i]) + float(int(b.c[i]) - int(a.c[i])) * k + 0.5f);
    return s;
}

}  // namespace

void Carte::teindre(const uint8_t jeu[4], uint8_t ecran[4]) {
    // Le noir du fichier est l'eau (lac du parc, mer) : on la montre bleue. Le reste est éclairci pour le petit disque.
    if (!jeu[0] && !jeu[1] && !jeu[2]) { ecran[0] = 24; ecran[1] = 52; ecran[2] = 86; }
    else for (int i = 0; i < 3; i++) ecran[i] = uint8_t(std::min(255, int(jeu[i]) * 14 / 5));
    ecran[3] = uint8_t(std::min(255, int(jeu[3]) * 2));
}

bool fabriquer_tuile(const std::string& quartier, const Modele& m, TuileCarte& t) {
    t = TuileCarte();
    t.quartier = quartier;
    struct Tri { float y; uint16_t i[3]; };
    std::vector<Tri> tris;
    Boite b;
    for (const Morceau& q : m.morceaux) {
        const size_t base = t.sommets.size();
        if (base + q.sommets.size() > 65535) break;
        for (const Sommet& s : q.sommets) {
            SommetCarte c{s.p.x, s.p.z, {}};
            Carte::teindre(s.c, c.c);
            t.sommets.push_back(c);
            b.ajouter(s.p);
        }
        for (size_t i = 0; i + 2 < q.indices.size(); i += 3) {
            const uint32_t a = q.indices[i], d = q.indices[i + 1], e = q.indices[i + 2];
            if (std::max({a, d, e}) >= q.sommets.size()) continue;
            tris.push_back({q.sommets[a].p.y + q.sommets[d].p.y + q.sommets[e].p.y,
                            {uint16_t(base + a), uint16_t(base + d), uint16_t(base + e)}});
        }
    }
    if (tris.empty()) return false;
    std::stable_sort(tris.begin(), tris.end(), [](const Tri& a, const Tri& d) { return a.y < d.y; });
    t.indices.reserve(tris.size() * 3);
    for (const Tri& x : tris) t.indices.insert(t.indices.end(), x.i, x.i + 3);
    t.sommets.shrink_to_fit();
    t.x0 = b.min.x; t.z0 = b.min.z; t.x1 = b.max.x; t.z1 = b.max.z;
    return true;
}

bool Carte::ajouter(const std::string& quartier, const Modele& m) {
    auto t = std::make_shared<TuileCarte>();
    if (!fabriquer_tuile(quartier, m, *t)) return false;
    poser(t);
    return true;
}

size_t Carte::octets() const {
    size_t n = 0;
    for (const auto& t : tuiles_) n += sizeof(TuileCarte) + t.second->sommets.capacity() * sizeof(SommetCarte) + t.second->indices.capacity() * 2;
    return n;
}

void Carte::decouper(float x, float z, float rayon, float angle, std::vector<SommetCarte>& sortie) const {
    constexpr float PI = 3.14159265f;
    const float dedans = rayon * std::cos(PI / COTES);     // cercle inscrit dans le polygone
    float nx[COTES], nz[COTES];
    for (int k = 0; k < COTES; k++) {
        const float a = angle + (float(k) + 0.5f) * 2 * PI / COTES;
        nx[k] = std::sin(a); nz[k] = std::cos(a);
    }
    auto loin = [&](const SommetCarte& s) { return (s.x - x) * (s.x - x) + (s.z - z) * (s.z - z) > dedans * dedans; };
    for (const auto& tuile : tuiles_) {
        const TuileCarte& t = *tuile.second;
        if (t.x1 < x - rayon || t.x0 > x + rayon || t.z1 < z - rayon || t.z0 > z + rayon) continue;
        for (size_t j = 0; j + 2 < t.indices.size(); j += 3) {
            const SommetCarte &a = t.sommets[t.indices[j]], &b = t.sommets[t.indices[j + 1]], &c = t.sommets[t.indices[j + 2]];
            if (std::max({a.x, b.x, c.x}) < x - rayon || std::min({a.x, b.x, c.x}) > x + rayon ||
                std::max({a.z, b.z, c.z}) < z - rayon || std::min({a.z, b.z, c.z}) > z + rayon) continue;
            if (!loin(a) && !loin(b) && !loin(c)) { sortie.insert(sortie.end(), {a, b, c}); continue; }
            // Sutherland-Hodgman : chaque côté du polygone ajoute au plus un sommet.
            SommetCarte p[COTES + 4] = {a, b, c}, q[COTES + 4];
            int np = 3;
            for (int k = 0; k < COTES && np; k++) {
                int nq = 0;
                for (int u = 0; u < np; u++) {
                    const SommetCarte &s = p[u], &v = p[(u + 1) % np];
                    const float ds = (s.x - x) * nx[k] + (s.z - z) * nz[k] - dedans;
                    const float dv = (v.x - x) * nx[k] + (v.z - z) * nz[k] - dedans;
                    if (ds <= 0 && nq < COTES + 4) q[nq++] = s;
                    if ((ds <= 0) != (dv <= 0) && nq < COTES + 4) q[nq++] = entre(s, v, ds / (ds - dv));
                }
                np = nq;
                std::copy(q, q + nq, p);
            }
            for (int u = 2; u < np; u++) sortie.insert(sortie.end(), {p[0], p[u - 1], p[u]});
        }
    }
}

}  // namespace sm2
