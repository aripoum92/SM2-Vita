#include "refaites.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace sm2 {
namespace {

constexpr int T = 128;
struct Teinte { float r, v, b; };

// Bruit qui se répète tous les T points : la matière se pose bord à bord.
float grain(int x, int y, unsigned g) { unsigned h = unsigned(x & (T - 1)) * 374761393u + unsigned(y & (T - 1)) * 668265263u + g * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return float((h ^ (h >> 16)) & 255) / 255 - 0.5f; }
float nuage(int x, int y, int pas, unsigned g) {
    const int i = x / pas, j = y / pas, n = T / pas;
    const float u = float(x % pas) / float(pas), v = float(y % pas) / float(pas);
    auto c = [&](int a, int b) { return grain(a % n, b % n, g); };
    return (c(i, j) * (1 - u) + c(i + 1, j) * u) * (1 - v) + (c(i, j + 1) * (1 - u) + c(i + 1, j + 1) * u) * v;
}

enum Matiere { MOQUETTE, CARREAUX, PLANCHER, BOIS, MUR, METAL, PORTE, TISSU, ECRAN, EMAIL, FRESQUE, VITRE };
struct Regle { const char* mot; Matiere m; Teinte t; };
const Regle REGLES[] = {
    {"TILE", CARREAUX, {205, 212, 210}}, {"CARPET", MOQUETTE, {92, 98, 116}}, {"PATTERN", CARREAUX, {150, 140, 124}}, {"BATHDOOR", PORTE, {150, 158, 152}}, {"VENTDOOR", METAL, {140, 142, 146}},
    {"DOOR", PORTE, {118, 84, 56}}, {"FLOOR", PLANCHER, {134, 104, 74}}, {"CEILING", CARREAUX, {214, 212, 204}}, {"WATERTOWER", BOIS, {104, 78, 58}}, {"MURAL", FRESQUE, {0, 0, 0}}, {"POSTER", FRESQUE, {0, 0, 0}},
    {"METAL_WALL", METAL, {126, 130, 136}}, {"WALL", MUR, {186, 178, 160}}, {"PILLAR", MUR, {168, 164, 156}}, {"SHAFT", METAL, {112, 114, 118}}, {"METAL", METAL, {146, 150, 156}},
    {"CABINET", METAL, {136, 136, 126}}, {"WASTEBASKET", METAL, {86, 88, 92}}, {"TOILETSTALL", METAL, {126, 142, 140}}, {"SINK", EMAIL, {226, 228, 226}}, {"URINAL", EMAIL, {226, 228, 226}},
    {"COMPUTER", ECRAN, {188, 184, 170}}, {"_TV", ECRAN, {58, 58, 62}}, {"FAXMACHINE", ECRAN, {170, 168, 160}}, {"CHAIR", TISSU, {58, 66, 92}}, {"BED", TISSU, {150, 160, 184}}, {"UMBRELLA", TISSU, {176, 52, 46}},
    {"TABLETOP", BOIS, {128, 88, 54}}, {"TOPS", BOIS, {128, 92, 60}}, {"SIDES", BOIS, {112, 80, 52}}, {"BACK", BOIS, {98, 70, 46}}, {"PHONEBOOTH", VITRE, {96, 102, 112}}, {"BUS_STOP", VITRE, {84, 92, 100}}, {"NEWS_STAND", METAL, {62, 104, 82}}, {"CAPRICE", METAL, {90, 92, 98}},
};

// Rend la clarté d'un point ; `c` peut changer de couleur en chemin.
float peindre(Matiere m, int x, int y, Teinte& c) {
    const float fin = grain(x, y, 1), doux = nuage(x, y, 16, 2);
    switch (m) {
        case MOQUETTE: return 1 + fin * 0.22f + doux * 0.10f + ((x + y) % 4 == 0 ? -0.04f : 0);
        case CARREAUX: { const int a = x % 32, b = y % 32; if (a == 0 || b == 0) return 0.66f; return 1 + grain(x / 32, y / 32, 3) * 0.10f + fin * 0.04f + (a == 1 || b == 1 ? 0.07f : a == 31 || b == 31 ? -0.08f : 0); }
        case PLANCHER: { const int k = x / 16, bout = (y + k * 43) % T; if (x % 16 == 0 || bout == 0) return 0.55f; return 1 + grain(k, (y + k * 43) / T, 4) * 0.22f + nuage(x * 4 % T, y / 2, 8, 5) * 0.18f + fin * 0.05f; }
        case BOIS: return 1 + nuage(x * 4 % T, y / 2, 8, 6) * 0.26f + std::sin((float(x) + doux * 14) * 0.3927f) * 0.05f + fin * 0.05f;
        case MUR: return 1 + doux * 0.09f + fin * 0.05f - (y > T - 8 ? 0.22f : 0);
        case METAL: return 1 + grain(0, y, 7) * 0.09f + doux * 0.10f + (x % 64 == 0 || y % 64 == 0 ? -0.28f : x % 64 == 1 || y % 64 == 1 ? 0.12f : 0);
        case PORTE: { const int a = std::min(x, T - 1 - x), b = std::min(y % 64, 63 - y % 64); const float k = 1 + nuage(x * 4 % T, y / 2, 8, 6) * 0.16f + fin * 0.04f; return a > 14 && b > 8 ? (a < 17 || b < 11 ? k * 0.70f : k * 0.92f) : k; }
        case TISSU: return 1 + ((x / 2 + y / 2) % 2 ? 0.05f : -0.05f) + fin * 0.12f + doux * 0.08f;
        case ECRAN: if (x > 16 && x < 112 && y > 14 && y < 86) { const float r = 1 - float(x + y) / 260; c = {44, 62, 78}; return 0.65f + r * 0.6f + (y % 4 == 0 ? -0.06f : 0); } return y > 96 && y % 8 == 0 ? 0.72f : 1 + fin * 0.05f;
        case EMAIL: return 1 + doux * 0.06f - (float(y) / T) * 0.08f;
        case FRESQUE: { const float u = float(x) / T + nuage(x, y, 32, 8) * 0.5f, v = float(y) / T + nuage(x, y, 32, 9) * 0.5f; const Teinte p[] = {{196, 92, 56}, {214, 168, 74}, {70, 118, 134}, {54, 66, 96}, {158, 60, 70}}; c = p[size_t(std::fabs(std::floor((u + v) * 5))) % 5]; return 0.92f + fin * 0.08f + doux * 0.12f; }
        case VITRE: if (x % 64 > 5 && x % 64 < 58 && y % 64 > 5 && y % 64 < 58) { c = {126, 146, 156}; return 0.95f + ((x + y) % 64 < 14 ? 0.12f : 0) + doux * 0.08f; } return 1 + fin * 0.05f;
    }
    return 1;
}

}  // namespace

bool refaire_texture(const std::string& nom, Image& im) {
    for (const Regle& r : REGLES) {
        if (nom.find(r.mot) == std::string::npos) continue;
        im = Image();
        im.l = im.h = T;
        im.rgba.resize(size_t(T) * T * 4);
        for (int y = 0; y < T; y++)
            for (int x = 0; x < T; x++) {
                Teinte c = r.t;
                const float k = peindre(r.m, x, y, c);
                uint8_t* p = &im.rgba[size_t(y * T + x) * 4];
                p[0] = uint8_t(std::clamp(c.r * k, 0.f, 255.f)); p[1] = uint8_t(std::clamp(c.v * k, 0.f, 255.f)); p[2] = uint8_t(std::clamp(c.b * k, 0.f, 255.f)); p[3] = 255;
            }
        return true;
    }
    return false;
}

}  // namespace sm2
