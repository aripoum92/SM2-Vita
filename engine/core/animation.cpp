#include "animation.hpp"
#include <algorithm>

namespace sm2 {

// ------------------------------------------------------------------ rotations

Quat produit(Quat a, Quat b) {
    return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
            a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w, a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

Quat melange(Quat a, Quat b, float k) {
    float s = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w < 0 ? -k : k, j = 1 - k;
    Quat q{a.x * j + b.x * s, a.y * j + b.y * s, a.z * j + b.z * s, a.w * j + b.w * s};
    float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l < 1e-6f) return a;
    l = 1 / l;
    return {q.x * l, q.y * l, q.z * l, q.w * l};
}

// Convention du jeu : avec des vecteurs lignes, la rotation est l'inverse de l'usage courant.
M4 matrice(Quat q, V3 t) {
    M4 r;
    float x = q.x, y = q.y, z = q.z, w = q.w;
    r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - z * w); r.m[0][2] = 2 * (x * z + y * w);
    r.m[1][0] = 2 * (x * y + z * w); r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - x * w);
    r.m[2][0] = 2 * (x * z - y * w); r.m[2][1] = 2 * (y * z + x * w); r.m[2][2] = 1 - 2 * (x * x + y * y);
    r.m[3][0] = t.x; r.m[3][1] = t.y; r.m[3][2] = t.z;
    return r;
}

M4 operator*(const M4& a, const M4& b) {
    M4 r;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[i][k] * b.m[k][j];
            r.m[i][j] = s;
        }
    return r;
}

M4 inverse_rigide(const M4& a) {
    M4 r;
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) r.m[i][j] = a.m[j][i];
    V3 t = r.direction({a.m[3][0], a.m[3][1], a.m[3][2]});
    r.m[3][0] = -t.x; r.m[3][1] = -t.y; r.m[3][2] = -t.z;
    return r;
}

static V3 ligne(const M4& a, int i) { return {a.m[i][0], a.m[i][1], a.m[i][2]}; }

// ------------------------------------------------------------------ flux de bits

namespace {

struct Bits {   // bit de poids faible d'abord
    Vue v;
    size_t p = 0;
    uint32_t voir(int n) const {
        uint64_t r = 0;
        size_t o = p >> 3;
        for (int i = 0; i < 5; i++) r |= uint64_t(v.u8(o + size_t(i))) << (8 * i);
        r >>= p & 7;
        return uint32_t(n >= 32 ? r : r & ((uint64_t(1) << n) - 1));
    }
    uint32_t prendre(int n) { uint32_t r = voir(n); p += size_t(n); return r; }
};

// Les écarts sont rangés selon 46 codes de longueur variable. Un code rend une valeur, ou une
// série de zéros (zeros > 0, valeur nulle).
struct Residus {
    Bits& b;
    int code, zeros = 0;
    Residus(Bits& bits, int methode) : b(bits), code(choisir(methode)) {}

