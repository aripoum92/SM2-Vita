#include "voies.hpp"

namespace sm2 {

// En-tête de 0x3C octets, table de carrefours, carrefours (taille variable), liste des carrefours de bord,
// puis les voies des voitures et celles des trottoirs. Les adresses sont nulles : tout se suit.
bool Voies::lire(Vue v) {
    routes.clear(); trottoirs.clear(); carrefours.clear();
    boite = Boite();
    const uint32_t nr = v.u32(0x08), nt = v.u32(0x10), nc = v.u32(0x2C), nb = v.u32(0x34);
    if (v.n < 0x40 || nr > 2000 || nt > 2000 || nc > 1000 || nb > nc) return false;
    size_t p = 0x3C + size_t(nc) * 4;
    for (uint32_t k = 0; k < nc; k++) {
        Carrefour c;
        for (int i = 0; i < 4; i++) c.rues[i] = v.texte(p + 0x3C + size_t(i) * 4, 4);
        c.bord = v.u16(p + 0x50);
        p += 0x54;
        for (Carrefour::Cote& s : c.cotes) {
            const uint32_t a = v.u32(p + 4), d = v.u32(p + 12);
            p += 0x18;
            if (a > 64 || d > 64 || !v.contient(p, size_t(a + d) * 8)) return false;
            for (uint32_t i = 0; i < a + d; i++) {
                const int n = v.lire<int32_t>(p + size_t(i) * 4);
                if (n == 0 || (n > 0 ? uint32_t(n) > nt : 0u - uint32_t(n) > nr)) return false;
                (i < a ? s.arrivees : s.departs).push_back(n);
            }
            p += size_t(a + d) * 8;        // la même liste suit, dans l'ordre où les voies se présentent en largeur
        }
        carrefours.push_back(std::move(c));
    }
    p += size_t(nb) * 4;
    for (int sorte = 0; sorte < 2; sorte++) {
        const uint32_t n = sorte ? nt : nr;
        p += size_t(n) * 4;
        for (uint32_t k = 0; k < n; k++) {
            const uint32_t np = v.u32(p + 4);
            Voie w;
            w.vers = v.lire<int32_t>(p + 0x5C);
            w.depuis = v.lire<int32_t>(p + 0x60);
            w.longueur = v.f32(p + 0x64);
            w.options = v.u32(p + 0x6C);
            p += 0x70;
            // Une longueur ou un point absurdes feraient des conversions en entier impossibles et des trajets sans fin.
            if (!(w.longueur >= 0 && w.longueur <= 1e5f)) return false;
            if (np < 2 || np > 200 || !v.contient(p, size_t(np) * 12) || uint32_t(w.vers) >= nc || uint32_t(w.depuis) >= nc) return false;
            for (uint32_t i = 0; i < np; i++) {
                const V3 q{v.f32(p + size_t(i) * 12), v.f32(p + size_t(i) * 12 + 4), v.f32(p + size_t(i) * 12 + 8)};
                if (!(std::fabs(q.x) <= 1e6f && std::fabs(q.y) <= 1e6f && std::fabs(q.z) <= 1e6f)) return false;
                w.points.push_back(q);
                boite.ajouter(q);
            }
            p += size_t(np) * 12;
            (sorte ? trottoirs : routes).push_back(std::move(w));
        }
    }
    return p == v.n;                       // le fichier doit être consommé en entier
}

}  // namespace sm2
