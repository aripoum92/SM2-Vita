// Écrans, réglages, parties gardées, panneaux et plan de la ville, sur des données fabriquées.
#include "../core/ecrans.hpp"
#include "../core/garde_robe.hpp"
#include "../core/panneaux.hpp"
#include "../core/plan.hpp"
#include <cstdlib>
#include <unistd.h>

static Octets lire_fichier(const std::string& c) {
    Octets o;
    if (FILE* f = std::fopen(c.c_str(), "rb")) { for (int k; (k = std::fgetc(f)) != EOF;) o.push_back(uint8_t(k)); std::fclose(f); }
    return o;
}
static void ecrire_fichier(const std::string& c, const Octets& o) {
    if (FILE* f = std::fopen(c.c_str(), "wb")) { std::fwrite(o.data(), 1, o.size(), f); std::fclose(f); }
}

static void ecrans_parties(const std::string& d) {
    Sauvegardes s(d);
    s.relire();
    verifier("aucune partie au départ", s.derniere() == -1 && s.entete(0).etat == EntetePartie::VIDE);
    EntetePartie e;
    e.points = 12450; e.chapitre = 3; e.heure = 14.5f; e.temps = 7533.25; e.date = 1766600000; e.pose = true; e.ou = {80, 1.5f, -144}; e.cap = 4.7f;
    Octets c(5000);
    for (size_t i = 0; i < c.size(); i++) c[i] = uint8_t(i * 7);
    verifier("partie gardée", s.garder(2, e, c) && s.derniere() == 2 && !s.garder(Sauvegardes::NOMBRE, e, c) && !s.garder(-1, e, c));
    e.points = 1;
    verifier("la plus récente se retrouve", s.garder(1, e, c) && s.derniere() == 1 && s.garder(2, e, c) && s.derniere() == 2);
    e.points = 777;
    s.garder(3, e, c);
    Sauvegardes r(d);
    r.relire();
    EntetePartie l;
    Octets lu;
    verifier("partie relue à l'identique", r.derniere() == 3 && r.charger(3, l, lu) && lu == c && l.points == 777 && l.chapitre == 3 && l.temps == 7533.25 && l.date == 1766600000 && l.heure == 14.5f && l.pose && l.ou.z == -144 && l.cap == 4.7f);
    // Un octet changé n'importe où, ou un fichier coupé : refusé, sans toucher aux autres.
    const Octets bon = lire_fichier(r.chemin(3));
    bool refus = bon.size() > 5000;
    for (size_t i = 0; i < bon.size(); i += i < 100 ? 1 : 97) {
        Octets x = bon;
        x[i] ^= 0x41;
        ecrire_fichier(r.chemin(3), x);
        refus = refus && !r.charger(3, l, lu) && l.etat == EntetePartie::ABIMEE;
        x = bon; x.resize(i);
        ecrire_fichier(r.chemin(3), x);
        refus = refus && !r.charger(3, l, lu);
    }
    verifier("partie abîmée ou coupée refusée", refus);
    r.relire();
    verifier("une partie abîmée est signalée, les autres restent", r.entete(3).etat == EntetePartie::ABIMEE && r.derniere() == 2);
    // Coupure de courant entre l'effacement et le renommage : le fichier neuf sert.
    std::remove(r.chemin(3).c_str());
    ecrire_fichier(r.chemin(3) + ".neuf", bon);
    verifier("coupure pendant le renommage : rien n'est perdu", r.charger(3, l, lu) && l.points == 777);
    verifier("effacer", r.effacer(3) && !r.charger(3, l, lu) && l.etat == EntetePartie::VIDE && r.effacer(1) && r.effacer(2));

    // L'ancienne partie unique.
    Octets v(256);
    for (size_t i = 0; i < v.size(); i++) v[i] = uint8_t(i ^ 90);
    uint32_t somme = 0;
    for (uint8_t o : v) somme = somme * 31 + o;
    Octets a;
    mettre32(a, 0, 0x31504D53); mettre32(a, 4, 256); mettre32(a, 8, 4321); mettre32(a, 12, somme);
    a.insert(a.end(), v.begin(), v.end());
    ecrire_fichier(d + "partie.bin", a);
    Sauvegardes n(d);
    n.relire();
    verifier("ancienne partie.bin reprise, et laissée en place", n.derniere() == Sauvegardes::AUTO && n.entete(0).points == 4321 && n.charger(0, l, lu) && lu == a && lire_fichier(d + "partie.bin") == a);
    a[40] ^= 1;
    ecrire_fichier(d + "partie.bin", a);
    n.effacer(0); n.relire();
    verifier("ancienne partie abîmée ignorée", n.derniere() == -1);
    std::remove((d + "partie.bin").c_str());

    Monde m;
    m.points = 99;
    const Octets e1 = emballer(m);
    m.points = 5;
    if (!m.machine.partage(1).empty()) m.machine.partage(1)[0] ^= 255;
    Octets faux = e1;
    if (faux.size() > 16) faux[16] ^= 1; else faux[4] ^= 1;
    verifier("variables du jeu : refus sans dégât, puis reprise", !deballer(m, faux) && m.points == 5 && deballer(m, e1) && m.points == 99 && emballer(m) == e1);
}

