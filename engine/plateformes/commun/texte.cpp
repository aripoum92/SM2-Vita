#include "texte.hpp"
#include "gl.hpp"
#include <cstdint>
#include <vector>

namespace sm2 {

namespace {
// 64 caractères à partir de l'espace ; une ligne de 5 points par nombre.
const uint8_t POLICE[64][7] = {
    {0, 0, 0, 0, 0, 0, 0}, {4, 4, 4, 4, 4, 0, 4}, {10, 10, 10, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0}, {25, 26, 2, 4, 8, 11, 19}, {12, 18, 20, 8, 21, 18, 13}, {4, 4, 8, 0, 0, 0, 0},
    {2, 4, 8, 8, 8, 4, 2}, {8, 4, 2, 2, 2, 4, 8}, {0, 0, 0, 0, 0, 0, 0}, {0, 4, 4, 31, 4, 4, 0},
    {0, 0, 0, 0, 12, 4, 8}, {0, 0, 0, 31, 0, 0, 0}, {0, 0, 0, 0, 0, 12, 12}, {1, 1, 2, 4, 8, 16, 16},
    {14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 6, 8, 16, 31}, {14, 17, 1, 6, 1, 17, 14},
    {2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12}, {0, 12, 12, 0, 12, 12, 0}, {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0}, {14, 17, 1, 2, 4, 0, 4},
    {0, 0, 0, 0, 0, 0, 0}, {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16}, {14, 17, 16, 23, 17, 17, 15},
    {17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14}, {7, 2, 2, 2, 2, 18, 12}, {17, 18, 20, 24, 20, 18, 17},
    {16, 16, 16, 16, 16, 16, 31}, {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30},
    {31, 4, 4, 4, 4, 4, 4}, {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4}, {17, 17, 17, 21, 21, 27, 17},
    {17, 10, 4, 4, 4, 10, 17}, {17, 10, 4, 4, 4, 4, 4}, {31, 1, 2, 4, 8, 16, 31}, {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 31},
};
constexpr int CASES = 16, CASE_L = 8, CASE_H = 8, TL = 128, TH = 32;
}  // namespace

void Texte::preparer() {
    std::vector<uint8_t> px(TL * TH * 4, 255);
    for (int i = 0; i < TL * TH; i++) px[i * 4 + 3] = 0;
    for (int c = 0; c < 64; c++)
        for (int y = 0; y < 7; y++)
            for (int x = 0; x < 5; x++)
                if (POLICE[c][y] >> (4 - x) & 1) px[((c / CASES * CASE_H + y) * TL + c % CASES * CASE_L + x) * 4 + 3] = 255;
    glGenTextures(1, &texture_);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, TL, TH, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
}

void Texte::debut(int l, int h) {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, l, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, texture_);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
}

