#include "panneaux.hpp"
#include <algorithm>

namespace sm2 {

namespace {
// Un élément : matrice 4x4, puis ses champs ; ses morceaux de 0xA8 octets ; un mot ; la longueur du nom ; le nom.
constexpr size_t MORCEAUX = 0x80, MORCEAU = 0xA8, ECRAN = 0x40, SOMMET = 20, FOND = 0x90;

size_t aligner(size_t n) { return (n + 15) & ~size_t(15); }
uint8_t double_(uint32_t c) { return uint8_t(std::min<uint32_t>(255, c * 2)); }

bool nom_ici(Vue v, size_t q, std::string& nom, size_t& fin) {
    const uint32_t l = v.u32(q);
    if (!l || l > 64 || !v.contient(q, 4 + size_t(l))) return false;
    nom = v.texte(q + 4, l);
    fin = q + 4 + l;
    return !nom.empty();
}
}  // namespace

bool Panneaux::lire(Vue v) {
    elements.clear(); textes.clear();
    const uint32_t n = v.u32(0x1C) & 0xFFFFFF, m = v.u32(0x24) & 0xFFFFFF;
    if (v.n < 0x40 || v.u32(0x1C) >> 24 != 1 || n > 4096 || m > 4096) return false;
    size_t p = aligner(0x28 + size_t(n) * 4), fin = p;
    for (uint32_t k = 0; k < n; k++) {
        Panneau e;
        const uint32_t morceaux = v.u32(p + 0x60) & 0xFFFFFF;
        if (!v.contient(p, MORCEAUX) || morceaux > 256 || !v.contient(p + MORCEAUX, size_t(morceaux) * MORCEAU)) return false;
        e.visible = v.u32(p + 0x44) != 0;
        for (uint32_t j = 0; j < morceaux; j++) {
            const size_t q = p + MORCEAUX + j * MORCEAU;
            Piece piece;
            piece.fond = v.f32(q + FOND);
            piece.texturee = v.u32(q + FOND + 4) & 2;
            for (int i = 0; i < 4; i++) {
                const size_t s = q + ECRAN + size_t(i) * SOMMET;
                Piece::Point& t = piece.p[i];
                t.x = v.f32(s); t.y = v.f32(s + 4); t.u = v.f32(s + 8); t.v = v.f32(s + 12);
                if (!(std::fabs(t.x) < 1e5f && std::fabs(t.y) < 1e5f && std::fabs(t.u) < 1e3f && std::fabs(t.v) < 1e3f)) return false;
                // Sur la PS2, un aplat garde sa couleur telle quelle, une image est multipliée (128 = 1) ; l'alpha va jusqu'à 128.
                for (int c = 0; c < 3; c++) t.c[c] = piece.texturee ? double_(v.u8(s + 16 + size_t(c))) : v.u8(s + 16 + size_t(c));
                t.c[3] = double_(v.u8(s + 19));
            }
            e.pieces.push_back(piece);
        }
        const size_t q = p + MORCEAUX + size_t(morceaux) * MORCEAU;
        if (v.u8(q) == 1) {                    // une jauge ronde : treize mots de plus
            const float* const ou[] = {&e.rond.x, &e.rond.y, &e.rond.u, &e.rond.v, &e.rond.debut, &e.rond.fin, &e.rond.rx, &e.rond.ry, &e.rond.ru, &e.rond.rv};
            for (size_t i = 0; i < 10; i++) { const float x = v.f32(q + 4 + 4 * i); if (!(std::fabs(x) < 1e4f)) return false; *const_cast<float*>(ou[i]) = x; }
            e.rond.oui = true;
        }
        if (!nom_ici(v, q + (e.rond.oui ? 0x38 : 4), e.nom, fin)) return false;
        elements.push_back(std::move(e));
        p = aligner(fin);
    }
    p = aligner(((fin + 3) & ~size_t(3)) + size_t(m) * 4);
    for (uint32_t k = 0; k < m; k++) {
        PlaceTexte t;
        if (!v.contient(p, 0xC0)) return false;
        t.x = v.f32(p + 0x70); t.y = v.f32(p + 0x74); t.echelle = v.f32(p + 0x78);
        const uint32_t c = v.u32(p + 0x88);
        t.c[0] = uint8_t(c >> 16); t.c[1] = uint8_t(c >> 8); t.c[2] = uint8_t(c); t.c[3] = uint8_t(c >> 24);
        t.fond = float(v.u32(p + 0x94));
        // Un texte sur plusieurs lignes a 0x40 octets de réglages en plus.
        const size_t plus = v.u32(p + 0xB0) == 0xFFFFFFFF ? 0x40 : 0;
        if (!(std::fabs(t.x) < 1e5f && std::fabs(t.y) < 1e5f && std::fabs(t.echelle) < 100) || !nom_ici(v, p + 0xB8 + plus, t.nom, fin)) return false;
        textes.push_back(std::move(t));
        p = aligner(fin);
    }
    return !elements.empty();
}

const Panneau* Panneaux::trouver(const std::string& nom) const {
    for (const Panneau& e : elements) if (e.nom == nom) return &e;
    return nullptr;
}

const PlaceTexte* Panneaux::place(const std::string& nom) const {
    for (const PlaceTexte& t : textes) if (t.nom == nom) return &t;
    return nullptr;
}

}  // namespace sm2