static void ecrans_menus() {
    Ecrans e;
    auto appui = [&](uint32_t b) { e.avancer({}, 0.02f); Entrees x; x.boutons = b; const Demande r = e.avancer(x, 0.02f); e.avancer({}, 0.02f); return r; };
    e.demarrer();
    verifier("avertissement d'abord", e.page() == Ecrans::LEGAL);
    Entrees croix;
    croix.boutons = B_VALIDER;
    e.avancer(croix, 0.1f);
    verifier("il ne se passe pas tout de suite", e.page() == Ecrans::LEGAL);
    for (int i = 0; i < 8; i++) e.avancer({}, 1);
    verifier("puis le titre", e.page() == Ecrans::TITRE);
    Demande d = Demande::RIEN;
    for (int i = 0; i < 60 && d == Demande::RIEN; i++) d = e.avancer({}, 1);
    verifier("film de démonstration après un moment sans rien toucher", d == Demande::DEMO);
    appui(B_START);
    verifier("menu principal ; sans partie, on commence sur Nouvelle partie", e.page() == Ecrans::PRINCIPAL && e.choix() == 0);
    appui(B_BAS);
    verifier("Charger est sauté quand il n'y a rien à charger", e.choix() == 2);
    appui(B_HAUT);
    verifier("nouvelle partie : le clavier d'abord", appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::NOM);
    for (int i = 0; i < 12; i++) appui(B_CARRE);
    verifier("un nom vide est refusé", appui(B_START) == Demande::RIEN && e.page() == Ecrans::NOM);
    appui(B_VALIDER); appui(B_DROITE); appui(B_VALIDER); appui(B_BAS); appui(B_VALIDER);
    appui(B_START);
    verifier("nom saisi lettre à lettre, puis le choix du balancement", e.nom_partie == "ABL" && e.page() == Ecrans::BALANCEMENT && e.choix() == 1);
    appui(B_GAUCHE);
    verifier("balancement normal, et la partie commence", appui(B_VALIDER) == Demande::NOUVELLE && e.jeu() && !e.reglages.balancement_facile);

    e.titre();
    e.parties[0].etat = e.parties[2].etat = EntetePartie::PRETE;
    e.parties[0].numero = 4; e.parties[2].numero = 9;
    e.parties[1].etat = EntetePartie::ABIMEE;
    appui(B_START);
    verifier("Continuer prend la plus récente", appui(B_VALIDER) == Demande::CHARGER && e.emplacement() == 2 && e.jeu());
    e.titre();
    appui(B_START); appui(B_BAS); appui(B_BAS); appui(B_VALIDER);
    verifier("choix de la partie à charger : la dernière jouée d'abord", e.page() == Ecrans::EMPLACEMENTS && e.choix() == 2);
    appui(B_BAS);
    verifier("une partie abîmée ou vide ne se choisit pas", e.choix() == 0 && appui(B_L) == Demande::RIEN && e.page() == Ecrans::EMPLACEMENTS);
    verifier("rond revient", appui(B_RETOUR) == Demande::RIEN && e.page() == Ecrans::PRINCIPAL);

    // Menu pause.
    e.infos.carte_x = 80; e.infos.carte_z = -144;
    e.pause();
    Entrees tenu;
    tenu.boutons = B_START;
    e.avancer(tenu, 0.02f);
    verifier("le Start qui ouvre la pause ne la referme pas", e.page() == Ecrans::PAUSE);
    e.avancer({}, 0.02f);
    tenu.boutons = B_BAS;
    e.avancer(tenu, 0.02f);
    const int un = e.choix();
    for (int i = 0; i < 60; i++) e.avancer(tenu, 1 / 60.f);
    verifier("croix tenue : la ligne avance toute seule", un == 1 && e.choix() >= 5 && e.choix() <= 8);
    e.pause();
    e.avancer({}, 0.02f);
    Entrees manche;
    manche.y = -1;
    e.avancer(manche, 0.02f);
    verifier("le manche vaut la croix", e.choix() == 1);
    e.pause();
    for (int i = 0; i < 6; i++) appui(B_R);
    verifier("six onglets, on revient au premier", e.page() == Ecrans::PAUSE);
    appui(B_L);
    verifier("onglet de gauche : sauvegarder, jamais sur l'automatique", e.page() == Ecrans::EMPLACEMENTS && e.choix() == 1);
    appui(B_BAS);
    verifier("écraser demande confirmation", appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::QUESTION && appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::EMPLACEMENTS && e.choix() == 2);
    appui(B_HAUT);
    appui(B_VALIDER); appui(B_GAUCHE);
    verifier("oui : on sauvegarde", appui(B_VALIDER) == Demande::SAUVER && e.emplacement() == 1);
    e.message("SAUVEGARDE REUSSIE", Ecrans::PAUSE);
    appui(B_VALIDER);
    verifier("message, puis retour au menu", e.page() == Ecrans::PAUSE);
    appui(B_L); appui(B_CARRE);
    verifier("carré : charger pendant une partie, avec confirmation", e.choix() == 2 && appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::QUESTION);
    appui(B_DROITE);
    verifier("partie chargée", appui(B_VALIDER) == Demande::CHARGER && e.emplacement() == 2 && e.jeu());
    e.pause();
    verifier("Start reprend le jeu", appui(B_START) == Demande::REPRENDRE && e.jeu());

    // Carte.
    e.pause();
    e.borner_carte(-500, -500, 500, 500);
    appui(B_R);
    Affiche a;
    e.composer(a);
    verifier("la carte s'ouvre sur le joueur", a.carte && a.carte_x == 80 && a.carte_z == -144 && a.panneaux.empty());
    Entrees est;
    est.x = 1; est.zoom = 1;
    for (int i = 0; i < 300; i++) e.avancer(est, 0.05f);
    e.composer(a);
    verifier("elle se déplace et grossit sans sortir de ses bornes", a.carte_x == 500 && a.carte_portee == 120);
    Entrees loin;
    loin.boutons = B_CARRE;
    for (int i = 0; i < 300; i++) e.avancer(loin, 0.05f);
    appui(B_SELECT);
    e.composer(a);
    verifier("vue de loin bornée, retour au joueur", a.carte_portee == 2600 && a.carte_x == 80);

    // Options.
    appui(B_RETOUR); appui(B_L); appui(B_L);
    verifier("options", e.page() == Ecrans::OPTIONS);
    verifier("musique baissée, l'appelant est prévenu", appui(B_GAUCHE) == Demande::REGLAGES && e.reglages.musique == 9);
    for (int i = 0; i < 15; i++) appui(B_GAUCHE);
    verifier("la jauge s'arrête à zéro", e.reglages.musique == 0);
    appui(B_BAS); appui(B_BAS); appui(B_VALIDER);
    verifier("cadence", e.reglages.cadence == 60);
    appui(B_BAS); appui(B_DROITE);
    verifier("vue inversée", e.reglages.inverser_haut_bas && !e.reglages.inverser_cotes);

    // Tous les écrans se composent, avec ou sans textes du disque, et restent dans le cadre.
    e.infos.objectifs.assign(14, std::string(300, 'A') + " \\n B");
    e.infos.faits = {true};
    e.infos.etat.assign(20, {"X", "1"});
    bool bon = true;
    for (int tour = 0; tour < 2; tour++) {
        e.pause();
        for (int i = 0; i < 6; i++) {
            appui(B_R);
            e.composer(a);
            bon = bon && a.libelles.size() > 3;
            for (const Affiche::Libelle& b : a.libelles) bon = bon && b.x >= 0 && b.x <= 640 && b.y > 20 && b.y < 460 && b.s.find("%d") == std::string::npos;
        }
        e.texte = [](int n) { return n % 3 ? "TEXTE " + std::to_string(n) : std::string(n % 2 ? "" : "%d SUR %d"); };
    }
    verifier("écrans composés dans le cadre", bon);
    verifier("durée", Ecrans::duree(7533.9) == "2:05:33" && Ecrans::duree(-4) == "0:00:00");
}

