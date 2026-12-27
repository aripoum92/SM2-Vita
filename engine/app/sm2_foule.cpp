// Fait vivre la foule sans affichage et contrôle ses règles : personne hors des trottoirs, aucun mur traversé, aucune
// valeur folle, mémoire stable.
//   sm2_foule AMALGA.PAK minutes [passants voitures]
#include "../core/foule.hpp"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <map>

using namespace sm2;

namespace {
long memoire() {                           // Ko réellement occupés (Linux)
    long a = 0, b = 0;
    if (FILE* f = std::fopen("/proc/self/statm", "r")) { if (std::fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; std::fclose(f); }
    return b * 4;
}
// Temps du processeur : la machine sert à d'autres.
double maintenant() { timespec t; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return double(t.tv_sec) * 1e3 + double(t.tv_nsec) / 1e6; }
}  // namespace

int main(int n, char** a) {
    if (n < 3) { std::puts("sm2_foule AMALGA.PAK minutes [passants voitures]"); return 2; }
    Ville v;
    if (!v.ouvrir(a[1])) { std::puts(v.erreur().c_str()); return 1; }
    Foule f;
    f.lumiere = v.lumiere;
    if (n > 4) { f.passants = std::atoi(a[3]); f.voitures = std::atoi(a[4]); }
    double t0 = maintenant();
    int etapes = 1;
    while (f.etape(v.archive)) etapes++;
    std::printf("préparation : %d étapes, %.0f ms\n", etapes, maintenant() - t0);
    std::vector<Emprise> emprises = lire_emprises(v, "/tmp/quartiers.txt");
    Visite vis;
    vis.visible_a = 140;                   // les quartiers lointains ne servent pas ici
    Terrain t;
    // Le joueur visite plusieurs lieux : immobile, à pied, puis à la vitesse d'un balancement.
    const V3 LIEUX[] = {{80, 0, -144}, {-60, 0, -200}, {435, 0, 52}, {2350, 0, 545}, {-900, 0, 300}, {1300, 0, 400}};
    const float DT = 1 / 30.f;
    const int pas = int(std::atof(a[2]) * 60 / DT), nb_lieux = int(sizeof LIEUX / sizeof *LIEUX);
    std::map<std::string, V3> avant;       // par individu
    long mesures = 0, hors = 0, murs = 0, fous = 0, sans_sol = 0, voitures = 0, hors_rue = 0, melees = 0, arretees = 0, serres = 0, plantes = 0;
    double total = 0, pire = 0;
    long lents = 0;
    double vitesse = 0;
    V3 j = LIEUX[0];
    float cap = 4.7f;
    size_t octets_max = 0;
    std::vector<V3> pp, pv;
    for (int k = 0; k < pas; k++) {
        const int etape = k % 1800;        // une minute par lieu
        if (etape == 0) { j = LIEUX[(k / 1800) % nb_lieux]; pp.clear(); }
        const float allure = etape < 600 ? 0 : etape < 1200 ? 1.9f : 25;
        if (etape % 240 == 0 && etape) cap += 1.5707963f;
        j = j + V3{std::sin(cap), 0, std::cos(cap)} * (allure * DT);
        j.y = allure > 20 ? 18 + 12 * std::sin(float(k) * 0.05f) : 0;
        if (etape % 300 == 299) j.y = 25;                             // une chute, pour faire fuir
        vis.oeil = j;
        if (k % 15 == 0) {
            for (const std::string& q : vis.a_retirer(emprises)) { t.retirer(q); vis.presents.erase(q); }
            std::string nom;
            bool detail;
            while (vis.prochain(emprises, nom, detail)) { Quartier q; if (v.charger(nom, detail, q)) t.poser(q); vis.presents[nom] = detail; }
        }
        t0 = maintenant();
        f.avancer(j, j - V3{std::sin(cap), 0, std::cos(cap)} * 5, cap, t, DT);
        const double d = maintenant() - t0;
        total += d; pire = std::max(pire, d); lents += d > 2;
        octets_max = std::max(octets_max, f.octets());

        const std::vector<Foule::Individu> gens = f.liste_passants(), autos = f.liste_voitures();
        for (size_t i = 0; i < gens.size(); i++) {
            const V3 p = gens[i].pieds;
            mesures++;
            if (!std::isfinite(p.x + p.y + p.z + gens[i].avant.x + gens[i].avant.z)) { fous++; continue; }
            Impact im;
            if (!t.collision.rayon(p + V3{0, 0.8f, 0}, {0, -1, 0}, 3, im)) sans_sol++;
            else if (im.point.y < -0.1f && im.point.y > -0.4f) {      // la chaussée est à -0,2
                if (hors++ < 8) std::printf("  hors du trottoir : %.1f %.2f %.1f (sol %.2f)\n", p.x, p.y, p.z, im.point.y);
            }
            plantes += !gens[i].arrete && gens[i].vitesse < 0.1f;
            // Le même individu à l'image précédente : le plus proche.
            for (V3 q : pp) {
                const V3 e = p - q;
                const float l = std::sqrt(e.x * e.x + e.z * e.z);
                if (l < 0.02f || l > 0.4f) continue;
                if (t.collision.rayon(q + V3{0, 1, 0}, V3{e.x, 0, e.z}, l, im) && std::fabs(im.normale.y) < 0.5f) {
                    if (murs++ < 8) std::printf("  mur traversé : %.1f %.2f %.1f\n", p.x, p.y, p.z);
                }
            }
            for (size_t m = 0; m < i; m++) { const V3 e = p - gens[m].pieds; serres += scal(e, e) < 0.3f * 0.3f; }
        }
        pp.clear();
        for (auto& g : gens) pp.push_back(g.pieds);
        for (size_t i = 0; i < autos.size(); i++) {
            const V3 p = autos[i].pieds;
            voitures++;
            if (!std::isfinite(p.x + p.y + p.z + autos[i].avant.x + autos[i].vitesse)) { fous++; continue; }
            vitesse += autos[i].vitesse;
            arretees += autos[i].arrete;
            Impact im;
            if (t.collision.rayon(p + V3{0, 0.8f, 0}, {0, -1, 0}, 3, im) && (im.point.y > -0.1f && im.point.y < 0.5f)) hors_rue++;
            for (size_t m = 0; m < i; m++) {
                const V3 e = p - autos[m].pieds;
                const float le = scal(e, autos[m].avant), la = e.x * autos[m].avant.z - e.z * autos[m].avant.x;
                melees += std::fabs(le) < 3.2f && std::fabs(la) < 1.7f;
            }
        }
        if (k % 1800 == 1799) std::printf("minute %2d : %2zu passants, %2zu voitures, %d en fuite, %zu Ko pour les individus, %ld Ko pour le programme\n", k / 1800 + 1, gens.size(), autos.size(), f.etat.en_fuite, f.octets() / 1024, memoire());
    }
    std::printf("passants : %ld mesures, %ld hors du trottoir, %ld sans sol, %ld murs traversés, %ld l'un dans l'autre, %.1f %% attendent que la voie se libère\n", mesures, hors, sans_sol, murs, serres,
                mesures ? 100. * double(plantes) / double(mesures) : 0);
    std::printf("voitures : %ld mesures, %ld sur un trottoir, %ld l'une dans l'autre, %.0f %% à l'arrêt, %.1f m/s en moyenne\n", voitures, hors_rue, melees, voitures ? 100. * double(arretees) / double(voitures) : 0, voitures ? vitesse / double(voitures) : 0);
    std::printf("valeurs folles : %ld ; temps par image : %.3f ms en moyenne, %.2f au pire, %ld images sur %d au-dessus de 2 ms\n", fous, total / pas, pire, lents, pas);
    return fous || murs;
}
