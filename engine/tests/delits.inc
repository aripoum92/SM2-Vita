// Adversaires menés par les scripts, figurants et comptoir de chargement, sans aucun fichier du jeu.
static void delits() {
    using A = Adversaire;
    Terrain t;
    auto s = std::make_shared<Solide>();
    bloc(*s, {-150, -1, -150}, {150, 0, 150});
    bloc(*s, {12, 0, -40}, {14, 12, 40});
    s->ranger();
    t.collision.poser("A", s);
    const float DT = 1 / 30.f;
    Combat c;
    Joueur j;
    auto debut = [&] {
        c = Combat();
        c.rencontres = false;
        c.scripte = true;
        j.placer({0, 0, 0}, 0);
        for (int i = 0; i < 10; i++) { c.avancer(j, {}, t, 0, DT); j.avancer({}, t, 0, DT); }
    };
    auto pas = [&](int n) { for (int i = 0; i < n; i++) { c.avancer(j, {}, t, 0, DT); j.avancer({}, t, 0, DT); } };

    debut();
    verifier("un voyou se pose au sol, une seule fois", c.engager(7, "THUG_JACK", {0, 1, 3}, t) && !c.engager(7, "THUG_JACK", {0, 1, 3}, t) && c.trouver(7) && std::fabs(c.trouver(7)->pieds.y) < 0.01f);
    verifier("sans sol, il est refusé", !c.engager(8, "THUG_JACK", {500, 1, 500}, t) && !c.trouver(8));
    c.trouver(7)->passif = true;
    pas(200);
    verifier("tenu par un script, il ne se bat pas", c.sante == Combat::SANTE && c.trouver(7)->etat == A::GUETTE && std::hypot(c.trouver(7)->pieds.x, c.trouver(7)->pieds.z - 3) < 0.3f);
    c.trouver(7)->va = true; c.trouver(7)->court = true; c.trouver(7)->but = {-6, 0, 8};
    pas(150);
    verifier("il va où on lui dit", !c.trouver(7)->va && std::hypot(c.trouver(7)->pieds.x + 6, c.trouver(7)->pieds.z - 8) < 1);
    c.trouver(7)->passif = false;
    pas(400);
    verifier("rendu à lui-même, il attaque", c.sante < Combat::SANTE);

    debut();
    c.engager(9, "THUG_SLICK", {3, 1, 0}, t);
    c.trouver(9)->fuit = true;
    bool derriere = false;
    for (int i = 0; i < 150; i++) { pas(1); derriere = derriere || (c.trouver(9)->pieds.x > 12 && std::fabs(c.trouver(9)->pieds.z) < 40); }
    verifier("un voleur s'enfuit sans traverser les murs", !derriere && std::hypot(c.trouver(9)->pieds.x, c.trouver(9)->pieds.z) > 15 && c.sante == Combat::SANTE);

    debut();
    for (uint32_t n = 1; n <= 8; n++) c.engager(n, "THUG_DMITRI", {float(n) - 3, 1, n & 1 ? 20.f : 23.f}, t);
    verifier("huit voyous, pas un de plus", c.groupe.size() == 8 && !c.engager(10, "THUG_JACK", {0, 1, 20}, t));
    for (A& a : c.groupe) { a.camp = a.id & 1 ? 1 : 2; a.rival = true; }
    bool touche = false;
    for (int i = 0; i < 400; i++) { pas(1); for (const A& a : c.groupe) touche = touche || a.etat == A::TOUCHE; }
    verifier("deux bandes se battent entre elles", touche && c.sante == Combat::SANTE);
    const int avant = c.victoires;
    for (uint32_t n = 1; n <= 8; n++) c.retirer(n);
    pas(3);
    verifier("un groupe retiré par son script n'est pas une victoire à nous", c.groupe.empty() && c.victoires == avant);

    Acteur a;
    a.modele = std::make_shared<ModeleActeur>();
    a.pieds = {0, 0.4f, 0};
    a.va = true; a.but = {0, 0, 9};
    for (int i = 0; i < 300; i++) a.avancer(&t, {}, DT);
    verifier("un figurant se pose, marche et s'arrête", a.pose && !a.va && std::fabs(a.pieds.y) < 0.01f && std::fabs(a.pieds.z - 9) < 0.7f);
    a.va = true; a.but = {30, 0, 9};
    for (int i = 0; i < 600; i++) a.avancer(&t, {}, DT);
    verifier("un mur l'arrête", a.pieds.x < 12 && !a.va);
    verifier("un geste inconnu n'a pas d'animation", a.modele->geste("DANSE").empty());

    Coulisses q;
    Archive vide;
    verifier("rien à charger sans demande", !q.etape(vide));
    q.demander("PED_ABSENT"); q.demander("PK_ABSENT"); q.demander("PED_ABSENT");
    int tours = 0;
    for (int i = 0; i < 10; i++) { q.relever(); tours += q.etape(vide); }
    verifier("deux demandes servies, même introuvables", tours == 2 && q.servi("PED_ABSENT") && q.colis("PK_ABSENT") && !q.colis("PK_ABSENT")->paquet && !q.modele("PED_ABSENT"));
    q.vider();
    verifier("tout est rendu", !q.servi("PED_ABSENT"));
}
