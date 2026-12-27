#include "missions.hpp"
#include <cmath>

namespace sm2 {

// En-tête : à 0x14, huit nombres d'éléments (16 bits, marque 0x0100 au-dessus) suivis chacun d'un mot nul :
// positions, plans de caméra, repères, ancrages, nombres, textes, ?, missions. Les données commencent à 0x58, dans cet ordre :
//   positions (12 octets), plans (24), repères (36), ancrages (48), nombres (4), un mot sans usage par texte,
//   une fiche de 0x28 octets par mission : +0xC nombre de cas, +0x14 nombre de conditions, +0x1C combien chaque cas prend de chaque liste,
//   puis pour chaque mission ses cas (0x30 octets : position, puis rang de départ dans chaque liste), ses conditions (12), son nom ;
//   enfin, sur un multiple de 16, les textes.
// Une condition : place d'une variable, nombre ou place d'une autre variable, genre. Bits du genre : 0x40 la variable est de la partie,
// 0x80 comparée à une variable de la partie, 0x100 à une variable commune, 0x200 à un nombre.
bool lire_missions(Vue v, std::vector<CasMission>& cas) {
    cas.clear();
    if (!v.contient(0, 0x58)) return false;
    uint32_t n[8];
    for (size_t i = 0; i < 8; i++) {
        n[i] = v.u32(0x14 + i * 8);
        if (n[i] >> 16 != 0x0100) return false;
        n[i] &= 0xFFFF;
    }
    if (n[6]) return false;
    const size_t positions = 0x58, plans = positions + n[0] * size_t(12), reperes = plans + n[1] * size_t(24), ancrages = reperes + n[2] * size_t(36),
                 nombres = ancrages + n[3] * size_t(48), fiches = nombres + (n[4] + size_t(n[5])) * 4;
    size_t p = fiches + n[7] * size_t(0x28);
    if (!v.contient(0, p)) return false;
    auto chaine = [&](std::string& s) {
        const uint32_t l = v.u32(p);
        if (!v.contient(p, 4) || !l || l > 1000 || !v.contient(p + 4, l)) return false;
        s = v.texte(p + 4, l);
        p += 4 + ((l + 3) & ~size_t(3));
        return true;
    };
    auto v3 = [&](size_t q) { return V3{v.f32(q), v.f32(q + 4), v.f32(q + 8)}; };
    struct Suite { size_t cas; uint32_t debut, nombre; };
    std::vector<Suite> suites;                             // textes à rendre à leur cas, une fois lus
    for (uint32_t i = 0; i < n[7]; i++) {
        const size_t f = fiches + i * size_t(0x28);
        const uint32_t nb = v.u32(f + 12) & 0xFFFF, exigences = v.u32(f + 20) & 0xFFFF;
        const uint8_t* prend = v.d + f + 0x1C;             // octets 1 à 6 : positions, plans, repères, ancrages, nombres, textes
        const size_t premier = cas.size(), debut = p;
        if (!v.contient(p, nb * size_t(0x30) + exigences * size_t(12))) return false;
        auto conditions = std::make_shared<std::vector<Condition>>();
        for (uint32_t k = 0; k < exigences; k++) {
            const size_t q = debut + nb * size_t(0x30) + k * size_t(12);
            const uint32_t g = v.u32(q + 8);
            Condition x;
            x.variable = v.u32(q);
            x.genre = g;
            x.partie = (g & 0x40) != 0;
            x.autre = (g & 0x180) != 0;
            x.autre_partie = (g & 0x80) != 0;
            if (x.autre) x.place = v.u32(q + 4); else x.valeur = v.f32(q + 4);
            conditions->push_back(x);
        }
        for (uint32_t k = 0; k < nb; k++) {
            const size_t c = debut + k * size_t(0x30);
            CasMission m;
            m.ou = v3(c);
            if (!std::isfinite(m.ou.x + m.ou.y + m.ou.z)) return false;
            uint32_t r[6];
            for (size_t j = 0; j < 6; j++) if ((r[j] = v.u32(c + 16 + j * 4)) > n[j] || prend[j + 1] > n[j] - r[j]) return false;
            const uint32_t a = r[0], b = r[2], d = r[4], t = r[5];
            for (uint32_t j = 0; j < prend[1]; j++) m.positions.push_back(v3(positions + (a + j) * size_t(12)));
            for (uint32_t j = 0; j < prend[3]; j++) { const size_t q = reperes + (b + j) * size_t(36); m.reperes.push_back({v3(q), v3(q + 12), v3(q + 24)}); }
            for (uint32_t j = 0; j < prend[5]; j++) m.nombres.push_back(v.f32(nombres + (d + j) * size_t(4)));
            for (uint32_t j = 0; j < prend[2]; j++) { const size_t q = plans + (r[1] + j) * size_t(24); m.plans.push_back({v3(q), v3(q + 12)}); }
            for (uint32_t j = 0; j < prend[4]; j++) { const size_t q = ancrages + (r[3] + j) * size_t(48); m.ancrages.push_back({v3(q), v3(q + 12), v3(q + 24), v3(q + 36)}); }
            m.conditions = conditions;
            if (prend[6]) suites.push_back({cas.size(), t, prend[6]});
            cas.push_back(std::move(m));
        }
        p = debut + nb * size_t(0x30) + exigences * size_t(12);
        std::string nom;
        if (!chaine(nom)) return false;
        for (size_t k = premier; k < cas.size(); k++) cas[k].nom = nom;
    }
    if (n[5]) p = (p + 15) & ~size_t(15);
    std::vector<std::string> textes(n[5]);
    for (std::string& s : textes) if (!chaine(s)) return false;
    for (const Suite& s : suites) cas[s.cas].textes.assign(textes.begin() + s.debut, textes.begin() + s.debut + s.nombre);
    return true;
}

int numero_histoire(const CasMission& c) {
    if (c.conditions) for (const Condition& x : *c.conditions) if (x.partie && x.variable == 0xD6C && x.egalite()) return int(x.valeur);
    return -1;
}

}  // namespace sm2
