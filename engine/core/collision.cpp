#include "collision.hpp"
#include <algorithm>

namespace sm2 {

void Solide::ajouter(V3 a, V3 b, V3 c) {
    V3 n = vect(b - a, c - a);
    if (scal(n, n) < 1e-8f) return;
    for (V3 p : {a, b, c}) { brut_.push_back(p); boite.ajouter(p); }
}

void Solide::ranger() {
    if (brut_.empty()) return;
    V3 e = boite.max - boite.min;
    pas_ = std::max({e.x, e.y, e.z, 1.f}) / 65000.f;
    nx_ = int(e.x / CASE) + 1; nz_ = int(e.z / CASE) + 1;
    t_.reserve(brut_.size() * 3);
    for (V3 p : brut_)
        for (float v : {p.x - boite.min.x, p.y - boite.min.y, p.z - boite.min.z}) t_.push_back(uint16_t(v / pas_ + 0.5f));
    std::vector<V3>().swap(brut_);
    // Une liste des cases touchées, triangle après triangle, puis le rangement par case. Un triangle n'entre que dans les cases que sa boîte touche.
    std::vector<uint32_t> nombre(size_t(nx_) * size_t(nz_) + 1, 0);
    auto cases = [&](size_t i, auto f) {
        V3 a = lire(i), b = lire(i + 3), c = lire(i + 6);
        float x0 = std::min({a.x, b.x, c.x}) - boite.min.x, x1 = std::max({a.x, b.x, c.x}) - boite.min.x;
        float z0 = std::min({a.z, b.z, c.z}) - boite.min.z, z1 = std::max({a.z, b.z, c.z}) - boite.min.z;
        const int cx0 = int(x0 / CASE), cz0 = int(z0 / CASE);
        if (cx0 == std::min(nx_ - 1, int(x1 / CASE)) && cz0 == std::min(nz_ - 1, int(z1 / CASE))) { f(size_t(cz0) * size_t(nx_) + size_t(cx0)); return; }       // le cas courant
        // Côté du triangle vu du dessus : écarte les cases qu'un grand mur en biais ne traverse pas.
        V3 q[3] = {a - boite.min, b - boite.min, c - boite.min};
        for (int z = int(z0 / CASE); z <= std::min(nz_ - 1, int(z1 / CASE)); z++)
            for (int x = int(x0 / CASE); x <= std::min(nx_ - 1, int(x1 / CASE)); x++) {
                bool dehors = false;
                for (int k = 0; k < 3 && !dehors; k++) {
                    V3 u = q[k], v = q[(k + 1) % 3], w = q[(k + 2) % 3];
                    float nx = v.z - u.z, nz = u.x - v.x, s = nx * (w.x - u.x) + nz * (w.z - u.z);
                    if (std::fabs(nx) + std::fabs(nz) < 1e-3f) continue;
                    if (s < 0) nx = -nx, nz = -nz, s = -s;
                    float cx = (float(x) + 0.5f) * CASE - u.x, cz = (float(z) + 0.5f) * CASE - u.z;
                    float marge = (std::fabs(nx) + std::fabs(nz)) * (CASE * 0.5f + 0.02f), m = nx * cx + nz * cz;
                    dehors = m < -marge || m > s + marge;
                }
                if (!dehors) f(size_t(z) * size_t(nx_) + size_t(x));
            }
    };
    static thread_local std::vector<uint32_t> touchees;            // case, puis un bit au premier de chaque triangle
    touchees.clear();
    for (size_t i = 0; i < t_.size(); i += 9) {
        const size_t avant = touchees.size();
        cases(i, [&](size_t c) { nombre[c + 1]++; touchees.push_back(uint32_t(c)); });
        if (touchees.size() == avant) touchees.push_back(0x7FFFFFFF);      // nulle part : garde sa place
        touchees[avant] |= 0x80000000u;
    }
    for (size_t c = 1; c < nombre.size(); c++) nombre[c] += nombre[c - 1];
    debut_ = nombre;
    liste_.resize(nombre.back());
    uint32_t i = uint32_t(-9);
    for (uint32_t c : touchees) {
        if (c & 0x80000000u) i += 9;
        c &= 0x7FFFFFFF;
        if (c != 0x7FFFFFFF) liste_[nombre[c]++] = i;
    }
}

void Collision::poser(const std::string& q, std::shared_ptr<const Solide> s) {
    if (s && s->triangles()) quartiers_[q] = std::move(s);
    else quartiers_.erase(q);
}

size_t Collision::octets() const {
    size_t n = 0;
    for (auto& q : quartiers_) n += q.second->octets();
    return n;
}

bool Collision::rayon(V3 o, V3 dir, float longueur, Impact& im) const {
    dir = unite(dir);
    float mieux = longueur;
    bool touche = false;
    const float inv[3] = {std::fabs(dir.x) > 1e-7f ? 1 / dir.x : 1e30f, std::fabs(dir.y) > 1e-7f ? 1 / dir.y : 1e30f, std::fabs(dir.z) > 1e-7f ? 1 / dir.z : 1e30f};
    for (auto& qq : quartiers_) {
        const Solide& s = *qq.second;
        // Entrée et sortie dans la boîte du quartier.
        float t0 = 0, t1 = mieux;
        const float po[3] = {o.x, o.y, o.z}, bmin[3] = {s.boite.min.x, s.boite.min.y, s.boite.min.z}, bmax[3] = {s.boite.max.x, s.boite.max.y, s.boite.max.z};
        const float dd[3] = {dir.x, dir.y, dir.z};
        bool rate = false;
        for (int k = 0; k < 3 && !rate; k++) {
            if (std::fabs(dd[k]) < 1e-7f) { rate = po[k] < bmin[k] - 0.01f || po[k] > bmax[k] + 0.01f; continue; }
            float a = (bmin[k] - 0.01f - po[k]) * inv[k], b = (bmax[k] + 0.01f - po[k]) * inv[k];
            if (a > b) std::swap(a, b);
            t0 = std::max(t0, a); t1 = std::min(t1, b);
            rate = t0 > t1;
        }
        if (rate) continue;
        const float C = Solide::CASE;
        V3 e = o + dir * t0 - s.boite.min;
        int x = std::min(s.nx_ - 1, std::max(0, int(e.x / C))), z = std::min(s.nz_ - 1, std::max(0, int(e.z / C)));
        const int px = dir.x > 0 ? 1 : -1, pz = dir.z > 0 ? 1 : -1;
        auto bord = [&](int c, int sens, float origine, float mini, float iv) { return (mini + float(c + (sens > 0)) * C - origine) * iv; };
        float tx = std::fabs(dir.x) > 1e-7f ? bord(x, px, o.x, s.boite.min.x, inv[0]) : 1e30f;
        float tz = std::fabs(dir.z) > 1e-7f ? bord(z, pz, o.z, s.boite.min.z, inv[2]) : 1e30f;
        const float dx = std::fabs(C * inv[0]), dz = std::fabs(C * inv[2]);
        while (x >= 0 && z >= 0 && x < s.nx_ && z < s.nz_) {
            size_t c = size_t(z) * size_t(s.nx_) + size_t(x);
            for (uint32_t k = s.debut_[c]; k < s.debut_[c + 1]; k++) {
                size_t i = s.liste_[k];
                V3 a = s.lire(i), u = s.lire(i + 3) - a, v = s.lire(i + 6) - a, p = vect(dir, v);
                float det = scal(u, p);
                if (std::fabs(det) < 1e-9f) continue;
                float id = 1 / det;
                V3 w = o - a;
                float bu = scal(w, p) * id;
                if (bu < -0.0005f || bu > 1.0005f) continue;
                V3 r = vect(w, u);
                float bv = scal(dir, r) * id;
                if (bv < -0.0005f || bu + bv > 1.0005f) continue;
                float t = scal(v, r) * id;
                if (t < 0 || t >= mieux) continue;
                mieux = t;
                touche = true;
                im.normale = unite(vect(u, v));
                if (scal(im.normale, dir) > 0) im.normale = im.normale * -1.f;
            }
            float sortie = std::min(tx, tz);
            if (sortie > t1 || (touche && mieux <= sortie)) break;
            if (tx < tz) { x += px; tx += dx; } else { z += pz; tz += dz; }
        }
    }
    im.distance = mieux;
    im.point = o + dir * mieux;
    return touche;
}

// Point du triangle le plus proche de p.
static V3 proche(V3 p, V3 a, V3 b, V3 c) {
    V3 ab = b - a, ac = c - a, ap = p - a;
    float d1 = scal(ab, ap), d2 = scal(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    V3 bp = p - b;
    float d3 = scal(ab, bp), d4 = scal(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    V3 cp = p - c;
    float d5 = scal(ab, cp), d6 = scal(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    float k = 1 / (va + vb + vc);
    return a + ab * (vb * k) + ac * (vc * k);
}

int Collision::repousser(V3& centre, float rayon, V3& normale) const {
    int contacts = 0;
    float pire = 0;
    for (int tour = 0; tour < 4; tour++) {
        float profond = 0;
        V3 n;
        for (auto& qq : quartiers_) {
            const Solide& s = *qq.second;
            const Boite& b = s.boite;
            if (centre.x < b.min.x - rayon || centre.x > b.max.x + rayon || centre.z < b.min.z - rayon || centre.z > b.max.z + rayon ||
                centre.y < b.min.y - rayon || centre.y > b.max.y + rayon) continue;
            const float C = Solide::CASE;
            int x0 = std::max(0, int((centre.x - rayon - b.min.x) / C)), x1 = std::min(s.nx_ - 1, int((centre.x + rayon - b.min.x) / C));
            int z0 = std::max(0, int((centre.z - rayon - b.min.z) / C)), z1 = std::min(s.nz_ - 1, int((centre.z + rayon - b.min.z) / C));
            for (int z = z0; z <= z1; z++)
                for (int x = x0; x <= x1; x++) {
                    size_t c = size_t(z) * size_t(s.nx_) + size_t(x);
                    for (uint32_t k = s.debut_[c]; k < s.debut_[c + 1]; k++) {
                        size_t i = s.liste_[k];
                        // Rejet rapide en hauteur, directement sur les entiers.
                        float ya = float(std::min({s.t_[i + 1], s.t_[i + 4], s.t_[i + 7]})) * s.pas_ + b.min.y;
                        float yb = float(std::max({s.t_[i + 1], s.t_[i + 4], s.t_[i + 7]})) * s.pas_ + b.min.y;
                        if (centre.y + rayon < ya || centre.y - rayon > yb) continue;
                        V3 d = centre - proche(centre, s.lire(i), s.lire(i + 3), s.lire(i + 6));
                        float l = std::sqrt(scal(d, d));
                        if (l >= rayon || l < 1e-5f) continue;
                        if (rayon - l > profond) { profond = rayon - l; n = d * (1 / l); }
                    }
                }
        }
        if (profond <= 1e-4f) break;
        centre = centre + n * (profond + 1e-4f);
        contacts++;
        if (profond > pire) { pire = profond; normale = n; }
    }
    return contacts;
}

}  // namespace sm2