// Un carré de tissu posé à hauteur de poitrine : de quoi vérifier que la peinture couvre et reste dans l'image.
static void garde_robe(const std::string& d) {
    Morceau m;
    const float c[4][4] = {{-0.2f, 0.2f, 0, 0}, {0.2f, 0.2f, 1, 0}, {0.2f, -0.2f, 1, 1}, {-0.2f, -0.2f, 0, 1}};
    for (const auto& q : c) { Sommet s{}; s.p = {q[0], q[1], 0.1f}; s.n = {0, 0, 1}; s.u = q[2]; s.v = q[3]; m.sommets.push_back(s); }
    m.indices = {0, 1, 2, 0, 2, 3};
    verifier("le costume du disque ne se peint pas", !peindre_tenue(0, {m}, 32, 32) && !peindre_tenue(NB_PEINTES, {m}, 32, 32));
    std::vector<uint8_t> avant;
    for (int n = 1; n < NB_PEINTES; n++) {
        const auto im = peindre_tenue(n, {m}, 32, 64);
        bool plein = im && im->l == 32 && im->h == 64 && im->rgba.size() == 32 * 64 * 4;
        for (size_t i = 3; plein && i < im->rgba.size(); i += 4) plein = im->rgba[i] != 0;
        verifier("costume peint partout, différent du précédent", plein && im->rgba != avant);
        if (im) avant = im->rgba;
        verifier("costume nommé", *tenue(n).nom && *tenue(n).texte);
    }
    Image tissu;                                          // un rouge, un bleu, un noir et un blanc
    tissu.l = 4; tissu.h = 1; tissu.rgba = {176, 30, 36, 255, 34, 58, 122, 255, 12, 12, 14, 255, 240, 240, 240, 255};
    const auto teint = reteindre(NB_PEINTES, tissu);
    verifier("tenue reteinte : les couleurs changent, le noir et le blanc restent", teint && teint->rgba[1] > 80 && teint->rgba[4 + 1] > 70 && teint->rgba[8] < 16 && teint->rgba[12] == 240 && !reteindre(1, tissu));
    Reglages r;
    r.costume = 2;
    verifier("costume gardé", r.ecrire(d + "/r.txt"));
    Reglages q;
    verifier("costume relu", q.lire(d + "/r.txt") && q.costume == 2);
    r.costume = NB_TENUES + 5; r.ecrire(d + "/r.txt");
    Reglages z;
    z.lire(d + "/r.txt");
    verifier("costume inconnu refusé", z.costume == 0);
    std::remove((d + "/r.txt").c_str());
}

