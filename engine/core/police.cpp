#include "police.hpp"
#include <cstdio>

namespace sm2 {

bool Police::lire(Vue f) {
    *this = Police();
    if (!f.d || f.n > 65536) return false;
    Police p;
    int voulu = -1;
    for (size_t i = 0; i < f.n;) {
        size_t j = i;
        while (j < f.n && f.d[j] != '\n') j++;
        if (j == f.n || j - i > 200) return false;       // toute ligne se termine : sinon le fichier est coupé
        const std::string ligne(reinterpret_cast<const char*>(f.d + i), j - i);
        i = j + 1;
        const char* s = ligne.c_str();
        if (ligne.empty() || ligne[0] == ';' || ligne[0] == '\r' || ligne.compare(0, 7, "version") == 0) continue;
        int a, b;
        if (std::sscanf(s, "cellheight %d ascent %d", &a, &b) == 2) { p.hauteur = a; p.montee = b; continue; }
        if (std::sscanf(s, "firstglyph %d numglyphs %d", &a, &b) == 2) {
            if (a < 0 || a > 255 || b < 1 || b > 512 || voulu >= 0) return false;
            p.premier = a; voulu = b;
            continue;
        }
        int code;
        Glyphe g;
        if (std::sscanf(s, "%d x %d y %d w %d gx %d gy %d gw %d gh %d", &code, &g.x, &g.y, &g.avance, &g.gx, &g.gy, &g.l, &g.h) != 8) return false;
        if (voulu < 0 || code != p.premier + int(p.glyphes.size()) || int(p.glyphes.size()) >= voulu) return false;
        for (int v : {g.x, g.y, g.avance, g.l, g.h}) if (v < 0 || v > 1024) return false;
        for (int v : {g.gx, g.gy}) if (v < -256 || v > 256) return false;
        p.glyphes.push_back(g);
    }
    if (voulu < 0 || int(p.glyphes.size()) != voulu || p.hauteur < 1 || p.hauteur > 256) return false;
    *this = std::move(p);
    return true;
}

uint32_t caractere(const std::string& s, size_t& i) {
    const uint8_t a = uint8_t(s[i++]);
    const int suite = a >= 0xC2 && a <= 0xDF ? 1 : a >= 0xE0 && a <= 0xEF ? 2 : a >= 0xF0 && a <= 0xF4 ? 3 : 0;
    if (!suite || i + size_t(suite) > s.size()) return a;
    uint32_t c = a & (0x3Fu >> suite);
    for (int k = 0; k < suite; k++) {
        const uint8_t b = uint8_t(s[i + size_t(k)]);
        if ((b & 0xC0) != 0x80) return a;
        c = c << 6 | (b & 0x3F);
    }
    i += size_t(suite);
    return c;
}

uint32_t majuscule_latine(uint32_t c) {
    if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7)) return c - 32;
    return c;
}

uint32_t sans_accent(uint32_t c) {
    // De 0xC0 à 0xDF ; un espace : pas de lettre de base.
    static const char BASE[] = "AAAAAA CEEEEIIII NOOOOO OUUUUY  ";
    return c >= 0xC0 && c <= 0xDF && BASE[c - 0xC0] != ' ' ? uint32_t(BASE[c - 0xC0]) : c;
}

}  // namespace sm2
