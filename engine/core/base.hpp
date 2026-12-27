// Types et outils communs. Le cœur ne dépend d'aucune plateforme.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace sm2 {

using Octets = std::vector<uint8_t>;

// Vue bornée sur des octets petit-boutistes : une lecture hors limites rend 0 au lieu de planter.
struct Vue {
    const uint8_t* d = nullptr;
    size_t n = 0;
    Vue() = default;
    Vue(const uint8_t* p, size_t t) : d(p), n(t) {}
    Vue(const Octets& o) : d(o.data()), n(o.size()) {}
    bool contient(size_t p, size_t t) const { return p <= n && t <= n - p; }
    template <class T> T lire(size_t p) const {
        T v{};
        if (contient(p, sizeof v)) std::memcpy(&v, d + p, sizeof v);
        return v;
    }
    uint8_t u8(size_t p) const { return p < n ? d[p] : 0; }
    uint16_t u16(size_t p) const { return lire<uint16_t>(p); }
    uint32_t u32(size_t p) const { return lire<uint32_t>(p); }
    float f32(size_t p) const { return lire<float>(p); }
    Vue sous(size_t p, size_t t) const { return contient(p, t) ? Vue(d + p, t) : Vue(); }
    std::string texte(size_t p, size_t max) const {
        std::string s;
        for (size_t i = 0; i < max && p + i < n && d[p + i]; i++) s += char(d[p + i]);
        return s;
    }
};

inline std::string majuscules(std::string s) {
    for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32;
    return s;
}

struct V3 {
    float x = 0, y = 0, z = 0;
    V3 operator+(V3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    V3 operator-(V3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    V3 operator*(float k) const { return {x * k, y * k, z * k}; }
};
inline float scal(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 vect(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 unite(V3 a) { float l = std::sqrt(scal(a, a)); return l > 1e-9f ? a * (1 / l) : V3{0, 1, 0}; }

// Matrice du jeu : vecteurs lignes, point' = point * M.
struct M4 {
    float m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    V3 point(V3 p) const {
        return {p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + m[3][0],
                p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + m[3][1],
                p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + m[3][2]};
    }
    V3 direction(V3 p) const {
        return {p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0], p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1],
                p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2]};
    }
};

struct Boite {
    V3 min{1e30f, 1e30f, 1e30f}, max{-1e30f, -1e30f, -1e30f};
    void ajouter(V3 p) {
        min = {std::fmin(min.x, p.x), std::fmin(min.y, p.y), std::fmin(min.z, p.z)};
        max = {std::fmax(max.x, p.x), std::fmax(max.y, p.y), std::fmax(max.z, p.z)};
    }
    bool vide() const { return min.x > max.x; }
    bool dedans(V3 p, float marge = 0) const { return p.x > min.x - marge && p.x < max.x + marge && p.y > min.y - marge && p.y < max.y + marge && p.z > min.z - marge && p.z < max.z + marge; }
};

}  // namespace sm2
