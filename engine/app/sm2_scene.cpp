// Joue une scène du disque sans écran et enregistre des images (OSMesa) : contrôle de la caméra et des acteurs.
//   sm2_scene AMALGA.PAK dossier PAQUET "PLAN_01 PLAN_02 ..." [pas_en_secondes [début [fin]]]
// Sans pas, une image toutes les secondes. HEURE=17.75 change l'heure ; SANS_VILLE=1 va plus vite ; LIEU=XB01 ajoute un intérieur ; L et H changent la taille.
#include "../core/ciel.hpp"
#include "../core/foule.hpp"
#include "../core/personnage.hpp"
#include "../core/scenes.hpp"
#include "../core/script.hpp"
#include "../core/visite.hpp"
#include "../plateformes/commun/rendu.hpp"
#include <GL/osmesa.h>
#include <cstdio>
#include <cstdlib>
#include <sstream>

using namespace sm2;

// Qui joue quoi : les scripts créent leurs personnages par 0.51 (modèle, nom), et la scène les retrouve par leur nom.
static void distribution(const Paquet& p, std::map<std::string, std::string>& qui) {
    for (const Ressource& r : p.ressources) {
        CodeScript s;
        if (r.type != R_SCRIPT || !s.lire(p.vue(r))) continue;
        for (const auto& o : s.objets)
            for (const auto& f : o.fonctions) {
                std::string avant, dernier;
                CodeScript::Instruction i;
                for (uint32_t q = f.debut, fin = f.debut + 2 * f.mots; q < fin && s.instruction(q, fin, i); q = i.suite) {
                    if (i.genre == 3 && i.a < s.textes.size()) { avant = dernier; dernier = s.textes[i.a]; }
                    if (i.op == 4 && i.a == 0 && i.b == 51 && !avant.empty()) qui[majuscules(dernier)] = majuscules(avant.substr(avant.find_last_of("\\/") + 1));
                }
            }
    }
}

