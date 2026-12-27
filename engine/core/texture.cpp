#include "texture.hpp"
#include <algorithm>

namespace sm2 {

namespace {

struct Entete {
    size_t debut = 0, image = 0, clut = 0;
    uint32_t total = 0, t_clut = 0, t_image = 0;
    uint16_t t_entete = 0;
    int l = 0, h = 0;
    uint8_t type_clut = 0, type = 0;
};

bool lire_entete(Vue v, Entete& e) {
    if (v.n < 64) return false;
    e.debut = v.u8(5) == 1 ? 128 : 16;
    size_t p = e.debut;
    e.total = v.u32(p); e.t_clut = v.u32(p + 4); e.t_image = v.u32(p + 8); e.t_entete = v.u16(p + 12);
    e.type_clut = v.u8(p + 18); e.type = v.u8(p + 19); e.l = v.u16(p + 20); e.h = v.u16(p + 22);
    e.image = p + e.t_entete;
    e.clut = e.image + e.t_image;
    return e.l > 0 && e.h > 0 && e.l <= 1024 && e.h <= 1024 && v.contient(e.image, size_t(e.t_image) + e.t_clut);
}

// Couleurs de la PS2 (alpha 128 = opaque) dans leur valeur d'origine.
bool couleurs(Vue v, int genre, size_t n, Octets& s) {
    s.assign(n * 4, 0);
    if (genre == 3) {
        std::memcpy(s.data(), v.d, std::min(v.n, s.size()));
    } else if (genre == 2) {
        for (size_t i = 0; i < n && i * 3 + 2 < v.n; i++) {
            std::memcpy(&s[i * 4], v.d + i * 3, 3);
            s[i * 4 + 3] = 128;
        }
    } else if (genre == 1) {
        for (size_t i = 0; i < n && i * 2 + 1 < v.n; i++) {
            uint16_t c = v.u16(i * 2);
            s[i * 4] = uint8_t((c & 31) << 3); s[i * 4 + 1] = uint8_t(((c >> 5) & 31) << 3);
            s[i * 4 + 2] = uint8_t(((c >> 10) & 31) << 3); s[i * 4 + 3] = c & 0x8000 ? 128 : 0;
        }
    } else return false;
    return true;
}

// Une palette de 256 couleurs échange les groupes 8-15 et 16-23 de chaque bloc de 32.
void ranger_palette(Octets& p) {
    for (size_t i = 0; i + 32 <= p.size() / 4; i += 32)
        for (size_t k = 0; k < 8; k++)
            for (int c = 0; c < 4; c++) std::swap(p[(i + 8 + k) * 4 + c], p[(i + 16 + k) * 4 + c]);
}

// Alpha ramené à 0..255 et indices sur l'intensité et la transparence.
void finir(Image& im) {
    uint8_t max = 0;
    for (size_t i = 0; i < im.rgba.size(); i += 4) {
        for (int c = 0; c < 3; c++) max = std::max(max, im.rgba[i + c]);
        int a = std::min(255, im.rgba[i + 3] * 2);
        im.rgba[i + 3] = uint8_t(a);
        if (a < 16) im.decoupee = true;
        else if (a < 240) im.transparente = true;
    }
    im.double_lum = max <= 128;
}

// Tout le travail sur les couleurs se fait dans la palette : l'image n'est plus qu'une recopie.
void appliquer(const uint8_t* idx, const Octets& pal, Image& im) {
    const size_t n = size_t(im.l) * im.h;
    uint32_t table[256] = {};
    std::memcpy(table, pal.data(), std::min(pal.size(), sizeof table));
    bool vu[256] = {};
    for (size_t i = 0; i < n; i++) vu[idx[i]] = true;
    uint8_t max = 0;
    for (int k = 0; k < 256; k++) {
        uint8_t* c = reinterpret_cast<uint8_t*>(&table[k]);
        const int a = std::min(255, c[3] * 2);
        c[3] = uint8_t(a);
        if (!vu[k]) continue;
        max = std::max({max, c[0], c[1], c[2]});
        if (a < 16) im.decoupee = true;
        else if (a < 240) im.transparente = true;
    }
    im.double_lum = max <= 128;
    im.rgba.resize(n * 4);
    uint8_t* s = im.rgba.data();
    for (size_t i = 0; i < n; i++) std::memcpy(s + i * 4, &table[idx[i]], 4);
}

// --- Disposition de la mémoire vidéo de la PS2 (GS) : tables du manuel ---

const uint8_t BLOC[4][8] = {{0, 1, 4, 5, 16, 17, 20, 21}, {2, 3, 6, 7, 18, 19, 22, 23},
                            {8, 9, 12, 13, 24, 25, 28, 29}, {10, 11, 14, 15, 26, 27, 30, 31}};

// Adresse en octets d'un point 32 bits ; `pages` = largeur du tampon en pages de 64 points.
size_t adresse32(int x, int y, int pages) {
    int page = x / 64 + (y / 32) * pages, xx = x % 8, yy = y % 8;
    int mot = (yy / 2) * 16 + (xx / 2) * 4 + (yy % 2) * 2 + xx % 2;
    return (size_t(page) * 2048 + BLOC[(y % 32) / 8][(x % 64) / 8] * 64 + mot) * 4;
}

// Adresse en octets d'un point 8 bits ; `pages` = largeur en pages de 128 points.
size_t adresse8(int x, int y, int pages) {
    static const uint8_t L0[16] = {0, 4, 16, 20, 32, 36, 48, 52, 2, 6, 18, 22, 34, 38, 50, 54};
    static const uint8_t L2[16] = {33, 37, 49, 53, 1, 5, 17, 21, 35, 39, 51, 55, 3, 7, 19, 23};
    int page = x / 128 + (y / 64) * pages, xx = x % 16, yy = y % 16, col = yy / 4, l = yy % 4;
    int o = (l < 2 ? L0[xx] : L2[xx]) ^ (col % 2 ? 32 : 0);
    return size_t(page) * 8192 + BLOC[(y % 64) / 16][(x % 128) / 16] * 256 + col * 64 + o + (l % 2) * 8;
}

// Les mêmes adresses, une page à la fois, calculées une fois pour toutes.
struct Tables {
    uint16_t t32[32][64], t8[64][128];
    Tables() {
        for (int y = 0; y < 32; y++) for (int x = 0; x < 64; x++) t32[y][x] = uint16_t(adresse32(x, y, 1));
        for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) t8[y][x] = uint16_t(adresse8(x, y, 1));
    }
};
const Tables TABLES;

struct Envoi { int x, y, l, h; Vue d; };

// Suite de paquets GIF : A+D (registres de transfert) puis IMAGE.
std::vector<Envoi> envois(Vue v) {
    std::vector<Envoi> r;
    int x = 0, y = 0, l = 0, h = 0;
    for (size_t p = 0; v.contient(p, 16);) {
        uint64_t bas = v.lire<uint64_t>(p), haut = v.lire<uint64_t>(p + 8);
        size_t n = bas & 0x7FFF;
        int genre = int(bas >> 58) & 3;
        if (haut == 0 && (bas >> 32) == 0) { p += 16; continue; }      // étiquette DMA
        if (genre == 0 && haut == 0xE && v.contient(p + 16, n * 16)) {
            for (size_t i = 0; i < n; i++) {
                uint64_t val = v.lire<uint64_t>(p + 16 + i * 16), reg = v.lire<uint64_t>(p + 24 + i * 16);
                if (reg == 0x52) { l = int(val & 0xFFF); h = int((val >> 32) & 0xFFF); }
                else if (reg == 0x51) { x = int((val >> 32) & 0x7FF); y = int((val >> 48) & 0x7FF); }
            }
            p += 16 + n * 16;
        } else if (genre == 2 && n && v.contient(p + 16, n * 16)) {
            r.push_back({x, y, l, h, v.sous(p + 16, n * 16)});
            p += 16 + n * 16;
        } else break;
    }
    return r;
}

// Types 6 et 7 : un dictionnaire de 256 entrées de 4 octets, puis une carte de codes d'un octet.
// Chaque code pose 4 points 8 bits. Les petites images sont stockées telles quelles.
Lecture dictionnaire(Vue v, const Entete& e, Image& im) {
    std::vector<Envoi> env = envois(v.sous(e.image, e.t_image)), pal_env = envois(v.sous(e.clut, e.t_clut));
    if (env.empty() || pal_env.empty() || pal_env[0].d.n < 1024) return Lecture::ERREUR;
    size_t nb = 1;
    while (nb < env.size() && (env[nb].x || env[nb].y)) nb++;          // la suite : niveaux réduits
    size_t octets = 0;
    int largeur = 0;
    for (size_t i = 0; i < nb; i++) { octets += env[i].d.n; largeur = std::max(largeur, env[i].x + env[i].l); }
    int pages = std::max(1, (largeur + 63) / 64);
    // Mémoire de travail gardée d'une image à l'autre, un exemplaire par fil.
    static thread_local Octets mem, dec, idx;
    int bas = 0;
    for (size_t i = 0; i < nb; i++) bas = std::max(bas, env[i].y + env[i].h);
    mem.assign(std::max(size_t(bas + 31) / 32 * size_t(pages) * 8192, size_t(e.l) * e.h + 8192), 0);
    for (size_t i = 0; i < nb; i++)
        for (int y = 0; y < env[i].h; y++)
            for (int x = 0; x < env[i].l; x++) {
                const int X = env[i].x + x, Y = env[i].y + y;
                size_t s = size_t(y * env[i].l + x) * 4, a = size_t(X / 64 + Y / 32 * pages) * 8192 + TABLES.t32[Y % 32][X % 64];
                if (s + 4 <= env[i].d.n && a + 4 <= mem.size()) std::memcpy(&mem[a], env[i].d.d + s, 4);
            }
    size_t surface = size_t(e.l) * e.h;
    if (octets < surface) {
        if (e.type != 6 && e.type != 7) return Lecture::NON_GERE;
        int cx = e.type == 6 ? 32 : 64, cy = 32;                       // surface d'un morceau, en points 32 bits
        size_t entree = e.type == 6 ? 2048 : 3072, sortie = size_t(cx) * cy * 4;
        dec.assign(std::max(surface, sortie) + 8192, 0);
        if (mem.size() < surface / sortie * entree + 1024 + 8192) mem.resize(surface / sortie * entree + 1024 + 8192);
        for (size_t c = 0; c < surface / sortie; c++) {
            uint8_t dico[256][4];
            for (int i = 0; i < 256; i++) {
                int k = (i & ~0x18) | ((i & 8) << 1) | ((i & 16) >> 1);
                std::memcpy(dico[i], &mem[c * entree + TABLES.t32[k / 16][k % 16]], 4);
            }
            for (int y = 0; y < cy; y++)
                for (int x = 0; x < cx; x++)
                    std::memcpy(&dec[c * sortie + TABLES.t32[y][x]], dico[mem[c * entree + 1024 + TABLES.t8[y][x]]], 4);
        }
        mem.swap(dec);
    }
    idx.resize(surface);
    Octets pal(pal_env[0].d.d, pal_env[0].d.d + 1024);
    int p8 = std::max(1, e.l / 128);
    for (int y = 0; y < e.h; y++) {
        uint8_t* s = &idx[size_t(y) * size_t(e.l)];
        const uint16_t* t = TABLES.t8[y % 64];
        for (int x = 0; x < e.l; x++) {
            const size_t a = size_t(x / 128 + y / 64 * p8) * 8192 + t[x % 128];
            s[x] = a < mem.size() ? mem[a] : 0;
        }
    }
    ranger_palette(pal);
    appliquer(idx.data(), pal, im);
    return Lecture::OK;
}

Lecture decoder(Vue v, const Entete& e, Vue clut, Image& im) {
    im = Image();
    im.l = e.l; im.h = e.h;
    size_t n = size_t(e.l) * e.h;
    int type = e.type >= 10 && e.type <= 12 ? 5 : e.type;
    if (type >= 6 && type <= 9) return dictionnaire(v, e, im);
    Vue img = v.sous(e.image, e.t_image);
    if (type >= 1 && type <= 3) {
        if (!couleurs(img, type, n, im.rgba)) return Lecture::ERREUR;
        finir(im);
        return Lecture::OK;
    }
    if (type != 4 && type != 5) return Lecture::NON_GERE;
    static thread_local Octets idx;
    Octets pal;
    if (!couleurs(clut, e.type_clut & 0x3F, type == 4 ? 16 : 256, pal)) return Lecture::ERREUR;
    if (type == 5 && !(e.type_clut & 0x80)) ranger_palette(pal);
    if (type == 5 && img.n >= n) { appliquer(img.d, pal, im); return Lecture::OK; }        // un octet par point, dans l'ordre : lu sur place
    idx.resize(n);
    for (size_t i = 0; i < n; i++) idx[i] = type == 5 ? img.u8(i) : (img.u8(i / 2) >> (i % 2 ? 4 : 0)) & 15;
    appliquer(idx.data(), pal, im);
    return Lecture::OK;
}

}  // namespace