    static int choisir(int m) {
        if (m < 30) return m;
        if (m >= 32 && m <= 46) return m - 32;
        if (m >= 47 && m <= 61) return m - 16;
        return 0;
    }
    int suivant() {
        if (zeros > 0) { zeros--; return 0; }
        return lire();
    }

private:
    int fin(int longueur, int valeur) { b.p += size_t(longueur); return valeur; }
    int serie(int longueur, int n) { b.p += size_t(longueur); zeros = n - 1; return 0; }
    static int h(uint32_t u) { u &= 7; return u & 4 ? int(u) : int(u) - 7; }       // ±4 à ±7
    static int d(uint32_t u) { u &= 3; return u & 2 ? int(u) : int(u) - 3; }       // ±2, ±3
    int brut(int bits, int n, int milieu) {   // 0 : série de zéros ; sinon valeur décalée
        uint32_t u = b.voir(bits);
        return u == 0 ? serie(bits, n) : fin(bits, int(u) - milieu);
    }
    int zero_un(uint32_t v) {   // début commun aux codes 17, 21, 33 et 36 ; à appeler si les bits 0-1 != 3
        if (!(v & 1)) return v & 2 ? fin(2, 0) : serie(2, 8);
        return fin(3, v & 4 ? 1 : -1);
    }
    int lire() {
        const uint32_t v = b.voir(12);
        switch (code) {
        case 1: return v & 1 ? fin(2, int(v & 3) - 2) : fin(1, 0);
        case 2: case 4:
            if (!(v & 1)) return serie(1, code == 2 ? 7 : 4);
            if (!(v & 2)) return serie(2, 2);
            return v & 4 ? fin(4, int(v >> 2 & 3) - 2) : fin(3, 0);
        case 3:
            if (!(v & 1)) return serie(1, 3);
            return v & 2 ? fin(3, int(v >> 1 & 3) - 2) : fin(2, 0);
        case 5: return v & 3 ? fin(2, int(v & 3) - 2) : serie(2, 6);
        case 6: return v & 1 ? fin(3, int(v >> 1 & 3) - 2 + int(v >> 2 & 1)) : fin(1, 0);
        case 7: return v & 3 ? fin(2, int(v & 3) - 2) : fin(3, int(v & 7) - 2);
        case 8:
            if (!(v & 1)) return serie(1, 4);
            if (!(v & 2)) return serie(2, 2);
            return v & 4 ? fin(5, int(v >> 3 & 3) - 2 + int(v >> 4 & 1)) : fin(3, 0);
        case 9: return v & 3 ? fin(2, int(v & 3) - 2) : fin(4, d(v >> 2));
        case 10: return v & 7 ? fin(3, int(v & 7) - 4) : serie(3, 3);
        case 11: {
            if (v & 3) return fin(2, int(v & 3) - 2);
            int u = v >> 2 & 7;
            return fin(5, u & 4 ? u - 2 : u - 5);
        }
        case 12: return brut(4, 4, 8);
        case 13: {
            int c = v & 7;
            if (c == 2) return fin(4, v & 8 ? 3 : -3);
            if (c < 2) { int w = int(v >> 3 & 3) + 4; return fin(5, v & 1 ? -w : w); }
            return fin(3, c - 5);
        }
        case 14:
            if (v & 3) return fin(2, int(v & 3) - 2);
            return v & 4 ? fin(6, h(v >> 3)) : fin(5, d(v >> 3));
        case 15:
            if (v & 1) return fin(5, h(v >> 2) * (1 << (v >> 1 & 1)));
            return v & 15 ? fin(4, int(v >> 1 & 7) - 4) : serie(4, 4);
        case 16:
            if (v & 3) return fin(2, int(v & 3) - 2);
            return v & 4 ? fin(7, h(v >> 4) * (1 << (v >> 3 & 1))) : fin(5, d(v >> 3));
        case 17:
            if ((v & 3) != 3) return zero_un(v);
            return v & 4 ? fin(7, h(v >> 4) * (1 << (v >> 3 & 1))) : fin(5, d(v >> 3));
        case 18: {
            if (!(v & 31)) return serie(5, 5);
            int u = v >> 2 & 7;
            return fin(5, v & 3 ? h(uint32_t(u)) * (1 << ((v & 3) - 1)) : u - 4);
        }
        case 19: case 22:
            if (!(v & 1)) return v & 15 ? fin(4, int(v >> 1 & 7) - 4) : serie(4, 4);
            if (code == 22) return fin(6, h(v >> 3) * (1 << (v >> 1 & 3)));
            return v & 2 ? fin(6, h(v >> 3) * (1 << ((v >> 2 & 1) + 1))) : fin(5, h(v >> 2));
        case 20:
            switch (v & 7) {
            case 0: return fin(4, v & 8 ? 3 : -3);
            case 1: return fin(6, h(v >> 3));
            case 2: return fin(7, h(v >> 4) * (1 << ((v >> 3 & 1) + 1)));
            default: return fin(3, int(v & 7) - 5);
            }
        case 21:
            if ((v & 3) != 3) return zero_un(v);
            return v & 12 ? fin(7, h(v >> 4) * (1 << ((v >> 2 & 3) - 1))) : fin(6, d(v >> 4));
        case 23: case 24: case 26:
            if (!(v & 1)) return v & 31 ? fin(5, int(v >> 1 & 15) - 8) : serie(5, 5);
            if (code == 24) return fin(6, h(v >> 3) * (1 << ((v >> 1 & 3) + 1)));
            if (code == 26) return fin(7, h(v >> 4) * (1 << ((v >> 1 & 7) + 1)));
            return v & 2 ? fin(6, h(v >> 3) * (1 << ((v >> 2 & 1) + 2))) : fin(5, h(v >> 2) * 2);
        case 25: case 27: case 28: {
            int c = v & 7;
            if (c < 2) {
                if (!(v & 31)) return serie(5, 5);
                int w = v >> 3 & 3;
                return fin(5, v & 1 ? w : -w);
            }
            if (code == 27 && c == 7) return fin(9, h(v >> 6) * (1 << ((v >> 3 & 7) + 5)));
            if (code == 28 && c == 7) return fin(10, h(v >> 7) * (1 << ((v >> 3 & 15) + 5)));
            return fin(6, h(v >> 3) * (1 << (c - 2)));
        }
        case 29: {
            int c = v & 31;
            if (c == 2) return fin(5, 0);
            if (c < 2) { int w = int(v >> 5 & 3) + 1; return fin(7, v & 1 ? w : -w); }
            return fin(8, h(v >> 5) * (1 << (c - 3)));
        }
        case 31: return brut(5, 5, 16);
        case 32:
            if (!(v & 1)) return serie(1, 4);
            return v & 2 ? fin(7, int(v >> 6 & 1) + int(v >> 2 & 31) - 16) : fin(2, 0);
        case 33: case 34: {
            if (code == 34 && (v & 3)) return fin(2, int(v & 3) - 2);
            if (code == 33 && (v & 3) != 3) return zero_un(v);
            int u = v >> 2 & 31;
            return fin(7, u & 16 ? u - 14 : u - 17);
        }
        case 35: return brut(6, 6, 32);
        case 36: {
            if ((v & 3) != 3) return zero_un(v);
            int u = v >> 2 & 63;
            return fin(8, u & 32 ? u - 30 : u - 33);
        }
        case 37: {
            if ((v & 7) >= 3) return fin(3, int(v & 7) - 5);
            if (v & 2) return fin(4, v & 8 ? 3 : -3);
            int w = int(v >> 3 & 31) + 4;
            return fin(8, v & 1 ? w : -w);
        }
        case 38: return brut(7, 7, 64);
        case 39: return brut(8, 8, 128);
        case 40: return brut(9, 8, 256);
        case 41: return brut(10, 8, 512);
        case 42: return brut(11, 8, 1024);
        case 43: return brut(16, 8, 32768);
        case 44: return brut(24, 8, 0x800000);
        case 45: {
            uint32_t u = b.voir(32);
            return u == 0x80000000u ? serie(32, 8) : fin(32, int(u));
        }
        default: return 0;   // codes 0 et 30 : que des zéros, sans aucun bit
        }
    }
};

int zigzag(Bits& b) {
    static const int TAILLES[4] = {3, 5, 8, 21};
    int n = TAILLES[b.prendre(2)];
    uint32_t a = b.prendre(n);
    return a & 1 ? -int(a >> 1) : int(a >> 1);
}

int large(Bits& b) { return b.prendre(1) ? int(b.prendre(32)) : int(b.prendre(16)) - 32768; }

// Petite valeur codée sur 5 bits, ou sur plus avec un décalage ; les deux familles ne diffèrent que
// par la largeur de ces champs (réels : 4 et 17 ; rotations : 3 et 9).
int vitesse(Bits& b, int largeur, int base) {
    uint32_t a = b.voir(12);
    auto h = [](uint32_t m) { m &= 7; return m & 4 ? int(m) : int(m) - 7; };
    if (!(a & 31)) { b.p += 12; return int(uint32_t(h(a >> 9)) << ((int(a >> 5 & 15) + base) & 31)); }   // 32 décale de 0, comme la console
    if (a & 1) {
        b.p += size_t(largeur) + 4;
        return int(uint32_t(h(a >> (1 + largeur))) << (int(a >> 1 & ((1u << largeur) - 1)) + 1));
    }
    b.p += 5;
    return int(a >> 1 & 15) - 8;
}

// Une suite de réels : première valeur, premier écart, puis écarts d'écarts.
size_t lire_reels(Vue v, float echelle, int n, float* s, int pas) {
    Bits b{v, 0};
    int methode = int(b.prendre(5)) + (echelle < 0 ? 32 : 0);
    float k = echelle;
    uint32_t x = uint32_t(large(b));
    uint32_t dx = uint32_t(echelle < 0 ? large(b) : vitesse(b, 4, 17));
    Residus r(b, methode);
    for (int i = 0; i < n; i++) {
        s[size_t(i) * size_t(pas)] = float(int(x)) * k;
        if (i >= 1 && i + 1 < n) dx += uint32_t(r.suivant());
        x += dx;
    }
    return b.p;
}

// Une suite de rotations : première valeur, vitesse, puis variations de vitesse, composante par composante.
size_t lire_rotations(Vue v, float echelle, int n, float* s, int pas) {
    Bits b{v, 0};
    const float k = std::fabs(echelle);
    float q0[3];
    std::vector<int> vit(size_t(std::max(n, 2)) * 3);
    size_t fin = 0;
    for (int c = 0; c < 3; c++) {
        size_t longueur = 0;
        if (c < 2 && b.prendre(1)) longueur = b.prendre(11) + 256;
        int methode = int(b.prendre(5)) + (echelle < 0 ? 32 : 0);
        q0[c] = float(zigzag(b)) * 0.25f * k;
        uint32_t a = uint32_t(echelle < 0 ? zigzag(b) : vitesse(b, 3, 9));
        size_t debut = b.p;
        Residus r(b, methode);
        vit[size_t(c)] = int(a);
        for (int i = 2; i < n; i++) {
            a += uint32_t(r.suivant());
            vit[size_t(i - 1) * 3 + size_t(c)] = int(a);
        }
        fin = std::max(fin, b.p);
        if (longueur) b.p = debut + longueur;
        fin = std::max(fin, b.p);
    }
    Quat q{q0[0], q0[1], q0[2], 0};
    q.w = std::sqrt(std::max(0.f, 1 - q.x * q.x - q.y * q.y - q.z * q.z));
    for (int i = 0; i < n; i++) {
        if (i) {
            const int* a = &vit[size_t(i - 1) * 3];
            Quat d{float(a[0]) * k, float(a[1]) * k, float(a[2]) * k, 0};
            d.w = std::sqrt(std::max(0.f, 1 - d.x * d.x - d.y * d.y - d.z * d.z));
            q = produit(d, q);
        }
        float* o = s + size_t(i) * size_t(pas);
        o[0] = q.x; o[1] = q.y; o[2] = q.z; o[3] = q.w;
    }
    return fin;
}

size_t aligner(size_t x, size_t n) { return n > 1 ? (x + n - 1) / n * n : x; }

}  // namespace