static void ecrans() {
    char modele[] = "/tmp/sm2_ecrans_XXXXXX";
    if (!mkdtemp(modele)) { verifier("dossier d'essai", false); return; }
    const std::string d = std::string(modele) + "/";
    ecrans_parties(d);
    ecrans_menus();
    garde_robe(d);

    Reglages r;
    r.musique = 3; r.cadence = 60; r.inverser_haut_bas = true; r.aide = false;
    Reglages q;
    verifier("réglages gardés et relus", r.ecrire(d + "r.txt") && q.lire(d + "r.txt") && q.musique == 3 && q.effets == 10 && q.cadence == 60 && q.inverser_haut_bas && !q.aide);
    const std::string faux = "musique=99\ncadence=17\nn'importe quoi\neffets=4\n=\n";
    ecrire_fichier(d + "r.txt", Octets(faux.begin(), faux.end()));
    Reglages z;
    verifier("réglages faux ignorés", z.lire(d + "r.txt") && z.musique == 10 && z.cadence == 30 && z.effets == 4 && !z.lire(d + "absent"));
    std::remove((d + "r.txt").c_str());

    // Un panneau de deux morceaux et deux textes, dont un sur plusieurs lignes.
    Octets o(0x30);
    mettre32(o, 0x1C, 0x01000001); mettre32(o, 0x24, 0x01000002);
    mettre32(o, 0x3C, 0);
    size_t p = 0x30;
    mettre32(o, p + 0x44, 1); mettre32(o, p + 0x60, 0x01000002);
    for (size_t j = 0; j < 2; j++) for (size_t i = 0; i < 4; i++) {
        const size_t s = p + 0x80 + j * 0xA8 + 0x40 + i * 20;
        mettreF(o, s, float(10 + 100 * (i / 2))); mettreF(o, s + 4, float(20 + 50 * (i % 2)));
        mettreF(o, s + 8, 0.5f); mettreF(o, s + 12, 0); mettre32(o, s + 16, 0x40140D0A);
        mettreF(o, p + 0x80 + j * 0xA8 + 0x90, 270); mettre32(o, p + 0x80 + j * 0xA8 + 0x94, j ? 0xC2 : 0xC0);
    }
    size_t f = p + 0x80 + 2 * 0xA8;
    mettre32(o, f + 4, 6); mettreT(o, f + 8, "top01");
    p = (o.size() + 3) / 4 * 4 + 8;
    p = (p + 15) / 16 * 16;
    for (int k = 0; k < 2; k++) {
        const size_t plus = k ? 0x40 : 0;
        mettreF(o, p + 0x70, 320); mettreF(o, p + 0x74, 53); mettreF(o, p + 0x78, 0.8f); mettre32(o, p + 0x88, 0xFFE6D03F); mettre32(o, p + 0x94, 50);
        mettre32(o, p + 0xB0, k ? 0xFFFFFFFF : 1);
        mettre32(o, p + 0xB8 + plus, 7); mettreT(o, p + 0xBC + plus, k ? "texteb" : "textea");
        p = (o.size() + 15) / 16 * 16;
    }
    Panneaux n;
    verifier("panneaux lus", n.lire(o) && n.elements.size() == 1 && n.textes.size() == 2 && n.trouver("top01") && n.place("texteb") && !n.trouver("autre"));
    const std::vector<Piece>& m = n.elements[0].pieces;
    verifier("aplat tel quel, image multipliée", m.size() == 2 && m[0].p[3].x == 110 && m[0].p[3].y == 70 && m[0].p[0].c[2] == 20 && m[0].p[0].c[3] == 128 && !m[0].texturee && m[1].texturee && m[1].p[0].c[2] == 40);
    verifier("texte : place, taille, couleur", n.textes[0].x == 320 && n.textes[0].echelle == 0.8f && n.textes[0].c[0] == 230 && n.textes[0].c[2] == 63);
    bool refus = true;
    for (size_t i = 0; i < o.size(); i++) refus = refus && !Panneaux().lire(Octets(o.begin(), o.begin() + long(i)));
    verifier("panneaux coupés refusés", refus);

    PlanVille plan, relu;
    plan.sommets = {{0, 0, {1, 2, 3, 255}}, {10, 0, {1, 2, 3, 255}}, {0, -20, {1, 2, 3, 255}}};
    verifier("plan gardé et relu", plan.ecrire(d + "plan.bin") && relu.lire(d + "plan.bin") && relu.sommets.size() == 3 && relu.x1 == 10 && relu.z0 == -20 && relu.complet());
    Octets b = lire_fichier(d + "plan.bin");
    b[20] ^= 1;
    ecrire_fichier(d + "plan.bin", b);
    verifier("plan abîmé refusé", !relu.lire(d + "plan.bin") && !relu.lire(d + "absent") && relu.sommets.size() == 3);
    std::remove((d + "plan.bin").c_str());
    verifier("dossier d'essai rendu vide", !rmdir(modele));
}
