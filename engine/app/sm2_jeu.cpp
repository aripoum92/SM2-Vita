// Joue une suite de commandes sans écran et enregistre des images (OSMesa) : c'est le banc d'essai du joueur.
//   sm2_jeu AMALGA.PAK dossier x z cap images_par_s "a:1 ac:2 acs:0.3 act:5"
// HEURE=17.75 change l'heure.
// Avec deux arguments de plus (SONS.PAK sortie.wav), enregistre aussi ce qu'on entendrait.
// Lettres : a avance, r recule, g gauche, d droite, c course, s saut, t toile, l lâcher ou engluer, f frapper, e esquiver,
// i touche carré brève (marqueurs), b place un groupe d'adversaires à 6 m devant, n rien.
#include "../core/bruiteur.hpp"
#include "../core/combat.hpp"
#include "../core/costume.hpp"
#include "../plateformes/commun/combat_rendu.hpp"
#include "../plateformes/commun/jauges_rendu.hpp"
#include "../plateformes/commun/projection_rendu.hpp"
#include "../plateformes/commun/monde_rendu.hpp"
#include "../plateformes/commun/rendu.hpp"
#include <cstring>
#include <GL/osmesa.h>
#include <cstdio>
#include <cstdlib>
#include <sstream>

using namespace sm2;