// ------------------------------------------------------------------ squelette

int Squelette::trouver(const std::string& n) const {
    for (size_t i = 0; i < os.size(); i++) if (os[i].nom == n) return int(i);
    return -1;
}

bool Squelette::lire(Vue f) {
    nom = f.texte(0xC, 32);
    if (f.n < 0xE0 || nom.empty()) return false;
    const uint32_t n_os = f.u32(0x74), n_dec = f.u32(0x7C), n_can = f.u32(0x80), n_grp = f.u32(0x88);
    const uint32_t t_trame = f.u32(0x90), n_fixe = f.u32(0xA4);
    if (n_os > 512 || n_dec > 1024 || n_can > n_dec || n_grp > 64 || n_fixe > 64 || t_trame > 0x4000) return false;
    size_t o_os = aligner(aligner(0xE0 + f.u32(0x64) + f.u32(0x6C), 8), 8);
    size_t o_dec = aligner(o_os + n_os * 0x30, 8), o_grp = aligner(o_dec + n_dec * 0x28, 8);
    size_t o_trame = aligner(o_grp + n_grp * 0x30, f.u32(0x94)), o_a = aligner(o_trame + t_trame, 4);
    size_t o_fixe = aligner(o_a + f.u32(0x9C), 8), o_tr = aligner(o_fixe + n_fixe * 0x30, f.u32(0xB0));
    size_t o_b = aligner(o_tr + f.u32(0xAC), 4), o_cst = aligner(o_b + f.u32(0xB8), f.u32(0xC4));
    if (o_cst + f.u32(0xC0) > f.n) return false;

    canaux = int(n_can);
    os.assign(n_os, {});
    for (uint32_t i = 0; i < n_os; i++) {
        size_t o = o_os + i * 0x30;
        os[i].nom = f.texte(o + 4, 28);
        os[i].genre = int(f.u32(o + 0x20));
        uint32_t dt = f.u32(o + 0x24);
        os[i].parent = f.lire<int32_t>(o + 0x2C);
        if (os[i].parent >= int(n_os) || os[i].parent == int(i)) os[i].parent = -1;
        if (os[i].genre) os[i].decalage = f.lire<V3>(o_tr + dt);
    }
    os_du_canal.clear();
    for (uint32_t i = 0; i < n_dec; i++) os_du_canal.push_back(int(f.u32(o_dec + i * 0x28 + 0x20)));
    repos.assign(t_trame / 4, 0);
    for (size_t i = 0; i < repos.size(); i++) repos[i] = f.f32(o_trame + 4 * i);
    constantes.clear();
    for (size_t i = 0; i < f.u32(0xC0) / 4; i++) constantes.push_back(f.f32(o_cst + 4 * i));

    groupes.clear(); membres.clear();
    rotation.assign(n_os, -1);
    trajectoire = -1; bassin = 0;
    for (uint32_t i = 0; i < n_grp; i++) {
        size_t o = o_grp + i * 0x30;
        std::string c = f.texte(o + 4, 28);
        Groupe g{INCONNU, int(f.u32(o + 0x24)), int(f.u32(o + 0x28)), int(f.u32(o + 0x2C) / 4)};
        int taille = 0;
        auto a = [&](const char* s) { return c.find(s) != std::string::npos; };
        if (a("trajectory")) g.codec = TRAJECTOIRE, taille = 8;
        else if (a("positionorientat")) g.codec = POSITION_ORIENTATION, taille = 8;
        else if (a("ikspin")) g.codec = MEMBRE, taille = 20;
        else if (a("packed16entropyquat")) g.codec = QUATERNION, taille = 4;
        else if (a("float1")) g.codec = REEL1, taille = 1;
        else if (a("float3")) g.codec = REEL3, taille = 3;
        else if (a("spidey_signal")) g.codec = SIGNAL;
        else if (a("signalcounter")) g.codec = COMPTEUR;
        if (g.premier < 0 || g.nombre < 0 || g.premier + g.nombre > canaux || g.decalage + g.nombre * taille > int(repos.size())) return false;
        for (int k = 0; k < g.nombre; k++) {
            int b = os_du_canal[size_t(g.premier + k)], d = g.decalage + k * taille;
            if (b < 0 || b >= int(n_os)) continue;
            if (g.codec == QUATERNION) rotation[size_t(b)] = d;
            if (g.codec == POSITION_ORIENTATION) { rotation[size_t(b)] = d; if (b == 0) bassin = d; }
            if (g.codec == TRAJECTOIRE) trajectoire = d;
            if (g.codec == MEMBRE) {
                Membre m{-1, os[size_t(b)].parent, b, d};
                if (m.bas >= 0) m.haut = os[size_t(m.bas)].parent;
                if (m.haut < 0) continue;
                membres.push_back(m);
                for (int j = 12; j < 20; j++) repos[size_t(d + j)] = 0;   // non initialisé dans le fichier
            }
        }
        groupes.push_back(g);
    }
    // Parents avant enfants.
    ordre.clear();
    std::vector<uint8_t> fait(n_os, 0);
    for (size_t tour = 0; tour < n_os && ordre.size() < n_os; tour++)
        for (uint32_t i = 0; i < n_os; i++)
            if (!fait[i] && (os[i].parent < 0 || fait[size_t(os[i].parent)])) fait[i] = 1, ordre.push_back(int(i));
    return ordre.size() == n_os;
}

