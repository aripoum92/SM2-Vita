// Dessine un personnage animé dans un fichier PPM, sans écran (OSMesa).
//   sm2_pose AMALGA.PAK sortie.ppm cap [MODELE[/squelette][#variante]]paquet:ANIMATION[@secondes] ...
// Sans modèle, c'est Spider-Man. Exemple : "[COP#1]COP:COPWALK@0.3", "[THUG_JACK/thug_2]THUG_JACK:TG2IDL".
#include "../core/personnage.hpp"
#include "../plateformes/commun/rendu.hpp"
#include <GL/osmesa.h>
#include <cstdio>
#include <cstdlib>

using namespace sm2;

int main(int n, char** a) {
    if (n < 5) { std::puts("sm2_pose AMALGA.PAK sortie.ppm cap paquet:ANIMATION[@secondes] ..."); return 2; }
    const int L = 1280, H = 720;
    Octets tampon(L * H * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    OSMesaContext ctx = OSMesaCreateContextAttribs(att, nullptr);
    if (!ctx || !OSMesaMakeCurrent(ctx, tampon.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    Archive ar;
    if (!ar.ouvrir(a[1])) { std::puts(ar.erreur().c_str()); return 1; }
    Rendu r;
    r.preparer();
    Lumiere lum;
    lum.soleil = {-0.3f, 0.7f, -0.65f};
    int nb = n - 4, col = nb > 5 ? (nb + 1) / 2 : nb, rang = nb > 5 ? 2 : 1;
    float cap = float(std::atof(a[3]) * 3.14159265 / 180);
    for (int i = 0; i < nb; i++) {
        std::string s = a[4 + i], modele = "SPIDERMAN", squelette;
        int variante = 0;
        if (s[0] == '[') {
            modele = s.substr(1, s.find(']') - 1);
            s = s.substr(s.find(']') + 1);
            if (modele.find('#') != std::string::npos) { variante = std::atoi(modele.c_str() + modele.find('#') + 1); modele.resize(modele.find('#')); }
            if (modele.find('/') != std::string::npos) { squelette = modele.substr(modele.find('/') + 1); modele.resize(modele.find('/')); }
        }
        std::string paquet = s.substr(0, s.find(':')), nom = s.substr(s.find(':') + 1);
        Personnage p;
        if (!p.charger(ar, modele, modele, squelette)) { std::printf("%s illisible\n", modele.c_str()); continue; }
        if (const char* t = std::getenv("TENUE"); t && modele == "SPIDERMAN") p.vetir(std::atoi(t));      // un costume de la garde-robe
        Corps corps = p.nouveau_corps(0, variante);
        std::vector<float> t(p.squelette.repos);
        float quand = 0;
        if (nom.find('@') != std::string::npos) { quand = float(std::atof(nom.c_str() + nom.find('@') + 1)); nom.resize(nom.find('@')); }
        p.prendre_animations(ar, paquet, {nom});
        const Animation* x = p.animation(nom);
        if (!x) { std::printf("%s absente\n", nom.c_str()); continue; }
        x->echantillon(p.squelette, quand, false, t.data());
        M4 m;
        m.m[0][0] = std::cos(cap); m.m[0][2] = -std::sin(cap); m.m[2][0] = std::sin(cap); m.m[2][2] = std::cos(cap);
        m.m[3][0] = (float(i % col) - float(col - 1) / 2) * 2.4f; m.m[3][1] = rang == 2 ? (i / col ? -1.45f : 1.45f) : 0;
        p.habiller(t.data(), m, lum, corps);
        Boite b;
        b.ajouter({-50, -50, -50}); b.ajouter({50, 50, 50});
        r.mobile(std::to_string(i), corps.lots, p.images, b);
    }
    Camera c;
    c.oeil = {0, 0, -float(rang == 2 ? 6.2 : 4.0) * std::fmax(1.f, float(col) / (rang == 2 ? 4.4f : 2.9f))};
    c.champ = 50;
    r.image(c, L, H);
    glFinish();
    FILE* f = std::fopen(a[2], "wb");
    std::fprintf(f, "P6 %d %d 255\n", L, H);
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < L; x++) std::fwrite(&tampon[(size_t(y) * L + x) * 4], 1, 3, f);
    std::fclose(f);
}