int main(int n, char** a) {
    if (n < 8) { std::puts("sm2_jeu AMALGA.PAK dossier x z cap images_par_s \"commandes\" [largeur hauteur [SONS.PAK sortie.wav]]"); return 2; }
    const int L = n > 9 ? std::atoi(a[8]) : 960, H = n > 9 ? std::atoi(a[9]) : 544;
    Octets tampon(size_t(L) * size_t(H) * 4);
    int att[] = {OSMESA_FORMAT, OSMESA_RGBA, OSMESA_DEPTH_BITS, 24, OSMESA_PROFILE, OSMESA_COMPAT_PROFILE, 0};
    OSMesaContext ctx = OSMesaCreateContextAttribs(att, nullptr);
    if (!ctx || !OSMesaMakeCurrent(ctx, tampon.data(), GL_UNSIGNED_BYTE, L, H)) { std::puts("pas de contexte OpenGL"); return 1; }
    Ville v;
    if (!v.ouvrir(a[1])) { std::puts(v.erreur().c_str()); return 1; }
    Personnage heros;
    if (!heros.charger(v.archive, "SPIDERMAN", "SPIDERMAN", "spiderman")) { std::puts("personnage illisible"); return 1; }
    std::printf("%d animations sur %zu\n", heros.prendre_animations(v.archive, "CITY", animations_du_joueur()), animations_du_joueur().size());
    Combat combat;
    combat.rencontres = combat.preparer(v.archive, heros);
    Foule foule;
    foule.lumiere = v.lumiere;
    foule.preparer(v.archive);
    Monde monde;
    if (!monde.preparer(v.archive)) std::puts("scripts illisibles");
    monde.combat = &combat;
    monde.foule = &foule;
    monde.commencer_histoire(v.archive);
    monde.joue_scenes = true;
    Projection projection;
    Costume costume;
    monde.delits_actifs = false;                          // seulement sur demande : DELIT=SH_BALLOON_00
    std::vector<Emprise> emprises = lire_emprises(v, "/tmp/quartiers.txt");
    Rendu r;
    r.preparer();
    Texte texte;
    JaugesRendu jauges;
    Carte carte;
    CarteRendu mini;
    mini.preparer();
    std::vector<ReperCarte> plan;
    r.masquer = !std::getenv("SANS_MASQUE");               // pour comparer deux images
    texte.preparer();
    if (!jauges.preparer(v.archive)) std::printf("affichage du jeu incomplet\n");
    police_du_jeu(v.archive, texte, mini);
    Texte titres;
    titres.preparer();
    police_des_titres(v.archive, titres);
    Terrain t;
    Ciel ciel;
    if (ciel.charger(v)) { if (std::getenv("HEURE")) ciel.regler(float(std::atof(std::getenv("HEURE")))); v.lumiere = ciel.lumiere; r.ciel(ciel); }
    monde.lumiere = v.lumiere;
    Quartier hz;
    if (v.charger_horizon(hz)) { r.ajouter(hz); t.poser(hz); }
    Visite vis;
    vis.salles = lire_salles(v, "/tmp/salles.txt");
    vis.voulues = &monde.salles_voulues;
    Joueur j;
    Suivi cam;
    Animateur an;
    an.preparer(heros);
    monde.terrain = &t;
    const float cap = float(std::atof(a[5])) * 0.01745329f;
    j.placer({float(std::atof(a[3])), 60, float(std::atof(a[4]))}, cap);
    cam.placer(cap);
    auto charger = [&] {
        vis.oeil = projection.etat() == Projection::PRETE ? projection.vision().oeil : j.pieds;
        std::string nom;
        bool detail;
        for (const std::string& q : vis.a_retirer(emprises)) { r.retirer(q); t.retirer(q); monde.retirer(q); vis.presents.erase(q); }
        while (vis.prochain(emprises, nom, detail)) {
            Quartier q;
            if (v.charger(nom, detail, q)) { r.ajouter(q); t.poser(q); monde.poser(q); carte.poser(q.plan); }
            vis.presents[nom] = detail;
        }
    };
    charger();
    Impact sol;
    if (t.collision.rayon({j.pieds.x, 500, j.pieds.z}, {0, -1, 0}, 510, sol)) j.placer(sol.point, cap);
    std::printf("départ %.1f %.1f %.1f ; %zu Ko de collisions\n", j.pieds.x, j.pieds.y, j.pieds.z, t.collision.octets() / 1024);

    PaquetSons sons;
    Melangeur melangeur(sons);
    Bruiteur bruiteur(sons, melangeur);
    std::vector<int16_t> piste;
    const bool sonore = n > 11 && sons.ouvrir(a[10]);
    if (sonore) std::printf("%zu sons, %zu Ko gardés en mémoire\n", sons.nombre(), bruiteur.preparer(heros) / 1024);
    if (sonore) monde.bruiteur = &bruiteur;

    const float DT = 1 / 60.f;
    const int par_image = std::max(1, int(60 / std::atof(a[6]) + 0.5));
    int images = 0, pas = 0, victoires = 0;
    std::istringstream suite(a[7]);
    std::string mot;
    static const char* const NOMS[] = {"SOL", "AIR", "MUR", "FIL", "COMBAT"};
    while (suite >> mot) {
        const std::string touches = mot.substr(0, mot.find(':'));
        const float duree = float(std::atof(mot.c_str() + mot.find(':') + 1));
        Manette m;
        for (char c : touches) {
            if (c == 'a') m.y = 1;
            if (c == 'r') m.y = -1;
            if (c == 'g') m.x = -1;
            if (c == 'd') m.x = 1;
            if (c == 'c') m.course = true;
            if (c == 's') m.saut = true;
            if (c == 't') m.toile = true;
            if (c == 'l') m.lacher = true;
            if (c == 'f') m.frappe = true;
            if (c == 'e') m.esquive = true;
            if (c == 'h') m.reflexes = true;
            if (c == 'i') m.frappe = true;
            if (c == 'b') combat.placer_groupe(j.pieds + j.avant * 6, 4, t);
        }
        for (int i = 0; i < int(duree * 60 + 0.5f); i++, pas++) {
            if (std::getenv("HISTOIRE")) {              // une vraie partie : l'histoire s'enchaîne, les délits aussi
                static std::string dit;
                if (!pas) {
                    monde.histoire_active = monde.delits_actifs = true;
                    const float n = float(std::atoi(std::getenv("HISTOIRE")));      // numéro de la première mission
                    std::memcpy(&monde.machine.partage(1)[0xD6C], &n, 4);
                }
                if (pas == 30 && std::getenv("LANCE")) monde.lancer_histoire(std::atoi(std::getenv("HISTOIRE")));       // sans attendre la liste de tâches
                combat.rencontres = false;
                j.facile = monde.balancement_facile = std::getenv("FACILE") != nullptr;
                const std::string x = "mission " + std::to_string(monde.prochaine_mission()) + (monde.en_mission() ? " en cours" : "") + (monde.delit_en_cours() ? ", délit" : "") + (monde.scene.empty() ? "" : ", scène " + monde.scene) + " | " + monde.annonce + " | " + monde.consigne + " | " + monde.invite + " | " + monde.conseil + (monde.bulle.empty() ? "" : " | " + monde.bulle);
                if (std::getenv("VOITURE") && pas % 240 == 0) for (const auto& q : monde.vehicules.liste()) if (!q.second->modele.compare(0, 9, "V_MISSION")) std::printf("   voiture %.0f s (%.1f %.2f %.1f) %.1f m/s, ordre %d, but (%.0f %.0f), a %.0f m\n", pas / 60.0, q.second->p.x, q.second->p.y, q.second->p.z, q.second->v, int(q.second->ordre), q.second->but.x, q.second->but.z, double(std::hypot(q.second->p.x - j.pieds.x, q.second->p.z - j.pieds.z)));
                if (x != dit) std::printf("%7.1f s (%.0f, %.0f, %.0f) %s\n", pas / 60.0, j.pieds.x, j.pieds.y, j.pieds.z, x.c_str());
                dit = x;
                if (monde.magasin.demande) { std::printf("%7.1f s : le comptoir s'ouvre\n", pas / 60.0); monde.magasin.demande = false; }
            }
            for (const char* saut : {"SAUT", "SAUT2"})
            if (float quand = 0, x = 0, y = 0, z = 0, vers = 0; std::getenv(saut) && std::sscanf(std::getenv(saut), "%f,%f,%f,%f,%f", &quand, &x, &y, &z, &vers) == 5 && pas == int(quand * 60)) {
                j.placer({x, y, z}, vers * 0.01745f); cam.placer(vers * 0.01745f); vis.oeil = j.pieds; charger();
            }
            if (std::getenv("TRICHE") && (pas / 60) % 3 == 2) { Joueur f = j; f.etat = Joueur::FIL; monde.observer(f); } else monde.observer(j);         // TRICHE : comme s'il se balançait
            while (monde.coulisses.etape(v.archive)) monde.coulisses.relever();
            if (pas == 60 && std::getenv("DELIT")) std::printf("délit demandé : %d\n", monde.lancer_delit(std::getenv("DELIT"), j.pieds));
            if (pas == 30 && std::getenv("MISSION")) std::printf("mission demandée : %d\n", monde.lancer_histoire(std::atoi(std::getenv("MISSION"))));
            if (monde.transport) { j.placer(monde.transport_ou, cam.cap); vis.oeil = j.pieds; charger(); monde.transport = false; }
            if (!monde.scene.empty()) {
                if (projection.etat() == Projection::LIBRE) projection.demander({monde.scene, monde.plans_scene, monde.distribution(), monde.paquet_mission(), v.lumiere});
                if (projection.etape(v.archive)) { std::printf("scène %s : %s, %.1f s\n", monde.scene.c_str(), projection.etat() == Projection::PRETE ? "prête" : "ILLISIBLE", double(projection.duree())); }
                if (!projection.avancer(DT, v.lumiere)) { std::vector<Monde::Tenu> tenus; for (const auto& q : projection.places()) tenus.push_back({q.nom, q.pieds, q.avant}); monde.ranger_roles(tenus); projection.arreter(); ranger_scene(r); monde.scene.clear(); if (monde.heros_place) { monde.heros_place = false; j.placer(monde.heros_pieds + V3{0, 0.05f, 0}, std::atan2(monde.heros_avant.x, monde.heros_avant.z)); } }
                else if (std::getenv("CAMERA")) {
                    static V3 o;
                    const V3 e = projection.vision().oeil, d{e.x - o.x, e.y - o.y, e.z - o.z};
                    const bool coupe = std::fabs(d.x) + std::fabs(d.y) + std::fabs(d.z) > 15;
                    if (coupe || int(projection.temps() / 3) != int((projection.temps() - DT) / 3)) std::printf("   camera %5.1f s (%.0f, %.0f, %.0f)%s\n", projection.temps(), e.x, e.y, e.z, coupe ? " COUPE" : "");
                    o = e;
                }
            }
            monde.sante = combat.sante;
            if (pas % 60 == 0) monde.delits(j.pieds, 170, combat.lieux);
            if (combat.victoires != victoires) { victoires = combat.victoires; monde.recompenser(100); }
            if (monde.defi_en_cours()) combat.rencontres = false;
            if (monde.avancer(j.pieds, m.frappe && i < 1, DT)) m.frappe = false;       // un marqueur a pris le bouton
            if (monde.magasin.demande) {                    // sans écran ici : le premier article qu'on peut payer
                monde.magasin.demande = false;
                for (int k : monde.magasin.au_comptoir()) if (monde.magasin.achetable(k)) { monde.magasin.acheter(k); std::printf("acheté : %s, reste %d points\n", monde.texte(monde.magasin.articles()[size_t(k)].nom).c_str(), monde.points); break; }
            }
            if (monde.fige || monde.bandeau.chapitre) m = Manette();
            j.permis = monde.permis();
            monde.appliquer_murs(t);
            m = j.permise(m);
            float cap_marche = cam.cap;
            monde.mener_heros(j, m, cap_marche);
            if (costume.gestes_prets(heros)) an.preparer(heros);
            if (costume.vouloir(monde.costume)) r.oublier_tout("HEROS");
            costume.etape(v.archive);
            monde.tenir(j, m, cam.cap);
            combat.avancer(j, m, t, cam.cap, DT);
            j.avancer(m, t, cap_marche, DT * monde.ralenti());
            monde.accrocher(j);
            cam.recul = monde.recul;
            cam.avancer(j, m, t, DT);
            j.animer(an, DT);
            monde.geste_joue(j, an.fini());
            if (sonore) {
                bruiteur.avancer(j, an, cam.oeil, cam.cap, endroit(emprises, j.pieds), DT);
                bruiteur.combat(combat, j);
                while (melangeur.alimenter()) {}
                piste.resize(piste.size() + 1600);
                melangeur.melanger(&piste[piste.size() - 1600], 800);
            }
            combat.habiller(cam.oeil, V3{std::sin(cam.cap), 0, std::cos(cam.cap)}, v.lumiere, DT);
            if (pas % 30 == 0) charger();
            foule.avancer(j.pieds, cam.oeil, cam.cap, t, DT);
            monde.vehicules.publier(t, &foule);
            if (pas % par_image) continue;
            const M4 place = j.place(heros.squelette, an.trame());
            Personnage& tenue = costume.sur(heros);
            tenue.habiller(an.trame().data(), place, v.lumiere);
            Boite b;
            b.ajouter(j.pieds - V3{3, 3, 3}); b.ajouter(j.pieds + V3{3, 3, 3});
            if (cam.trop_pres()) { b = Boite(); b.ajouter({0, -90000, 0}); }
            r.mobile("HEROS", tenue.lots, tenue.images, b);
            r.effets(j, tenue, place, t);
            for (int k = 0; k < 2; k++) {
                const int o = heros.squelette.trouver(k ? "bip01 r hand" : "bip01 l hand");
                if (o >= 0) monde.mains[k] = place.point({tenue.os[size_t(o)].m[3][0], tenue.os[size_t(o)].m[3][1], tenue.os[size_t(o)].m[3][2]});
            }
            montrer(r, combat, j.pieds);
            r.foule(foule);
            monde.scene_a_l_image = projection.etat() == Projection::PRETE;
            Camera c;
            c.oeil = cam.oeil; c.cap = cam.cap; c.pente = cam.pente; c.champ = cam.champ; c.proche = 0.25f;
            if (monde.bandeau.chapitre && j.etat == Joueur::SOL) camera_de_chapitre(c, j, t, monde.bandeau.t);
            const bool en_scene = projection.etat() == Projection::PRETE, bandeau = monde.bandeau.chapitre;
            if (en_scene) { c = camera_de(projection, float(L) / float(H)); montrer(r, projection); r.oublier("HEROS"); }
            montrer(r, monde, c);
            if (monde.histoire_active) {                   // le jour passe comme sur la console
                const float h = monde.heure / 3600, ecart = std::fabs(std::remainder(h - ciel.heure(), 24.f));
                if ((monde.jour_file() ? ecart > 0.04f : ecart > 0.25f || ciel.ecart(h) > 0.025f) && !r.a_repeindre()) { ciel.regler(h); foule.lumiere = v.lumiere = ciel.lumiere; monde.changer_lumiere(ciel.lumiere); r.ciel(ciel); r.eclairer(ciel.lumiere, ecart > 1); }
                r.repeindre(monde.jour_file() ? 100000 : 6000);
            }
            r.temps = float(pas) * DT;
            r.image(c, L, H);
            reperes(monde, combat, mini.portee, plan);
            if (!en_scene && !bandeau) mini.dessiner(carte, j.pieds, std::atan2(j.avant.x, j.avant.z), cam.cap, plan, L, H);
            if (!en_scene) { jauges.observer(monde, combat, j, 1 / 30.f); jauges.reperer(monde, combat, c, t.collision, L, H); jauges.dessiner(L, H); }
            if (bandeau) { titres.debut(L, H); titre_de_chapitre(titres, monde, L, H); titres.fin(); }
            texte.debut(L, H);
            if (monde.voile > 0 && !en_scene) { const float noir[4] = {0, 0, 0, monde.voile}; texte.panneau(0, 0, float(L), float(H), noir); }
            if (!en_scene && !bandeau && !monde.defi_en_cours()) jauge(texte, combat, j.pieds, L, jauges.pret());
            if (!bandeau) messages(texte, monde, j.pieds, cam.cap, L, H, jauges.pret());
            texte.fin();
            glFinish();
            char nom[256];
            std::snprintf(nom, sizeof nom, "%s/i%04d.ppm", a[2], images++);
            FILE* f = std::fopen(nom, "wb");
            if (!f) return 1;
            std::fprintf(f, "P6 %d %d 255\n", L, H);
            std::vector<uint8_t> ligne(size_t(L) * 3);
            for (int y = H - 1; y >= 0; y--) {
                for (int x = 0; x < L; x++) for (int k = 0; k < 3; k++) ligne[size_t(x * 3 + k)] = tampon[(size_t(y) * size_t(L) + size_t(x)) * 4 + size_t(k)];
                std::fwrite(ligne.data(), 1, ligne.size(), f);
            }
            std::fclose(f);
        }
        std::printf("defi %d (%.2f s), points %d, gratte-ciel %d, bouées %d, secrets %d ; %zu entités, %zu scripts\n", monde.defi(), double(monde.chrono.t), monde.points, monde.jetons(Monde::GRATTE_CIEL), monde.jetons(Monde::BOUEE), monde.jetons(Monde::SECRET), monde.nombre_entites(), monde.scripts_actifs());
        if (std::getenv("HISTOIRE") && monde.en_mission()) for (const std::string& x : monde.machine.attentes(monde.mission().c_str())) std::printf("  attend %s\n", x.c_str());
        if (!monde.invite.empty() || monde.bulle_reste > 0) std::printf("invite [%s] texte [%s]\n", monde.invite.c_str(), monde.bulle_reste > 0 ? monde.bulle.c_str() : "");
        if (monde.delit_en_cours()) {
            std::printf("délit %s, consigne [%s], réussis %d, fautes %u %s\n", monde.delit().c_str(), monde.consigne.c_str(), monde.reussis, monde.machine.fautes, monde.machine.derniere_faute.c_str());
            for (const auto& p : monde.pois()) std::printf("  plan : %.1f %.1f %.1f icône %d\n", p.ou.x, p.ou.y, p.ou.z, p.icone);
            for (const auto& e : monde.liste()) if (e.modele.compare(0, 4, "KID_") == 0 || e.modele.compare(0, 5, "THUG_") == 0 || e.modele == "ITM_BALLOONA") std::printf("  %s %s %.1f %.1f %.1f\n", e.nom.c_str(), e.modele.c_str(), e.ou.x, e.ou.y, e.ou.z);
        }
        std::printf("%-8s %s  pieds %.1f %.1f %.1f  vitesse %.1f %.1f %.1f  image %d\n", mot.c_str(), NOMS[j.etat], j.pieds.x, j.pieds.y, j.pieds.z, j.vitesse.x, j.vitesse.y, j.vitesse.z, images - 1);
    }
    if (sonore) {
        FILE* f = std::fopen(a[11], "wb");
        if (!f) return 1;
        const uint32_t o = uint32_t(piste.size() * 2), h[11] = {0x46464952, o + 36, 0x45564157, 0x20746D66, 16, 0x00020001, 48000, 192000, 0x00100004, 0x61746164, o};
        std::fwrite(h, 4, 11, f);
        std::fwrite(piste.data(), 2, piste.size(), f);
        std::fclose(f);
        std::printf("%s : %.1f s, %d manque(s)\n", a[11], double(piste.size()) / 96000, melangeur.manques.load());
    }
}