std::vector<int> Squelette::relier(const std::vector<M4>& liaison) {
    // Le modèle range ses os en profondeur d'abord. D'ordinaire : centre, gauche, droite, puis les os pivots ; d'autres
    // (Octopus, Connors, le Rhino...) suivent les enfants dans l'ordre du squelette.
    std::vector<std::vector<int>> enfants(os.size() + 1);
    for (size_t i = 0; i < os.size(); i++) enfants[os[i].parent < 0 ? os.size() : size_t(os[i].parent)].push_back(int(i));
    auto cote = [&](int i) {
        const std::string& n = os[size_t(i)].nom;
        return n.find(" l ") != std::string::npos ? 1 : n.find(" r ") != std::string::npos ? 2 : 0;
    };
    auto parcours = [&](auto rang) {
        std::vector<std::vector<int>> e = enfants;
        for (auto& x : e) std::stable_sort(x.begin(), x.end(), [&](int i, int j) { return rang(i) < rang(j); });
        std::vector<int> suite, pile(e[os.size()].rbegin(), e[os.size()].rend());
        while (!pile.empty()) {
            int i = pile.back();
            pile.pop_back();
            const std::string& n = os[size_t(i)].nom;
            if (n != "camera_root" && n != "fakeroot") suite.push_back(i);
            for (size_t k = e[size_t(i)].size(); k-- > 0;) pile.push_back(e[size_t(i)][k]);
        }
        return suite;
    };
    auto sans = [&](std::vector<int> s, auto oter) {
        s.erase(std::remove_if(s.begin(), s.end(), [&](int i) { return oter(os[size_t(i)].nom); }), s.end());
        return s;
    };
    auto phalange = [](const std::string& n) { const size_t d = n.find("finger"); return d != std::string::npos && n.size() > d + 7; };
    auto trois_doigts = [&](const std::string& n) { const size_t d = n.find("finger"); return phalange(n) || (d != std::string::npos && n[d + 6] > '1'); };
    auto accessoire = [](const std::string& n) { return n.find("prop") != std::string::npos; };

    std::vector<int> modele;
    // Preuve : la distance de chaque os à son parent est la même dans le modèle et dans le squelette, à quelques
    // centimètres près en moyenne (des passants différents partagent les mêmes proportions de base).
    auto convient = [&](const std::vector<int>& s, bool verifier_cotes) {
        if (s.size() != liaison.size()) return false;
        modele.assign(os.size(), -1);
        for (size_t i = 0; i < s.size(); i++) if (modele[size_t(s[i])] < 0) modele[size_t(s[i])] = int(i);
        float ecart = 0;
        int compares = 0;
        for (size_t i = 0; i < os.size(); i++) {
            int p = os[i].parent;
            if (modele[i] < 0) continue;
            const V3 ici = ligne(liaison[size_t(modele[i])], 3);
            if (verifier_cotes && ((cote(int(i)) == 1 && ici.x > 0.02f) || (cote(int(i)) == 2 && ici.x < -0.02f))) return false;
            if (p < 0 || modele[size_t(p)] < 0 || !os[i].genre) continue;
            V3 d = ici - ligne(liaison[size_t(modele[size_t(p)])], 3);
            ecart += std::fabs(std::sqrt(scal(d, d)) - std::sqrt(scal(os[i].decalage, os[i].decalage)));
            compares++;
        }
        return ecart <= 0.03f * float(compares);
    };
    auto choisir = [&]() -> std::vector<int> {
        std::vector<int> s = parcours([&](int i) { return cote(i) + (os[size_t(i)].nom.find("pivot") != std::string::npos ? 3 : 0); });
        if (s.size() > liaison.size()) s = sans(s, phalange);     // certains modèles de passants n'ont pas les secondes phalanges
        if (convient(s, false)) return s;
        for (int droite = 0; droite < 2; droite++) {               // le reporter range le bras droit avant le gauche
            s = sans(parcours([&](int i) { return droite && cote(i) == 1 && os[size_t(i)].nom.find("clavicle") != std::string::npos ? 1 : 0; }), accessoire);
            if (convient(s, true)) return s;
            if (const auto tout = parcours([&](int) { return 0; }); !droite && convient(tout, true)) return tout;      // Calypso garde l'os de son bâton
            if (convient(sans(s, phalange), true)) return sans(s, phalange);
            if (convient(sans(s, trois_doigts), true)) return sans(s, trois_doigts);
            const int tete = trouver("bip01 head");
            const auto t = std::find(s.begin(), s.end(), tete);
            if (t == s.end()) continue;
            s.insert(t + 1, tete);                                 // le chignon de tante May, inconnu du squelette, suit la tête
            if (convient(s, true)) return s;
        }
        for (const char* mot : {"toe0", "finger1", "finger0"}) {   // l'ouvrier du bâtiment a deux os de moins que les autres passants
            s = sans(sans(parcours([&](int i) { return cote(i) + (os[size_t(i)].nom.find("pivot") != std::string::npos ? 3 : 0); }), phalange), [&](const std::string& n) { return n.find(mot) != std::string::npos; });
            if (convient(s, true)) return s;
        }
        return {};
    };
    const std::vector<int> suite = choisir();
    if (suite.empty()) return {};
    for (Membre& m : membres) {
        const M4 &h = liaison[size_t(modele[size_t(m.haut)])], &b = liaison[size_t(modele[size_t(m.bas)])], &e = liaison[size_t(modele[size_t(m.bout)])];
        os[size_t(m.bas)].decalage = ligne(b * inverse_rigide(h), 3);
        os[size_t(m.bout)].decalage = ligne(e * inverse_rigide(b), 3);
        m.l1 = std::sqrt(scal(os[size_t(m.bas)].decalage, os[size_t(m.bas)].decalage));
        m.l2 = std::sqrt(scal(os[size_t(m.bout)].decalage, os[size_t(m.bout)].decalage));
        float mieux = 0;
        for (int k = 0; k < 3; k++) {
            float d = scal(ligne(e, k), ligne(h, 1));
            if (std::fabs(d) > std::fabs(mieux)) mieux = d, m.axe = k, m.sens = d < 0 ? -1.f : 1.f;
        }
    }
    return suite;
}