Lecture lire_texture(Vue v, Image& im) {
    Entete e;
    if (!lire_entete(v, e)) return Lecture::ERREUR;
    return decoder(v, e, v.sous(e.clut, e.t_clut), im);
}

Lecture lire_texture_multi(Vue v, std::vector<std::pair<std::string, Image>>& images) {
    Entete e;
    if (!lire_entete(v, e)) return Lecture::ERREUR;
    size_t marque = 0;
    for (size_t p = e.debut; p + 5 < e.image; p++)
        if (!std::memcmp(v.d + p, "TM2MP", 5)) { marque = p; break; }
    if (!marque) return Lecture::ERREUR;
    size_t nb = v.u16(marque - 2), noms = (marque + 6 + 15) & ~size_t(15);
    for (size_t i = 0; i < nb; i++) {
        size_t c = i ? e.debut + e.total + (i - 1) * e.t_clut : e.clut;
        Image im;
        if (!v.contient(c, e.t_clut)) return Lecture::ERREUR;
        Lecture l = decoder(v, e, v.sous(c, e.t_clut), im);
        if (l != Lecture::OK) return l;
        images.push_back({majuscules(v.texte(noms + i * 32 + 4, 28)), std::move(im)});
    }
    return Lecture::OK;
}

}  // namespace sm2
