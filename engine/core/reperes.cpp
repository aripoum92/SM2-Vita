#include "reperes.hpp"

namespace sm2 {

namespace { size_t aligner(size_t p, size_t n) { return n > 1 ? (p + n - 1) / n * n : p; } }

// Même parcours de la partie fixe que Animation::lire, sans toucher aux données compressées.
bool lire_reperes(Vue f, const Squelette& s, Reperes& r) {
    r.temps.clear();
    const size_t a = 0x70;
    const float duree = f.f32(a + 0x38);
    if (f.lire<int32_t>(a + 0x44) <= 0 || !(duree >= 0) || duree > 1000) return false;
    size_t p = aligner(a + 0x80, 4);
    std::vector<uint32_t> presents;
    for (int i = 0; i < (s.canaux + 31) / 32; i++, p += 4) presents.push_back(f.u32(p));
    auto present = [&](int c) { return size_t(c >> 5) < presents.size() && (presents[size_t(c >> 5)] >> (c & 31) & 1); };
    const size_t fixe = aligner(p, f.u32(a + 0x58)), fin = fixe + f.u32(a + 0x54);
    if (fin > f.n || fin < fixe) return false;
    size_t k = fixe;
    for (const Squelette::Groupe& g : s.groupes) {
        k = aligner(k, 4);
        if (g.codec != Squelette::SIGNAL && g.codec != Squelette::COMPTEUR) k += 4;      // échelle du groupe
        if (g.codec == Squelette::TRAJECTOIRE) k = fixe + aligner(k - fixe, 16);
        for (int i = 0; i < g.nombre; i++) {
            const bool la = present(g.premier + i);
            if (g.codec == Squelette::TRAJECTOIRE && la) k += 0x20;
            if (g.codec == Squelette::MEMBRE && la) k++;
            if (g.codec == Squelette::COMPTEUR && la) return false;
            if (g.codec != Squelette::SIGNAL) continue;
            r.temps.push_back({});
            if (!la) continue;
            const uint32_t n = f.u32(k);
            k += 4;
            if (n > 256 || k + size_t(n) * 4 > fin) { r.temps.clear(); return false; }
            for (uint32_t j = 0; j < n; j++, k += 4) {
                const float t = f.f32(k);
                if (!(t >= -0.001f && t <= duree + 0.05f) || (j && t < r.temps.back().back())) { r.temps.clear(); return false; }
                r.temps.back().push_back(t);
            }
        }
    }
    return true;
}

}  // namespace sm2