// Repère dont l'axe local x suit l'os et l'axe local y la charnière (les membres sont rangés ainsi).
static M4 repere(V3 local, V3 dir, V3 charniere, V3 pos) {
    V3 y{0, 1, 0}, e = unite(local), n = unite(charniere - dir * scal(charniere, dir));
    V3 yl = unite(y - e * scal(y, e)), zl = vect(e, yl), z = vect(dir, n);
    M4 r;
    const V3 L[3] = {e, yl, zl}, W[3] = {dir, n, z};
    for (int i = 0; i < 3; i++) {
        float a[3] = {0, 0, 0};
        for (int k = 0; k < 3; k++) {
            float c = i == 0 ? L[k].x : i == 1 ? L[k].y : L[k].z;
            a[0] += c * W[k].x; a[1] += c * W[k].y; a[2] += c * W[k].z;
        }
        for (int j = 0; j < 3; j++) r.m[i][j] = a[j];
    }
    r.m[3][0] = pos.x; r.m[3][1] = pos.y; r.m[3][2] = pos.z;
    return r;
}

void Squelette::poser(const float* t, std::vector<M4>& monde) const {
    monde.resize(os.size());
    auto q = [&](int d) { return Quat{t[d], t[d + 1], t[d + 2], t[d + 3]}; };
    auto parent = [&](int i) { return os[size_t(i)].parent; };
    std::vector<uint8_t> fait(os.size(), 0);
    for (int i : ordre) {
        if (fait[size_t(i)]) continue;
        const Os& o = os[size_t(i)];
        const Membre* m = nullptr;
        for (const Membre& x : membres) if (x.haut == i) m = &x;
        const M4 base = parent(i) >= 0 ? monde[size_t(parent(i))] : M4();
        if (!m) {
            int d = rotation[size_t(i)];
            V3 p = o.decalage;
            if (d >= 0 && parent(i) < 0 && size_t(d + 7) < repos.size()) p = {t[d + 4], t[d + 5], t[d + 6]};
            monde[size_t(i)] = matrice(d >= 0 ? q(d) : Quat(), p) * base;
            continue;
        }
        const float* b = t + m->decalage;
        M4 &H = monde[size_t(m->haut)], &B = monde[size_t(m->bas)], &E = monde[size_t(m->bout)];
        const V3 tb = os[size_t(m->bas)].decalage, te = os[size_t(m->bout)].decalage;
        fait[size_t(m->bas)] = fait[size_t(m->bout)] = 1;
        if (b[15] < 0.5f) {   // rotations directes : haut, pli de la charnière (autour de y), bout
            H = matrice(q(m->decalage), o.decalage) * base;
            float a = -b[16] * 0.5f;
            B = matrice({0, std::sin(a), 0, std::cos(a)}, tb) * H;
            E = matrice(q(m->decalage + 4), te) * B;
            continue;
        }
        // Cible : le bout est donné dans le repère du personnage, le coude ou le genou s'en déduit.
        V3 h = base.point(o.decalage), c{b[12], b[13], b[14]}, ec = c - h;
        float dist = std::sqrt(scal(ec, ec));
        V3 u = dist > 1e-5f ? ec * (1 / dist) : V3{0, -1, 0};
        float d = std::fmin(std::fmax(dist, std::fabs(m->l1 - m->l2) + 1e-4f), m->l1 + m->l2 - 1e-4f);
        M4 bout = matrice(q(m->decalage + 8), {});
        V3 n = ligne(bout, m->axe) * m->sens;
        n = unite(n - u * scal(n, u));
        float cs = std::cos(b[17]), sn = std::sin(b[17]);
        n = n * cs + vect(u, n) * sn;
        // Le pli tourne dans le sens négatif autour de y : de quel côté tombe l'articulation ?
        V3 e1 = unite(tb), e2 = unite(te), y{0, 1, 0}, cote = vect(e1, unite(y - e1 * scal(y, e1)));
        V3 plie = matrice({0, std::sin(-0.05f), 0, std::cos(-0.05f)}, {}).direction(e2);
        V3 perp = vect(u, n) * (scal(plie, cote) > 0 ? -1.f : 1.f);
        float ca = (m->l1 * m->l1 + d * d - m->l2 * m->l2) / (2 * m->l1 * d), sa = std::sqrt(std::fmax(0.f, 1 - ca * ca));
        V3 k = h + (u * ca + perp * sa) * m->l1, f = h + u * d;
        H = repere(tb, unite(k - h), n, h);
        B = repere(te, unite(f - k), n, k);
        E = bout;
        E.m[3][0] = f.x; E.m[3][1] = f.y; E.m[3][2] = f.z;
    }
}

