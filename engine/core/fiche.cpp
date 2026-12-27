#include "fiche.hpp"

namespace sm2 {

std::map<std::string, std::vector<std::pair<std::string, size_t>>> table_des_gestes(Vue v) {
    std::map<std::string, std::vector<std::pair<std::string, size_t>>> r;
    for (size_t p = 0x40; p + 0x80 < v.n; p += 4) {
        if (v.u32(p + 0x1C) != 0x02000000 || v.u8(p) < 'A' || v.u8(p) > 'Z' || v.u32(p + 0x50 + 0x1C) != 0x01000000 || v.u8(p + 0x50) < 'A') continue;
        std::vector<std::pair<std::string, size_t>> l;
        size_t q = p + 0x50;
        for (; v.contient(q, 0x28) && v.u8(q + 0x1F) == 1 && v.u8(q) >= 'A' && v.u8(q) <= 'Z' && l.size() < 600; q += 0x28) l.push_back({v.texte(q, 0x1F), v.u16(q + 0x24)});      // le nom peut occuper 30 caractères
        for (const auto& g : l) {
            q = (q + 7) & ~size_t(7);
            const size_t taille = v.u32(q + 4);
            if (!v.contient(q, 16) || taille > 0x4000 || g.second * 0x40 > taille) return r;
            for (size_t k = 0; k < g.second; k++) r[g.first].push_back({v.texte(q + 16 + k * 0x40, 0x1C), q + 16 + k * 0x40});
            q += 16 + taille;
        }
        return r;
    }
    return r;
}

// Un geste : nom sur 0x1C octets, 0x01000000, poids, dégâts, drapeaux, puis la marque B4B4 à +0x34. Les gestes d'attaque du héros ont ensuite
// de quoi lancer la victime : direction à +0x8C, vitesse à +0xC8. La vie suit la réaction SHOOT_THRU, à +0x68.
static bool lire_coup(Vue v, size_t p, FicheCoup& x) {
    if (!v.contient(p, 0x40) || v.u32(p + 0x1C) != 0x01000000 || v.u16(p + 0x34) != 0xB4B4) return false;
    const uint32_t degats = v.u32(p + 0x24);
    if (!degats || degats > 1000) return false;
    x.degats = int(degats);
    x.drapeaux = v.u32(p + 0x28);
    const float haut = v.contient(p, 0xDC) ? v.f32(p + 0x90) : 0, vite = v.contient(p, 0xDC) ? v.f32(p + 0xC8) : 0;
    x.lance = haut > 0.2f && haut <= 1 && vite > 0 && vite <= 60 ? vite : 0;
    return true;
}

FicheCombat lire_combat(Vue v) {
    FicheCombat r;
    for (const auto& g : table_des_gestes(v)) for (const auto& x : g.second) { FicheCoup c; if (lire_coup(v, x.second, c)) r.actions[g.first].push_back({x.first, c}); }
    for (size_t p = 0; v.contient(p, 0x40); p += 4) {
        const uint8_t c = v.u8(p);
        if (c < 'A' || c > 'Z') continue;
        FicheCoup x;
        if (!r.vie && c == 'S' && v.contient(p, 0x74) && v.texte(p, 0x1C) == "SHOOT_THRU") {
            const uint32_t n = v.u32(p + 0x68);
            if (n > 0 && n < 200000 && v.u32(p + 0x70) == n) r.vie = int(n);
        } else if (lire_coup(v, p, x)) r.coups.emplace(v.texte(p, 0x1C), x);
    }
    return r;
}

FicheTir lire_tir(Vue v) {
    FicheTir t;
    if (!v.contient(0, 0x198)) return t;
    const uint32_t d = v.u32(0x13C), n = v.u32(0x140);
    const float c = v.f32(0x154), e = v.f32(0x164);
    if (d > 0 && d <= 500 && n > 0 && n <= 200 && n == v.u32(0x144) && c > 0.01f && c < 20) { t.degats = int(d); t.chargeur = int(n); t.cadence = c; t.ecart = e >= 0 && e < 1 ? e : 0; }
    return t;
}

}  // namespace sm2
