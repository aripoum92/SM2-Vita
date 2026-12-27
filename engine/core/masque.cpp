#include "masque.hpp"
#include <algorithm>
#include <cmath>

namespace sm2 {

namespace {
constexpr float RIEN = -1e9f, TOUR = 6.28318531f, RETRAIT = 0.4f;
}

float Masque::palier(int k) {
    static const float P[PALIERS] = {6, 12, 20, 30, 42, 58, 78, 104, 140, 190, 260, 350, 480, 660};
    return P[k];
}

// Angle de (x, z) en directions, à 0,2 direction près : bien plus rapide que atan2.
static float angle(float x, float z) {
    const float ax = std::fabs(x), az = std::fabs(z), g = std::max(ax, az), p = std::min(ax, az);
    if (g < 1e-6f) return 0;
    const float r = p / g;
    float a = r * (0.97239f - 0.19195f * r * r);          // erreur au plus 0,005 rad
    if (ax > az) a = TOUR / 4 - a;
    if (z < 0) a = TOUR / 2 - a;
    return (x < 0 ? -a : a) * (float(Masque::DIRECTIONS) / TOUR);
}

static float replier(float d) { return d > Masque::DIRECTIONS / 2 ? d - Masque::DIRECTIONS : d < -Masque::DIRECTIONS / 2 ? d + Masque::DIRECTIONS : d; }

void Masque::preparer(V3 oeil) {
    if (sens_.empty()) for (int i = 0; i < DIRECTIONS; i++) sens_.push_back({std::sin(float(i) * TOUR / DIRECTIONS), 0, std::cos(float(i) * TOUR / DIRECTIONS)});
    oeil_ = oeil;
    poses_ = 0;
    std::fill(pente_.begin(), pente_.end(), RIEN);
}

void Masque::poser(const Immeuble& b) {
    const float a = b.angle * TOUR / 360, c = std::cos(a), s = std::sin(a), dx = oeil_.x - b.base.x, dz = oeil_.z - b.base.z;
    // L'œil dans le repère de l'immeuble : x suit (c, s), z suit (-s, c).
    const float ox = dx * c + dz * s, oz = dz * c - dx * s, l = b.cote * 0.5f - RETRAIT, p = b.profondeur * 0.5f - RETRAIT;
    if (l < 1 || p < 1 || (std::fabs(ox) < l + RETRAIT && std::fabs(oz) < p + RETRAIT)) return;
    const float haut = b.base.y + b.hauteur - oeil_.y;
    // Étendue en directions : l'écart de chaque coin au centre, qui reste sous un demi-tour.
    const float centre = angle(-dx, -dz);
    float de = 0, vers = 0;
    for (int k = 0; k < 4; k++) {
        const float x = (k & 1 ? l : -l) - ox, z = (k & 2 ? p : -p) - oz;
        const float e = replier(angle(x * c - z * s, x * s + z * c) - centre);
        de = std::min(de, e); vers = std::max(vers, e);
    }
    const int i0 = int(std::floor(centre + de)), i1 = int(std::ceil(centre + vers));     // un peu large : le rectangle tranche
    if (i1 < i0) return;
    poses_++;
    for (int i = i0; i <= i1; i++) {
        const int d = i & (DIRECTIONS - 1);
        const V3& w = sens_[size_t(d)];
        const float vx = w.x * c + w.z * s, vz = w.z * c - w.x * s;
        float t0 = 0, t1 = 1e9f;                          // entrée et sortie du rectangle
        for (int k = 0; k < 2; k++) {
            const float o = k ? oz : ox, v = k ? vz : vx, m = k ? p : l;
            if (std::fabs(v) < 1e-6f) { if (std::fabs(o) > m) t1 = -1; continue; }
            const float u = (-m - o) / v, q = (m - o) / v;
            t0 = std::max(t0, std::min(u, q));
            t1 = std::min(t1, std::max(u, q));
        }
        if (t1 <= t0 || t0 < 0.05f) continue;
        const float t = haut > 0 ? t0 : t1, pente = haut / t;
        int k = 0;
        while (k < PALIERS && palier(k) < t) k++;
        if (k < PALIERS) { float& q = pente_[size_t(k * DIRECTIONS + d)]; if (pente > q) q = pente; }
    }
}

void Masque::fermer() {
    for (int k = 1; k < PALIERS; k++) {
        const float* avant = &pente_[size_t((k - 1) * DIRECTIONS)];
        float* ici = &pente_[size_t(k * DIRECTIONS)];
        for (int d = 0; d < DIRECTIONS; d++) ici[d] = ici[d] > avant[d] ? ici[d] : avant[d];
    }
}

Masque::Regard Masque::sonder(const Boite& b) const {
    Regard r;
    const float ex = std::max({b.min.x - oeil_.x, oeil_.x - b.max.x, 0.f}), ez = std::max({b.min.z - oeil_.z, oeil_.z - b.max.z, 0.f});
    const float pres = std::sqrt(ex * ex + ez * ez);
    if (pres < palier(0)) return r;
    int k = PALIERS - 1;
    while (palier(k) > pres) k--;
    const float fx = std::max(b.max.x - oeil_.x, oeil_.x - b.min.x), fz = std::max(b.max.z - oeil_.z, oeil_.z - b.min.z);
    const float centre = angle((b.min.x + b.max.x) * 0.5f - oeil_.x, (b.min.z + b.max.z) * 0.5f - oeil_.z);
    float de = 0, a = 0;
    for (int i = 0; i < 4; i++) {
        const float e = replier(angle((i & 1 ? b.max.x : b.min.x) - oeil_.x, (i & 2 ? b.max.z : b.min.z) - oeil_.z) - centre);
        de = std::min(de, e); a = std::max(a, e);
    }
    const int i0 = int(std::floor(centre + de - 0.5f)), i1 = int(std::ceil(centre + a + 0.5f));
    const float* q = &pente_[size_t(k * DIRECTIONS)];
    float creux = 1e9f;
    for (int i = i0; i <= i1; i++) creux = std::min(creux, q[i & (DIRECTIONS - 1)]);
    r.creux = creux;
    r.pres = pres;
    r.loin = std::sqrt(fx * fx + fz * fz);
    return r;
}

void trancher(Lot& l) {
    const size_t n = l.indices.size() / 3;
    l.tranches.clear();
    if (!n) return;
    const float cote = n < 150 ? 150.f : n < 900 ? 75.f : 50.f;
    struct Tri { uint32_t cle; uint32_t i; };
    std::vector<Tri> t(n);
    // Cases rangées en serpent entrelacé : deux cases voisines se suivent souvent, et partent alors dans le même appel.
    auto etaler = [](uint32_t v) { v &= 0xFFFF; v = (v | v << 8) & 0x00FF00FF; v = (v | v << 4) & 0x0F0F0F0F; v = (v | v << 2) & 0x33333333; return (v | v << 1) & 0x55555555; };
    for (size_t i = 0; i < n; i++) {
        float x = 0, z = 0;
        for (size_t k = 0; k < 3; k++) { const SommetRendu& s = l.sommets[l.indices[i * 3 + k]]; x += s.x; z += s.z; }
        const int cx = int(std::floor(x / 3 / cote)) + 0x4000, cz = int(std::floor(z / 3 / cote)) + 0x4000;
        t[i] = {etaler(uint32_t(cx)) | etaler(uint32_t(cz)) << 1, uint32_t(i)};     // au plus 30 bits
    }
    std::stable_sort(t.begin(), t.end(), [](const Tri& a, const Tri& b) { return a.cle < b.cle; });
    std::vector<uint16_t> r;
    r.reserve(l.indices.size());
    for (size_t i = 0; i < n; i++) {
        if (!i || t[i].cle != t[i - 1].cle) l.tranches.push_back({uint32_t(r.size()), 0, Boite(), t[i].cle ^ uint32_t(cote) << 25, 0});
        Tranche& u = l.tranches.back();
        for (size_t k = 0; k < 3; k++) {
            const uint16_t s = l.indices[t[i].i * 3 + k];
            r.push_back(s);
            u.boite.ajouter({l.sommets[s].x, l.sommets[s].y, l.sommets[s].z});
        }
        u.nombre += 3;
    }
    l.indices = std::move(r);
}

}  // namespace sm2