int main(int n, char** a) {
    if (n < 5) { std::puts("sm2_scene AMALGA.PAK dossier PAQUET \"PLAN_01 PLAN_02 ...\" [pas [début [fin]]]"); return 2; }
    const int L = std::getenv("L") ? std::atoi(std::getenv("L")) : 960, H = std::getenv("H") ? std::atoi(std::getenv("H")) : 544;
    Octets tampon(size_t(L) * size_t(H) * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    OSMesaContext ctx = OSMesaCreateContextAttribs(att, nullptr);
    if (!ctx || !OSMesaMakeCurrent(ctx, tampon.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    Ville v;
    if (!v.ouvrir(a[1])) { std::puts(v.erreur().c_str()); return 1; }
    const std::string paquet = majuscules(a[3]);
    Paquet p, jeu, ville;
    if (!v.archive.charger(paquet, p) || !v.archive.charger("GAME", jeu) || !v.archive.charger("CITY", ville)) { std::puts(v.archive.erreur().c_str()); return 1; }
    std::vector<std::string> plans;
    std::istringstream liste(a[4]);
    for (std::string m; liste >> m;) plans.push_back(m);
    Scene s;
    if (!lire_scene({&p, &jeu, &ville}, plans, s)) { std::puts("scène illisible"); return 1; }
    std::printf("%zu plans lus sur %zu, %.2f s, %zu rôles, %zu sans squelette\n", s.plans.size(), plans.size(), double(s.duree), s.roles.size(), s.manques.size());

    // Les scripts d'une mission sont dans PK_STORY_nn, ses scènes parfois dans STORY_nn_...
    std::map<std::string, std::string> qui{{"HERO", "SPIDERMAN"}};
    distribution(p, qui);
    Paquet mission;
    const size_t o = paquet.find("STORY_");
    if (o != std::string::npos && v.archive.charger("PK_" + paquet.substr(o, 8), mission)) distribution(mission, qui);
    std::vector<std::unique_ptr<Personnage>> troupe;
    std::vector<std::unique_ptr<Marionnette>> objets;
    Paquet du_modele;
    for (const Scene::Role& r : s.roles) {
        const auto i = qui.find(r.nom);
        const std::string modele = i != qui.end() ? i->second : majuscules(r.squelette->nom);
        std::unique_ptr<Personnage> c;
        for (const std::string& m : {modele, majuscules(r.squelette->nom)})
            for (const std::string& ou : {paquet, "PK_" + paquet.substr(o == std::string::npos ? 0 : o, 8), modele, std::string("GAME"), std::string("CITY"), std::string("CITY_EXTRA_J")}) {
                if (c || !v.archive.existe(ou)) continue;
                c.reset(new Personnage);
                if (!c->charger(v.archive, ou, m, r.squelette->nom) || c->squelette.repos.size() != r.squelette->repos.size()) c.reset();
            }
        std::unique_ptr<Marionnette> b;
        if (!c) {
            b.reset(new Marionnette);
            std::vector<const Paquet*> l{&p, &mission, &jeu, &ville};
            Paquet autres[2];                                  // paquets communs à plusieurs missions
            for (int k = 0; k < 2; k++) if (v.archive.charger(k ? "CITY_EXTRA_B" : "CITY_EXTRA_J", autres[k])) l.push_back(&autres[k]);
            if (v.archive.existe(modele) && v.archive.charger(modele, du_modele)) l.push_back(&du_modele);
            if (!b->charger(l, modele, r.squelette, v.lumiere) && !b->charger(l, majuscules(r.squelette->nom), r.squelette, v.lumiere)) b.reset();
        }
        std::printf("  %-20s %-20s squelette %-16s ", r.nom.c_str(), modele.c_str(), r.squelette->nom.c_str());
        if (c) std::puts("personnage"); else if (b) std::printf("objet, %zu pièces, %d sans os\n", b->pieces.size(), b->sans_os); else std::puts("NON AFFICHÉ");
        troupe.push_back(std::move(c));
        objets.push_back(std::move(b));
    }

    std::vector<Emprise> emprises;
    Rendu r;
    r.preparer();
    Ciel ciel;
    if (ciel.charger(v)) { if (std::getenv("HEURE")) ciel.regler(float(std::atof(std::getenv("HEURE")))); v.lumiere = ciel.lumiere; r.ciel(ciel); }
    const bool avec_ville = !std::getenv("SANS_VILLE");
    if (avec_ville) {
        emprises = lire_emprises(v, "/tmp/quartiers.txt");
        Quartier hz;
        if (v.charger_horizon(hz)) r.ajouter(hz);
    }
    if (std::getenv("LIEU")) {
        std::istringstream l(std::getenv("LIEU"));
        for (std::string m; l >> m;) { Quartier q; if (v.charger(m, true, q)) { std::printf("%s : %zu lots\n", m.c_str(), q.lots.size()); r.ajouter(q); } else std::printf("%s illisible\n", m.c_str()); }
    }
    Visite vis;
    const float pas = n > 5 ? float(std::atof(a[5])) : 1, fin = n > 7 ? float(std::atof(a[7])) : s.duree;
    int images = 0;
    Scene::Instant i;
    for (float t = n > 6 ? float(std::atof(a[6])) : 0; t < fin && s.a(t, i); t += pas) {
        Camera c;
        c.oeil = i.vision.oeil;
        i.vision.angles(c.cap, c.pente, c.roulis);
        c.champ = i.vision.champ_vertical(float(L) / float(H)) * 57.29578f;
        c.proche = 0.1f;
        vis.oeil = c.oeil;
        std::string nom;
        bool detail;
        for (const std::string& q : vis.a_retirer(emprises)) { r.retirer(q); vis.presents.erase(q); }
        while (vis.prochain(emprises, nom, detail)) {
            Quartier q;
            if (v.charger(nom, detail, q)) r.ajouter(q);
            vis.presents[nom] = detail;
        }
        int la = 0;
        for (const Scene::Pose& x : i.poses) {
            Personnage* q = troupe[size_t(x.role)].get();
            const std::string cle = std::to_string(x.role);
            if (Marionnette* z = objets[size_t(x.role)].get()) {
                if (x.present) z->placer(x.trame.data(), x.place);
                for (size_t k = 0; k < z->pieces.size(); k++) {
                    const Marionnette::Piece& m = z->pieces[k];
                    Objet y;
                    y.nom = cle + "/" + std::to_string(k);
                    if (x.present) y.lots = &m.lots;
                    y.images = &z->images;
                    y.place = m.place;
                    const V3 ou{m.place.m[3][0], m.place.m[3][1], m.place.m[3][2]}, g{m.rayon, m.rayon, m.rayon};
                    y.boite.ajouter(ou - g); y.boite.ajouter(ou + g);
                    r.objet(y);
                }
                la += x.present;
                continue;
            }
            if (!q) continue;
            if (!x.present) { r.oublier(cle); continue; }
            q->habiller(x.trame.data(), x.place, v.lumiere);
            Boite b;
            const V3 ou{x.place.m[3][0], x.place.m[3][1], x.place.m[3][2]};
            b.ajouter(ou - V3{30, 30, 30}); b.ajouter(ou + V3{30, 30, 30});
            r.mobile(cle, q->lots, q->images, b);
            la++;
        }
        r.temps = t;
        r.image(c, L, H);
        glFinish();
        std::printf("i%04d t %.2f %s+%.2f oeil %.1f %.1f %.1f cap %.0f pente %.0f roulis %.0f champ %.0f, %d à l'image\n", images, double(t), s.plans[size_t(i.plan)].nom.c_str(), double(i.t),
                    double(c.oeil.x), double(c.oeil.y), double(c.oeil.z), double(c.cap * 57.3f), double(c.pente * 57.3f), double(c.roulis * 57.3f), double(i.vision.champ * 57.3f), la);
        char f_nom[256];
        std::snprintf(f_nom, sizeof f_nom, "%s/i%04d.ppm", a[2], images++);
        FILE* f = std::fopen(f_nom, "wb");
        if (!f) return 1;
        std::fprintf(f, "P6 %d %d 255\n", L, H);
        std::vector<uint8_t> ligne(size_t(L) * 3);
        for (int y = H - 1; y >= 0; y--) {
            for (int x = 0; x < L; x++) for (int k = 0; k < 3; k++) ligne[size_t(x * 3 + k)] = tampon[(size_t(y) * size_t(L) + size_t(x)) * 4 + size_t(k)];
            std::fwrite(ligne.data(), 1, ligne.size(), f);
        }
        std::fclose(f);
    }
}
