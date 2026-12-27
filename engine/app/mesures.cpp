// Contrôles sur le disque entier : textures lues, modèles lus, échelles comparées aux données du jeu.
#include "../core/animation.hpp"
#include "../core/archive.hpp"
#include "../core/modele.hpp"
#include "../core/texture.hpp"
#include <algorithm>
#include <map>

using namespace sm2;

int main(int n, char** a) {
    Archive ar;
    if (n < 2 || !ar.ouvrir(a[1])) { std::printf("Erreur : %s\n", ar.erreur().c_str()); return 1; }
    std::map<std::string, int> bilan;
    std::map<std::string, std::vector<float>> sphere;
    std::map<std::string, std::map<int, int>> ech;
    size_t tri = 0, som = 0;
    for (int passe = 0; passe < 2; passe++)
        for (auto& nom : ar.noms()) {
            Paquet p;
            if (!ar.charger(nom, p)) { std::printf("%s\n", ar.erreur().c_str()); return 1; }
            for (auto& r : p.ressources) {
                if (passe == 0 && r.type == R_TEXTURE) {
                    Image im;
                    Lecture l = lire_texture(p.vue(r), im);
                    bilan[l == Lecture::OK ? "textures lues" : l == Lecture::NON_GERE ? "textures non gérées" : "textures en erreur"]++;
                } else if (passe == 0 && r.type == R_TEXTURE_MULTI) {
                    std::vector<std::pair<std::string, Image>> v;
                    bilan[lire_texture_multi(p.vue(r), v) == Lecture::OK ? "textures multiples lues" : "textures multiples en erreur"]++;
                    bilan["variantes de texture"] += int(v.size());
                } else if (passe == 1 && r.type == R_MODELE) {
                    Modele m;
                    bilan[lire_modele(r.nom, p.vue(r), m) ? "modèles lus" : "modèles en erreur"]++;
                    bilan["maillages de programme inconnu"] += m.programmes_inconnus;
                    for (auto& o : m.morceaux) {
                        tri += o.indices.size() / 3; som += o.sommets.size();
                        float rm = 0;
                        for (auto& s : o.sommets) { V3 q = s.p - o.centre; rm = std::max(rm, std::sqrt(scal(q, q))); }
                        sphere[o.programme].push_back(rm / std::max(o.rayon, 1e-4f));
                        ech[o.programme][o.echelle]++;
                    }
                }
            }
        }
    for (auto& b : bilan) std::printf("%-34s %d\n", b.first.c_str(), b.second);
    std::printf("triangles %zu, sommets %zu\n", tri, som);
    auto quantile = [](std::vector<float>& v, float q) { std::sort(v.begin(), v.end()); return v.empty() ? 0 : v[size_t(q * (v.size() - 1))]; };
    std::printf("%-16s %6s | rayon lu / rayon du fichier (5 %%, médiane, 95 %%) | échelles\n", "programme", "nb");
    for (auto& s : sphere) {
        std::printf("%-16s %6zu | %5.2f %5.2f %5.2f |", s.first.c_str(), s.second.size(), quantile(s.second, .05f), quantile(s.second, .5f), quantile(s.second, .95f));
        for (auto& e : ech[s.first]) std::printf(" %d:%d", e.first, e.second);
        std::printf("\n");
    }

    // Animations : chaque groupe compressé doit être consommé au bit près.
    std::map<std::string, Squelette> squelettes;
    std::map<std::string, int> anim;
    for (int passe = 0; passe < 2; passe++)
        for (auto& nom : ar.noms()) {
            Paquet p;
            if (!ar.charger(nom, p)) continue;
            for (auto& r : p.ressources) {
                Vue v = p.vue(r);
                if (passe == 0 && r.type == R_SQUELETTE) { Squelette s; if (s.lire(v)) squelettes.emplace(s.nom, s); }
                if (passe == 0 || r.type != R_ANIMATION) continue;
                auto q = squelettes.find(v.texte(0x4C, 0x20));
                Animation x;
                const bool bon = q != squelettes.end() && x.lire(v, q->second);
                anim[bon ? "animations lues" : "animations non lues (" + (q == squelettes.end() ? "sans squelette" : x.erreur) + ")"]++;
                if (bon) { anim["groupes compressés"] += x.groupes_lus; anim["groupes consommés exactement"] += x.groupes_exacts; anim["images"] += x.images; }
            }
        }
    std::printf("%-34s %zu\n", "squelettes", squelettes.size());
    for (auto& b : anim) std::printf("%-34s %d\n", b.first.c_str(), b.second);
}