void Squelette::melanger(const float* a, const float* b, float k, float* s) const {
    auto rot = [&](int d) {
        Quat q = melange({a[d], a[d + 1], a[d + 2], a[d + 3]}, {b[d], b[d + 1], b[d + 2], b[d + 3]}, k);
        s[d] = q.x; s[d + 1] = q.y; s[d + 2] = q.z; s[d + 3] = q.w;
    };
    auto reel = [&](int d) { s[d] = a[d] + (b[d] - a[d]) * k; };
    auto angle = [&](int d) {
        float e = std::remainder(b[d] - a[d], 6.2831853f);
        s[d] = a[d] + e * k;
    };
    for (const Groupe& g : groupes)
        for (int i = 0; i < g.nombre; i++) {
            switch (g.codec) {
            case POSITION_ORIENTATION: case TRAJECTOIRE: {
                int d = g.decalage + 8 * i;
                rot(d); reel(d + 4); reel(d + 5); reel(d + 6); s[d + 7] = 0;
                break;
            }
            case QUATERNION: rot(g.decalage + 4 * i); break;
            case REEL1: reel(g.decalage + i); break;
            case MEMBRE: {
                int d = g.decalage + 20 * i;
                bool memes = (a[d + 15] < 0.5f) == (b[d + 15] < 0.5f);
                if (memes) {
                    rot(d); rot(d + 4); rot(d + 8); reel(d + 12); reel(d + 13); reel(d + 14); angle(d + 16); angle(d + 17);
                    s[d + 15] = a[d + 15];
                } else std::copy(k < 0.5f ? a + d : b + d, (k < 0.5f ? a + d : b + d) + 20, s + d);
                break;
            }
            default: break;
            }
        }
}

