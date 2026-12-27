// Enregistre les écrans du jeu (titre, menus, carte) sans fenêtre : sm2_ecrans AMALGA.PAK DOSSIER
// Les images et les fichiers de réglages et de parties vont dans DOSSIER.
#include "../plateformes/commun/gl.hpp"
#include "../plateformes/commun/menus.hpp"
#include <GL/osmesa.h>
#include <cstdio>
#include <cstring>

using namespace sm2;

int main(int n, char** a) {
    if (n < 3) { std::puts("sm2_ecrans AMALGA.PAK DOSSIER"); return 2; }
    constexpr int L = 960, H = 544;
    const std::string d = std::string(a[2]) + "/";
    std::vector<uint8_t> px(size_t(L) * H * 4);
    OSMesaContext c = OSMesaCreateContextExt(OSMESA_RGBA, 24, 0, 0, nullptr);
    if (!c || !OSMesaMakeCurrent(c, px.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    glViewport(0, 0, L, H);
    Archive ar;
    Monde monde;
    if (!ar.ouvrir(a[1]) || !monde.preparer(ar)) { std::puts("données illisibles"); return 1; }
    std::vector<Emprise> q;
    for (const std::string& s : ar.noms()) if (s.size() == 3 && s[0] >= 'A' && s[0] <= 'Z' && s[1] >= '0' && s[1] <= '9' && s[2] >= '0' && s[2] <= '9') q.push_back({s, 0, 0, 0, 0});
    Menus m(d);
    const bool tout = m.preparer(a[1], ar, &monde, q);
    std::printf("images et panneaux : %s, %u quartiers\n", tout ? "tous lus" : "INCOMPLETS", unsigned(q.size()));
    EntetePartie ici;
    ici.ou = {80, 0, -144}; ici.heure = 14.5f; ici.pose = true;
    int num = 0;
    auto image = [&](const char* nom) {
        glDisable(GL_FOG);
        glClearColor(0.45f, 0.5f, 0.45f, 1);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        m.dessiner(ici.ou, 0.6f, {{{300, 0, 100}, {255, 205, 40, 255}, false}}, L, H);
        glFinish();
        char s[300];
        std::snprintf(s, sizeof s, "%s%02d_%s.ppm", d.c_str(), num++, nom);
        FILE* f = std::fopen(s, "wb");
        if (!f) return;
        std::fprintf(f, "P6\n%d %d\n255\n", L, H);
        for (int y = H - 1; y >= 0; y--) for (int x = 0; x < L; x++) std::fwrite(&px[size_t(y * L + x) * 4], 1, 3, f);
        std::fclose(f);
        std::printf("%s : page %d, %d appels\n", nom, int(m.ecrans.page()), m.appels());
    };
    auto presser = [&](uint32_t b) { m.avancer({}, 0.02f, ici, nullptr); Entrees e; e.boutons = b; const Demande r = m.avancer(e, 0.02f, ici, nullptr); m.avancer({}, 0.02f, ici, nullptr); return r; };
    monde.points = 12450; m.temps = 7533;
    m.garder(1, ici);
    monde.points = 830; m.temps = 912; m.garder(0, ici);
    m.demarrer();
    m.avancer({}, 1, ici, nullptr); image("legal");
    presser(B_VALIDER); image("titre");
    presser(B_START); image("principal");
    presser(B_BAS); presser(B_BAS); presser(B_VALIDER); presser(B_BAS); image("charger");
    m.ecrans.fermer();
    monde.consigne = "FAIS LE TOUR DU QUARTIER ET ARRETE LES VOLEURS AVANT QU'ILS NE S'ENFUIENT AVEC LE SAC";
    m.pause(ici, "AVENUE", "14 H 30", false); image("pause");
    presser(B_R);
    for (int i = 0; i < 140; i++) m.avancer({}, 0, ici, nullptr);
    image("carte");
    Entrees e; e.zoom = -1;
    for (int i = 0; i < 40; i++) m.avancer(e, 0.03f, ici, nullptr);
    image("carte_loin");
    presser(B_R); m.ecrans.infos.objectifs.insert(m.ecrans.infos.objectifs.end(), {"VISITER LE MAGASIN", "ARRETER 3 DELITS", "GAGNER 1000 POINTS"}); m.ecrans.infos.faits = {false, true, true, false}; image("missions");
    presser(B_R); image("statut");
    presser(B_R); presser(B_BAS); image("options");
    presser(B_R); image("sauver");
    presser(B_VALIDER); image("question");
    presser(B_GAUCHE); presser(B_VALIDER); image("message");
    m.ecrans.fermer();                         // le magasin au chapitre 8, avec quelques achats
    monde.commencer_histoire(ar);
    const float liste = 7;
    std::memcpy(&monde.machine.partage(1)[0xD88], &liste, 4);
    monde.poser_taches();
    monde.points = 2150;
    m.magasin(); image("magasin");
    presser(B_VALIDER); image("magasin_question");
    presser(B_GAUCHE); presser(B_VALIDER);
    for (int i = 0; i < 7; i++) presser(B_BAS);
    image("magasin_achete");
    for (int i = 0; i < 9; i++) presser(B_BAS);
    image("magasin_suite");
    presser(B_VALIDER); presser(B_RETOUR);
    std::printf("magasin ferme : %d\n", !m.ouvert());
    return 0;
}
