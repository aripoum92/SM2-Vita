// Dessine une vue de la ville dans un fichier PPM, sans écran (OSMesa).
//   sm2_image AMALGA.PAK sortie.ppm x y z cap pente [quartiers...]
// Quartiers : « - » toute la ville allégée, « auto » comme sur la console.
// HEURE=17.75 change l'heure (« non » : sans le ciel), LOIN=1200 la portée, TEMPS=40 l'avancée des nuages.
#include "../plateformes/commun/rendu.hpp"
#include "../core/visite.hpp"
#include <GL/osmesa.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace sm2;

int main(int n, char** a) {
    if (n < 8) { std::puts("sm2_image AMALGA.PAK sortie.ppm x y z cap pente [quartiers...]"); return 2; }
    const int L = 960, H = 544;
    Octets tampon(L * H * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    OSMesaContext ctx = OSMesaCreateContextAttribs(att, nullptr);
    if (!ctx || !OSMesaMakeCurrent(ctx, tampon.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    Ville v;
    if (!v.ouvrir(a[1])) { std::printf("Erreur : %s\n", v.erreur().c_str()); return 1; }
    Rendu r;
    r.preparer();
    std::vector<std::string> noms(a + 8, a + n);
    if (noms.empty()) noms = v.quartiers();
    if (noms.size() == 1 && noms[0] == "-") { noms = v.quartiers(); for (auto& q : noms) q = "-" + q; }     // toute la ville allégée
    if (noms.size() == 1 && noms[0] == "auto") {          // comme sur la console : détails à 90 m, version allégée jusqu'à 1 000 m
        Visite vis;
        vis.oeil = {float(std::atof(a[3])), float(std::atof(a[4])), float(std::atof(a[5]))};
        noms.clear();
        for (const Emprise& e : lire_emprises(v, "/tmp/quartiers.txt"))
            if (vis.distance(e) <= vis.visible_a) noms.push_back((vis.distance(e) <= vis.detail_a - std::max(0.f, vis.oeil.y - 150) * 0.5f ? "" : "-") + e.nom);
    }
    size_t tri = 0, lots = 0;
    Ciel ciel;
    const char* h = std::getenv("HEURE");                 // Quartiers : « - » toute la ville allégée, « auto » comme sur la console.
// HEURE=17.75 sm2_image ...
    if (h && !std::strcmp(h, "non")) h = nullptr;
    else if (ciel.charger(v)) { if (h) ciel.regler(float(std::atof(h))); v.lumiere = ciel.lumiere; r.ciel(ciel); }
    else std::puts("ciel illisible");
    Quartier horizon;
    if (v.charger_horizon(horizon)) r.ajouter(horizon);
    int pieces = 0, ent = 0, abs = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (auto& q : noms) {
        Quartier d;
        bool detail = q[0] != '-';
        if (!v.charger(detail ? q : q.substr(1), detail, d)) { std::printf("quartier illisible : %s\n", q.c_str()); continue; }
        r.ajouter(d);
        tri += d.triangles(); lots += d.lots.size(); pieces += d.pieces; ent += d.entites; abs += d.modeles_absents;
        if (noms.size() < 5)
            std::printf("%s : x %.0f..%.0f, y %.0f..%.0f, z %.0f..%.0f\n", q.c_str(), d.boite.min.x, d.boite.max.x, d.boite.min.y, d.boite.max.y, d.boite.min.z, d.boite.max.z);
    }
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%zu quartiers, %d pièces, %d objets, %d modèles absents, %zu triangles, %zu lots, %.1f Mo de sommets, %.1f Mo de textures, %.2f s\n",
                noms.size(), pieces, ent, abs, tri, lots, r.octets_sommets / 1e6, r.octets_textures / 1e6, s);
    std::printf("textures absentes : %zu ", v.textures_absentes.size());
    for (size_t i = 0; i < v.textures_absentes.size() && i < 30; i++) std::printf("%s ", v.textures_absentes[i].c_str());
    Camera c;
    c.oeil = {float(std::atof(a[3])), float(std::atof(a[4])), float(std::atof(a[5]))};
    c.cap = float(std::atof(a[6]) * 3.14159265 / 180);
    c.pente = float(std::atof(a[7]) * 3.14159265 / 180);
    c.loin = std::getenv("LOIN") ? float(std::atof(std::getenv("LOIN"))) : 2500;
    if (std::getenv("TEMPS")) r.temps = float(std::atof(std::getenv("TEMPS")));
    r.image(c, L, H);
    glFinish();
    std::printf("\nvue : %d quartiers, %d lots, %d triangles, dont ciel %d lots, %d triangles\n", r.compte.quartiers, r.compte.lots, r.compte.triangles,
                r.compte.lots_ciel, r.compte.triangles_ciel);
    FILE* f = std::fopen(a[2], "wb");
    std::fprintf(f, "P6 %d %d 255\n", L, H);
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < L; x++) std::fwrite(&tampon[(size_t(y) * L + x) * 4], 1, 3, f);
    std::fclose(f);
}