// ------------------------------------------------------------------ animation

bool Animation::lire(Vue f, const Squelette& s) {
    nom = f.texte(0x14, 0x38);
    squelette = f.texte(0x4C, 0x20);
    return lire_corps(f, 0x70, s);
}

bool Animation::lire_corps(Vue f, size_t a, const Squelette& s) {
    erreur.clear();
    signaux.clear();
    duree = f.f32(a + 0x38); ips = f.f32(a + 0x40); images = f.lire<int32_t>(a + 0x44);
    const uint32_t blocs = f.u32(a + 0x64), par_bloc = f.u32(a + 0x68);
    if (images <= 0 || images > 20000 || !blocs || !par_bloc || blocs > 20000) { erreur = "en-tête"; return false; }
    size_t p = aligner(a + 0x80, 4);
    presents.clear();
    for (int i = 0; i < (s.canaux + 31) / 32; i++, p += 4) presents.push_back(f.u32(p));
    size_t fixe = aligner(p, f.u32(a + 0x58)), t_fixe = f.u32(a + 0x54);
    size_t table = aligner(fixe + t_fixe, 4), base = table + size_t(blocs) * 4;

    pas = int(s.repos.size());
    trames.resize(size_t(images) * size_t(pas));
    for (int i = 0; i < images; i++) std::copy(s.repos.begin(), s.repos.end(), trames.begin() + i * pas);
    octets_lus = octets_blocs = groupes_lus = groupes_exacts = 0;

    int image = 0;
    for (uint32_t ib = 0; ib < blocs && image < images; ib++) {
        const int n = std::min<int>(int(par_bloc), images - image);
        size_t c = base + f.u32(table + 4 * ib), debut = c;     // données compressées
        size_t suite = ib + 1 < blocs ? base + f.u32(table + 4 * ib + 4) : f.n;
        size_t k = fixe, kc = 0;                                // échelles de l'animation, puis du squelette
        float* t0 = &trames[size_t(image) * size_t(pas)];
        auto cst = [&](size_t i) { return i < s.constantes.size() ? s.constantes[i] : 0.f; };
        auto suivant = [&](Vue& v) { size_t l = f.u8(c); v = f.sous(c + 1, l); c += 1 + l; return l; };
        auto controle = [&](size_t bits, size_t l) { groupes_lus++; if ((bits + 7) / 8 == l) groupes_exacts++; };
        auto rot = [&](float e, int d) { Vue v; size_t l = suivant(v); controle(lire_rotations(v, e, n, t0 + d, pas), l); };
        auto reel = [&](float e, int d) { Vue v; size_t l = suivant(v); controle(lire_reels(v, e, n, t0 + d, pas), l); };

        for (const Squelette::Groupe& g : s.groupes) {
            k = aligner(k, 4);
            float e = 0;
            if (g.codec != Squelette::SIGNAL && g.codec != Squelette::COMPTEUR) e = f.f32(k), k += 4;
            else c = aligner(c, 4);
            if (g.codec == Squelette::TRAJECTOIRE) k = fixe + aligner(k - fixe, 16);
            for (int i = 0; i < g.nombre; i++) {
                const bool la = present(g.premier + i);
                switch (g.codec) {
                case Squelette::POSITION_ORIENTATION: case Squelette::TRAJECTOIRE: {
                    int d = g.decalage + 8 * i;
                    if (la) {
                        for (int j = 0; j < 3; j++) reel(e * cst(kc), d + 4 + j);
                        rot(e * cst(kc + 1), d);
                        if (g.codec == Squelette::TRAJECTOIRE) k += 0x20;
                    }
                    kc += 2;
                    break;
                }
                case Squelette::QUATERNION:
                    if (la) rot(e * cst(kc), g.decalage + 4 * i);
                    kc++;
                    break;
                case Squelette::MEMBRE: {
                    int d = g.decalage + 20 * i;
                    if (la) {
                        const bool cible = f.u8(k++) != 0;
                        const float eq = e * cst(kc + 4), ep = e * cst(kc), es = e * cst(kc + 3);
                        if (cible) {
                            rot(eq, d + 8);
                            for (int j = 0; j < 3; j++) reel(ep, d + 12 + j);
                            reel(es, d + 17);
                        } else {
                            rot(eq, d);
                            rot(eq, d + 4);
                            reel(es, d + 16);
                        }
                        for (int j = 0; j < n; j++) t0[j * pas + d + 15] = cible ? 1.f : 0.f;
                    }
                    kc += 5;
                    break;
                }
                case Squelette::REEL1:
                    if (la) reel(e * cst(kc), g.decalage + i);
                    kc++;
                    break;
                case Squelette::REEL3:
                    if (la) for (int j = 0; j < 3; j++) reel(e * cst(kc), g.decalage + 3 * i + j);
                    kc++;
                    break;
                case Squelette::COMPTEUR:                       // toujours le dernier groupe : rien à en tirer pour la pose
                    if (la) c += 4 + size_t(f.u32(c));
                    break;
                case Squelette::SIGNAL:
                    if (la) {
                        const uint32_t nb = f.u32(k);
                        c += 4 + size_t(f.u32(c));
                        if (!f.contient(k + 4, size_t(nb) * 4)) { erreur = "signaux tronqués"; return false; }
                        if (!ib) for (uint32_t j = 0; j < nb; j++) signaux.push_back({g.premier + i, f.f32(k + 4 + size_t(j) * 4)});
                        k += 4 + 4 * size_t(nb);
                    }
                    break;
                default:
                    if (la) { erreur = "codec non traité"; return false; }
                }
                if (c > f.n) { erreur = "données tronquées"; return false; }
            }
        }
        octets_lus += int(c - debut);
        octets_blocs += int(std::min(suite, f.n) - debut);
        image += n;
    }
    if (image != images) { erreur = "images manquantes"; return false; }
    return true;
}

void Animation::echantillon(const Squelette& s, float t, bool boucle, float* sortie) const {
    if (images <= 0) return;
    float x = t * ips;
    int a, b;
    if (boucle && images > 1) {
        const float n = float(images - 1);   // première et dernière image se superposent
        x = std::fmod(x, n);
        if (x < 0) x += n;
        a = std::min(int(x), images - 1); b = std::min(a + 1, images - 1);
    } else {
        x = std::fmin(std::fmax(x, 0), float(images - 1));
        a = int(x); b = std::min(a + 1, images - 1);
    }
    s.melanger(image(a), image(b), x - float(a), sortie);
}

}  // namespace sm2