bool Texte::employer(const Police& p, const Image& im) {
    const Glyphe* ref = p.glyphe('H') ? p.glyphe('H') : p.glyphe('0');
    if (!ref || ref->h < 2 || im.l <= 0 || im.h <= 0 || im.rgba.size() < size_t(im.l) * size_t(im.h) * 4) return false;
    police_ = p;
    capitale_ = float(ref->h - 1);         // le liseré noir compte pour moitié dans la hauteur vue
    haut_ = ref->gy;
    image_l_ = float(im.l); image_h_ = float(im.h);
    if (!texture_jeu_) glGenTextures(1, &texture_jeu_);
    glBindTexture(GL_TEXTURE_2D, texture_jeu_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, im.l, im.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    return true;
}

// Glyphe du jeu pour ce caractère (capitales ; à défaut d'accent, la lettre nue). Sinon nul, et `code` est
// ramené à ce que la 5 x 7 sait montrer.
const Glyphe* Texte::du_jeu(uint32_t& code) const {
    const uint32_t c = majuscule_latine(code);
    code = sans_accent(c);
    const Glyphe* g = police_.glyphe(c);
    return g ? g : police_.glyphe(code);
}

void Texte::boutons(const Police& p, const Image& im) {
    if (!p.glyphe('#') || im.l <= 0 || im.h <= 0) return;
    boutons_ = p;
    boutons_l_ = float(im.l); boutons_h_ = float(im.h);
    if (!texture_boutons_) glGenTextures(1, &texture_boutons_);
    glBindTexture(GL_TEXTURE_2D, texture_boutons_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, im.l, im.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

static std::string sans_dessins(const std::string& s) {
    std::string r;
    for (char c : s) if (uint8_t(c) < 7) r += bouton_en_lettres(uint8_t(c)); else r += c;
    return r;
}
static bool a_des_boutons(const std::string& s) { for (char c : s) if (uint8_t(c) < 7) return true; return false; }

float Texte::largeur(float t, const std::string& s) const {
    if (!texture_boutons_ && a_des_boutons(s)) return largeur(t, sans_dessins(s));
    if (!texture_jeu_) return 6 * t * float(s.size());
    float x = 0;
    for (size_t i = 0; i < s.size();) {
        uint32_t c = caractere(s, i);
        if (c < 7) { x += 13 * t; continue; }
        const Glyphe* g = du_jeu(c);
        x += g ? float(g->avance) * 7 * t / capitale_ : 6 * t;
    }
    return x;
}

void Texte::ecrire(float x, float y, float t, const std::string& s, const float k[4]) {
    if (!texture_boutons_ && a_des_boutons(s)) { ecrire(x, y, t, sans_dessins(s), k); return; }
    static std::vector<float> v, w, z;     // 5 x 7, puis police du jeu, puis boutons ; gardés d'un appel à l'autre
    v.clear(); w.clear(); z.clear();
    const float clair[4] = {1, 1, 1, k[3]};
    auto carre = [&](std::vector<float>& ou, float x0, float y0, float l, float h, float u0, float v0, float du, float dv, const float* couleur) {
        const float q[4][4] = {{x0, y0, u0, v0}, {x0 + l, y0, u0 + du, v0}, {x0 + l, y0 + h, u0 + du, v0 + dv}, {x0, y0 + h, u0, v0 + dv}};
        const size_t debut = ou.size();
        ou.resize(debut + 54);
        float* s = ou.data() + debut;
        for (int n : {0, 1, 2, 0, 2, 3}) {
            s[0] = q[n][0]; s[1] = q[n][1]; s[2] = 0; s[3] = q[n][2]; s[4] = q[n][3];
            s[5] = couleur[0]; s[6] = couleur[1]; s[7] = couleur[2]; s[8] = couleur[3];
            s += 9;
        }
    };
    const float e = 7 * t / capitale_;
    for (size_t p = 0; p < s.size();) {
        uint32_t c = uint8_t(s[p]);
        if (texture_jeu_) {
            c = caractere(s, p);
            if (c < 7) {                   // un bouton : un peu plus haut que les lettres, dans ses propres couleurs
                if (const Glyphe* g = boutons_.glyphe(uint32_t(bouton_dessine(c)))) if (k[0] + k[1] + k[2] > 0.1f)
                    carre(z, x + 0.5f * t, y - 2.5f * t, 12 * t, 12 * t, float(g->x) / boutons_l_, float(g->y) / boutons_h_, float(g->l) / boutons_l_, float(g->h) / boutons_h_, clair);
                x += 13 * t;
                continue;
            }
            if (const Glyphe* g = du_jeu(c)) {
                if (c != ' ') carre(w, x + float(g->gx) * e, y + float(g->gy - haut_) * e, float(g->l) * e, float(g->h) * e,
                                    float(g->x) / image_l_, float(g->y) / image_h_, float(g->l) / image_l_, float(g->h) / image_h_, k);
                x += float(g->avance) * e;
                continue;
            }
        } else {
            p++;
            if (c >= 'a' && c <= 'z') c -= 32;
        }
        const int i = c >= 32 && c < 96 ? int(c) - 32 : 0;
        if (i) carre(v, x, y, 5 * t, 7 * t, float(i % CASES * CASE_L) / TL, float(i / CASES * CASE_H) / TH, 5.f / TL, 7.f / TH, k);
        x += 6 * t;
    }
    auto tracer = [](unsigned texture, const std::vector<float>& a) {
        if (a.empty()) return;
        glBindTexture(GL_TEXTURE_2D, texture);
        glVertexPointer(3, GL_FLOAT, 36, a.data());
        glTexCoordPointer(2, GL_FLOAT, 36, a.data() + 3);
        glColorPointer(4, GL_FLOAT, 36, a.data() + 5);
        tracer_triangles(0, int(a.size() / 9));
    };
    tracer(texture_jeu_, w);
    tracer(texture_boutons_, z);
    tracer(texture_, v);
}

void Texte::panneau(float x, float y, float l, float h, const float k[4]) {
    float v[6 * 7];
    int n = 0;
    for (int i : {0, 1, 2, 0, 2, 3}) {
        v[n++] = i == 1 || i == 2 ? x + l : x; v[n++] = i >= 2 ? y + h : y; v[n++] = 0;
        for (int j = 0; j < 4; j++) v[n++] = k[j];
    }
    glDisable(GL_TEXTURE_2D);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, 28, v);
    glColorPointer(4, GL_FLOAT, 28, v + 3);
    tracer_triangles(0, 6);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnable(GL_TEXTURE_2D);
}

void Texte::fin() {
    glDisable(GL_BLEND);
    glEnable(GL_FOG);
    glEnable(GL_DEPTH_TEST);
}

}  // namespace sm2
