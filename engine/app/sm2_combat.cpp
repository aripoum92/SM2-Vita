// Banc d'images du combat : décor inventé, mannequins en bâtons à nos couleurs, vraie logique (combat.cpp).
//   sm2_combat AMALGA.PAK dossier images_par_s "n:0.5 f:0.1 n:0.2 e:0.1" [nombre d'adversaires]
// Le disque ne sert qu'aux mouvements et aux repères de coup : aucun modèle ni texture du jeu n'est dessiné.
// Lettres : a r g d manche, f frapper, e esquiver, l toile, s saut, n rien.
#include "../plateformes/commun/combat_rendu.hpp"
#include <GL/osmesa.h>
#include <cstdlib>
#include <sstream>

using namespace sm2;

static void bloc(Quartier& q, Solide& s, V3 a, V3 b, int gris, int bleu) {
    Lot l;
    auto face = [&](V3 p, V3 u, V3 v, float k) {
        const uint16_t d = uint16_t(l.sommets.size());
        const uint8_t c[4] = {uint8_t(float(gris) * k), uint8_t(float(gris) * k), uint8_t(float(bleu) * k), 255};
        for (V3 x : {p, p + u, p + v, p + u + v}) l.sommets.push_back({x.x, x.y, x.z, 0, 0, {c[0], c[1], c[2], c[3]}});
        for (int i : {0, 1, 2, 2, 1, 3, 0, 2, 1, 2, 3, 1}) l.indices.push_back(uint16_t(d + i));
        s.ajouter(p, p + u, p + v); s.ajouter(p + v, p + u, p + u + v);
    };
    const V3 e = b - a, x{e.x, 0, 0}, y{0, e.y, 0}, z{0, 0, e.z};
    face(a + y, x, z, 1); face(a, x, y, 0.8f); face(a + z, x, y, 0.8f); face(a, z, y, 0.65f); face(a + x, z, y, 0.65f);
    for (const SommetRendu& p : l.sommets) q.boite.ajouter({p.x, p.y, p.z});
    q.lots.push_back(l);
}

// Un bâton par os, une boule faite de trois traits pour la tête.
static void mannequin(Rendu& r, const Squelette& s, const std::vector<M4>& os, const M4& place, const uint8_t c[4]) {
    auto lieu = [&](size_t i) { return place.point({os[i].m[3][0], os[i].m[3][1], os[i].m[3][2]}); };
    for (size_t i = 0; i < s.os.size() && i < os.size(); i++) {
        const std::string& n = s.os[i].nom;
        if (n.find("finger") != std::string::npos || n.find("pivot") != std::string::npos || n.find("root") != std::string::npos || n.find("camera") != std::string::npos) continue;
        const int p = s.os[i].parent;
        if (p >= 0) r.trait(lieu(size_t(p)), lieu(i), n.find("spine") != std::string::npos ? 0.2f : 0.1f, c);
        if (n.find("head") != std::string::npos) { const V3 h = lieu(i); r.trait(h - V3{0, 0.02f, 0}, h + V3{0, 0.22f, 0}, 0.2f, c); }
    }
}

