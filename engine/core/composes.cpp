#include "composes.hpp"
#include <algorithm>

namespace sm2 {

namespace {

// Une vraie pose : axes de longueur 1, dernière colonne 0 0 0 1.
bool lire_pose(Vue v, size_t p, M4& m) {
    if (!v.contient(p, 64)) return false;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) {
            m.m[i][k] = v.f32(p + size_t(i * 4 + k) * 4);
            if (!std::isfinite(m.m[i][k]) || std::fabs(m.m[i][k]) > 20000) return false;
        }
    for (int i = 0; i < 3; i++) {
        V3 l{m.m[i][0], m.m[i][1], m.m[i][2]};
        if (std::fabs(scal(l, l) - 1) > 0.05f || std::fabs(m.m[i][3]) > 0.01f) return false;
    }
    return std::fabs(m.m[3][3] - 1) < 0.01f;
}

}  // namespace

M4 composer(const M4& a, const M4& b) {
    M4 r;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < 4; k++) {
            r.m[i][k] = 0;
            for (int j = 0; j < 4; j++) r.m[i][k] += a.m[i][j] * b.m[j][k];
        }
    return r;
}

std::vector<Etiquette> lire_etiquettes(Vue v, bool os) {
    std::vector<Etiquette> r;
    for (size_t p = 0; v.contient(p, 0x40); p += 4) {
        if (v.u32(p) != 0x7ACE5BAD) continue;
        std::string n = v.texte(p + 0x10, 32);
        bool valable = n.size() >= (os ? 1u : 3u);
        for (char c : n) valable = valable && ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || (os && c == ' '));
        if (valable) r.push_back({p, n, v.u32(p + 4), v.u32(p + 8)});
    }
    return r;
}

// Disposition, pour N parties :
//   +0xD4   N (sur 16 bits, marque 0x0100 au-dessus)
//   +0x130  N + 1 poses calculées par le jeu au chargement (identités), puis N poses locales, puis N numéros
//   les N parties, chacune avec son étiquette
//   la pose de l'objet dans la ville, à la première adresse multiple de 16 après la dernière partie
//   objet original seulement : un bloc par partie, avec sa sorte (3 modèle, 0 déclencheur, 0x12 repère, 0x14 et 0x15
//   points d'accroche, 0x17 particules), ses drapeaux et son genre répétés, puis les noms du modèle
bool lire_compose(Vue v, const std::vector<Etiquette>& e, size_t i, const Compose* original, Compose& c) {
    if (i >= e.size() || e[i].partie()) return false;
    const size_t p = e[i].p, n = v.u16(p + 0xD4);
    if (!n || v.u16(p + 0xD6) != 0x0100 || n >= e.size() - i) return false;
    for (size_t k = 1; k <= n; k++) if (!e[i + k].partie()) return false;
    const size_t fin = i + n + 1 < e.size() ? e[i + n + 1].p : v.n, locales = p + 0x130 + (n + 1) * 64;
    if (locales + n * 64 > e[i + 1].p) return false;
    c = Compose();
    c.nom = e[i].nom;
    c.visible = e[i].visible();
    // Une partie finit après 0x60 octets (déclencheur) ou plus, parfois suivie d'une marque de fin.
    size_t s = (e[i + n].p + 0x60 + 15) & ~size_t(15);
    const size_t limite = std::min(fin, e[i + n].p + 0x200);
    while (s < limite && !lire_pose(v, s, c.pose)) s += 16;
    if (s >= limite) return false;
    s += 64;
    // Les réglages de cet exemplaire suivent la marque 01 CD CD CD.
    size_t reglages = 0;
    for (size_t r = s; r < s + 0x60 && v.contient(r, 0x24); r += 4) if (v.u32(r) == 0xCDCDCD01) { reglages = r + 4; break; }
    for (size_t k = 0; k < 8 && reglages; k++) { const float x = v.f32(reglages + k * 4); c.nombres[k] = std::isfinite(x) && std::fabs(x) < 1e5f ? x : 0; }
    // Les blocs des parties suivent dans le même ordre.
    std::vector<size_t> blocs;
    for (; s + 8 <= fin && blocs.size() < n; s += 4) {
        const Etiquette& q = e[i + 1 + blocs.size()];
        if (v.u32(s) == q.drapeaux && v.u32(s + 4) == (q.genre & 0x7FFFFFFF)) blocs.push_back(s);
    }
    const bool complet = blocs.size() == n;
    if (!complet && (!original || original->parties.size() != n)) return false;
    if (!complet) c.classe = original->classe;
    else for (size_t k = blocs.back() + 8; k + 40 <= fin; k += 4) if (v.u32(k) == e[i].drapeaux && (v.u32(k + 4) & 0xFFFFFF) == (e[i].genre & 0xFFFFFF)) { c.classe = majuscules(v.texte(k + 8, 32)); break; }
    for (size_t k = 0; k < n; k++) {
        const Etiquette& q = e[i + k + 1];
        Partie x;
        x.nom = q.nom;
        x.visible = q.visible();
        M4 locale;
        if (!lire_pose(v, locales + k * 64, locale)) return false;
        x.pose = composer(locale, c.pose);
        x.locale = locale;
        if (!complet) {
            if (original->parties[k].nom != q.nom) return false;
            x.modele = original->parties[k].modele;
            x.sorte = original->parties[k].sorte; x.zone = original->parties[k].zone;
        } else if (v.u32(blocs[k] - 4) == 3) {
            // Sorte 3 : un modèle. Le nom affiché est en minuscules, après son empreinte de quatre octets ;
            // celui de la collision d'origine, en capitales, peut le précéder.
            const size_t b = (blocs[k] + 0x28 + 7) & ~size_t(7);
            x.modele = majuscules(v.texte(b + (v.u32(b + 0x3C) == 0x12000000 ? 0x44 : 0x24), 28));
            // Dans un modèle d'objet (jeton, marqueur), le nom suit de plus près.
            if (x.modele.size() < 5) x.modele = majuscules(v.texte(b + 4, 28));
            for (char o : x.modele) if (!((o >= 'A' && o <= 'Z') || (o >= '0' && o <= '9') || o == '_')) { x.modele.clear(); break; }
        }
        if (complet) {
            x.sorte = int(v.u32(blocs[k] - 4));
            const size_t b = blocs[k] + 8;
            if (x.sorte == 0 && v.contient(b, 120)) {          // six plans, puis les deux coins
                const V3 bas{v.f32(b + 96), v.f32(b + 100), v.f32(b + 104)}, haut{v.f32(b + 108), v.f32(b + 112), v.f32(b + 116)};
                if (bas.x < haut.x && bas.y < haut.y && bas.z < haut.z && haut.x - bas.x < 1000) { x.zone.min = bas; x.zone.max = haut; }
            }
        }
        if (v.texte(q.p + 0x90, 3) == "PS_") { x.modele = v.texte(q.p + 0x90, 28); x.sorte = 0x17; }       // un effet : son nom suit l'étiquette
        if (x.modele.size() < 5) x.modele.clear();
        if (e[i + 1 + k].drapeaux & 0x4000) for (int q = int(k) - 1; q >= 0; q--) if (!(e[i + 1 + size_t(q)].drapeaux & 0x4000)) { x.porteur = q; break; }
        c.parties.push_back(x);
    }
    return true;
}

}  // namespace sm2