int main(int n, char** a) {
    if (n < 5) { std::puts("sm2_combat AMALGA.PAK dossier images_par_s \"commandes\" [nombre]"); return 2; }
    const int L = 640, H = 400;
    Octets tampon(size_t(L) * size_t(H) * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    OSMesaContext ctx = OSMesaCreateContextAttribs(att, nullptr);
    if (!ctx || !OSMesaMakeCurrent(ctx, tampon.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    Archive arc;
    if (!arc.ouvrir(a[1])) { std::puts(arc.erreur().c_str()); return 1; }
    Personnage heros;
    if (!heros.charger(arc, "SPIDERMAN", "SPIDERMAN", "spiderman")) return 1;
    heros.prendre_animations(arc, "CITY", animations_du_joueur());
    Combat c;
    if (!c.preparer(arc, heros)) { std::puts("adversaires illisibles"); return 1; }
    c.rencontres = false;

    Rendu r;
    r.preparer();
    Texte texte;
    texte.preparer();
    Quartier q;
    q.nom = "DECOR";
    auto solide = std::make_shared<Solide>();
    bloc(q, *solide, {-40, -1, -40}, {40, 0, 40}, 95, 100);
    bloc(q, *solide, {-40, 0, 9}, {40, 0.15f, 14}, 130, 130);                    // trottoir
    bloc(q, *solide, {-40, 0, 14}, {40, 9, 20}, 120, 150);
    bloc(q, *solide, {-12, 0, -40}, {-10, 6, -12}, 120, 140);
    solide->ranger();
    q.solide = solide;
    r.ajouter(q);
    Terrain t;
    t.poser(q);

    Joueur j;
    Animateur an;
    an.preparer(heros);
    j.placer({0, 0.02f, 0}, 0);
    c.placer_groupe({0, 0, 5}, n > 5 ? std::atoi(a[5]) : 3, t);
    const float DT = 1 / 60.f, CAP = 0.55f;                                      // caméra fixe, de trois quarts
    const int par_image = std::max(1, int(60 / std::atof(a[3]) + 0.5));
    const uint8_t bleu[4] = {40, 190, 200, 255};
    static const uint8_t COULEURS[9][4] = {{170, 170, 170, 255}, {225, 225, 225, 255}, {240, 150, 40, 255}, {220, 70, 70, 255}, {200, 60, 160, 255},
                                           {120, 80, 160, 255}, {150, 130, 220, 255}, {60, 60, 60, 255}, {235, 235, 120, 255}};
    static const char* const ETATS[9] = {"GUETTE", "APPROCHE", "FRAPPE", "TOUCHE", "PROJETE", "A TERRE", "SE RELEVE", "HORS COMBAT", "ENGLUE"};
    std::vector<M4> os;
    std::istringstream suite(a[4]);
    std::string mot;
    int pas = 0, images = 0;
    while (suite >> mot) {
        const float duree = float(std::atof(mot.c_str() + mot.find(':') + 1));
        Manette m;
        for (char x : mot.substr(0, mot.find(':'))) {
            m.y += x == 'a' ? 1.f : x == 'r' ? -1.f : 0.f;
            m.x += x == 'd' ? 1.f : x == 'g' ? -1.f : 0.f;
            m.frappe |= x == 'f'; m.esquive |= x == 'e'; m.lacher |= x == 'l'; m.saut |= x == 's';
        }
        for (int i = 0; i < int(duree * 60 + 0.5f); i++, pas++) {
            c.avancer(j, m, t, 0, DT);
            j.avancer(m, t, 0, DT);
            j.animer(an, DT);
            Camera k;
            const V3 vise = j.pieds + V3{0, 1, 1.5f};
            k.cap = CAP; k.pente = -0.22f; k.champ = 50; k.proche = 0.2f; k.loin = 200;
            k.oeil = vise - k.avant() * 8;
            c.habiller(k.oeil, k.avant(), Lumiere(), DT);
            if (pas % par_image) continue;
            const M4 place = j.place(heros.squelette, an.trame());
            heros.squelette.poser(an.trame().data(), os);
            mannequin(r, heros.squelette, os, place, bleu);
            r.disque(j.pieds + V3{0, 0.03f, 0}, {0, 1, 0}, 0.55f, 120);
            for (Adversaire& b : c.groupe) {
                if (b.visible) mannequin(r, c.personnage(b)->squelette, c.corps(b)->os, b.repere, COULEURS[b.etat]);
                b.corps = -1 - b.corps;    // montrer() ne dessine alors que nos repères
            }
            montrer(r, c, j.pieds);
            for (Adversaire& b : c.groupe) b.corps = -1 - b.corps;
            r.image(k, L, H);
            texte.debut(L, H);
            jauge(texte, c, j.pieds, L);
            const float blanc[4] = {1, 1, 1, 1};
            char s[64];
            std::snprintf(s, sizeof s, "%.2f S", float(pas) * DT);
            texte.ecrire(8, 8, 2, s, blanc);
            float y = 28;
            for (const Adversaire& b : c.groupe) { std::snprintf(s, sizeof s, "%s %.0f", ETATS[b.etat], b.sante); texte.ecrire(8, y, 1.6f, s, blanc); y += 14; }
            texte.fin();
            glFinish();
            char nom[256];
            std::snprintf(nom, sizeof nom, "%s/c%04d.ppm", a[2], images++);
            FILE* f = std::fopen(nom, "wb");
            if (!f) return 1;
            std::fprintf(f, "P6 %d %d 255\n", L, H);
            for (int v = H - 1; v >= 0; v--) for (int x = 0; x < L; x++) std::fwrite(&tampon[(size_t(v) * size_t(L) + size_t(x)) * 4], 1, 3, f);
            std::fclose(f);
        }
        std::printf("%-8s %5.2f s  etat %d  sante %.0f  restants %d  portes %d recus %d esquives %d\n", mot.c_str(), float(pas) * DT, int(j.etat), c.sante, c.restants(), c.coups_portes, c.coups_recus, c.esquives);
    }
}
