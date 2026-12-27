// Le magasin sur un script CITY fabriqué : articles, prix, achat, chapitres, parties d'avant ; l'écran ; quelques effets.
static Octets table_noms(const std::vector<std::pair<const char*, uint32_t>>& l, uint32_t taille) {
    Octets o(44 + taille);
    mettre32(o, 0x10, taille); mettre32(o, 0x20, uint32_t(l.size()));
    for (const auto& x : l) { mettre32(o, o.size(), 0); mettre32(o, o.size(), x.second); }
    for (const auto& x : l) Atelier_::chaine(o, x.first);
    return o;
}

static void magasin() {
    const std::vector<std::pair<const char*, uint32_t>> noms = {{"gv_cur_drag_coef", 0x100}, {"gv_cur_drag_coef_min_speed", 0x104}, {"gv_cur_swingjump_force", 0x108}, {"gv_cur_chgswingjump_force", 0x10C},
        {"gv_cur_wallsprint_dampening", 0x110}, {"gv_cur_max_trap_webs", 0x114}, {"gv_cur_upgrades_completed", 0x10E4}, {"gv_swing_speed_lvl1", 0x120}, {"vite_prix", 0x124}, {"vite_etat", 0x128}, {"gv_grapple", 0x130}, {"grappin_prix", 0x134}, {"grappin_etat", 0x138}};
    std::map<std::string, uint32_t> lus;
    Octets table = table_noms(noms, 0x2440);
    verifier("magasin : noms des variables", lire_noms_variables(table, lus) && lus.size() == noms.size() && lus["gv_grapple"] == 0x130);
    table.resize(table.size() - 12);
    verifier("magasin : table coupée refusée", !lire_noms_variables(table, lus) && lus.size() == noms.size());

    Atelier_ a;
    a.objets.push_back({"_city", 16, 0, {}});
    auto ranger = [&](float v, int place) { a.nombre(v); a.op2(28, 17, 4, place, 1); };
    a.fonction(0, "_city(num)", 4);                          // ne doit jamais tourner
    ranger(99, 0x140); a.op1(33, 4, 0, -4); a.retour();
    a.fonction(0, "init_stores()");
    auto article = [&](float nom, const char* v, const char* prix, const char* etat) {
        a.nombre(0); a.nombre(1); a.nombre(nom); a.nombre(nom + 1); a.nombre(3); a.texte(v); a.texte("gv_holder"); a.texte(prix); a.texte(etat); a.texte("i_us_essai"); a.native(0, 6);
    };
    article(910, "gv_swing_speed_lvl1", "vite_prix", "vite_etat");
    article(812, "gv_grapple", "grappin_prix", "grappin_etat");
    article(5, "gv_inconnu", "vite_prix", "vite_etat");
    a.retour();
    // Achat : le prix empilé vaut 910 pour le premier, 812 pour l'autre ; un saut simple suffit.
    a.fonction(0, "upgrade_purchased(num)", 4);
    a.op1(29, 6, 4, -4); a.nombre(910); a.op(34);          // numéro - 910
    const int saut = int(a.code.size());
    a.op1(2, 5, 0, 0);                                       // zéro : c'est la vitesse, plus bas
    ranger(1, 0x130); ranger(2, 0x138); a.op1(33, 4, 0, -4); a.retour();
    const int ici = int(a.code.size());
    a.code[size_t(saut) + 2] = uint8_t(ici - saut - 4); a.code[size_t(saut) + 3] = uint8_t((ici - saut - 4) >> 8);
    ranger(1, 0x120); ranger(2, 0x128); ranger(0.01f, 0x100); a.op1(33, 4, 0, -4); a.retour();
    a.fonction(0, "set_store_availability(num)", 4);
    ranger(1, 0x138); a.op1(33, 4, 0, -4); a.retour();
    a.fonction(0, "zoom_map_location_marker_place_o_matic()");
    a.nombre(-222); a.nombre(1); a.nombre(-467); a.nombre(7); a.native(0, 7); a.op1(33, 4, 0, -4); a.retour();

    Paquet city;
    auto poser = [&](const char* nom, uint8_t type, const Octets& o) { city.ressources.push_back({nom, type, uint32_t(city.octets.size()), uint32_t(o.size())}); city.octets.insert(city.octets.end(), o.begin(), o.end()); };
    poser("CITY", R_SCRIPT, a.fichier("_city"));
    poser("MASTER", 0x23, table_noms(noms, 0x2440));
    Monde m;
    auto mettre = [&](uint32_t place, float v) { std::memcpy(&m.machine.partage(1)[place], &v, 4); };
    auto lire = [&](uint32_t place) { return m.machine.partagee(1, place); };
    mettre(0x100, 0.028f); mettre(0x104, 7); mettre(0x108, 5); mettre(0x124, 50); mettre(0x128, 1); mettre(0x134, 750); mettre(0x138, 3);
    const Octets depart = emballer(m);
    Magasin& g = m.magasin;
    verifier("magasin : articles lus dans le script, sans son constructeur", g.preparer(m, city) && g.articles().size() == 2 && lire(0x140) == 0 && !m.machine.fautes);
    if (g.articles().size() != 2) return;
    verifier("magasin : prix, état, place en ville", g.prix(0) == 50 && g.etat(0) == Magasin::EN_VENTE && g.places().size() == 1 && g.places()[0].z == -467);
    verifier("magasin : sans argent, rien", g.acheter(0) == Magasin::TROP_CHER && m.points == 0 && g.atouts().allure == 1);
    m.points = 60;
    verifier("magasin : achat payé, noté, à garder", g.acheter(0) == Magasin::VENDU && m.points == 10 && g.etat(0) == Magasin::ACHETE && g.atouts().allure > 1.1f && m.a_garder && g.acheter(0) == Magasin::PAS_EN_VENTE);
    const Octets partie = emballer(m);
    g.nouveau_chapitre(3);
    verifier("magasin : un chapitre met en vente sans reprendre l'acquis", g.etat(1) == Magasin::EN_VENTE && g.etat(0) == Magasin::ACHETE);
    deballer(m, depart); m.poser_taches();
    verifier("magasin : partie neuve, plus rien", g.atouts().allure == 1 && g.etat(0) == Magasin::EN_VENTE && !g.tache_faite(1));
    deballer(m, partie); m.poser_taches();
    verifier("magasin : partie reprise, achats gardés", m.points == 10 && g.atouts().allure > 1.1f && g.tache_faite(1) && !g.tache_faite(4));
    deballer(m, depart); mettre(0xD88, 5); m.poser_taches();
    verifier("magasin : une partie d'avant reçoit ce que ses chapitres réclamaient", g.tache_faite(1) && g.tache_faite(4) && g.atouts().a(Atouts::GRAPPIN) && m.points == 0);

    // L'écran.
    Ecrans e;
    e.infos.points = 100;
    e.infos.offres = {{"A", "PREMIER", 50, 1, true}, {"B", "", 500, 1, true}, {"C", "", 0, 2, true}, {"D", "", 10, 1, false}};
    e.comptoir();
    auto appui = [&](uint32_t b) { e.avancer({}, 0.02f); Entrees x; x.boutons = b; return e.avancer(x, 0.02f); };
    appui(0);
    verifier("comptoir : on confirme avant d'acheter", appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::QUESTION && appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::COMPTOIR);
    appui(B_VALIDER); appui(B_GAUCHE);
    verifier("comptoir : oui, le premier", appui(B_VALIDER) == Demande::ACHETER && e.offre() == 0);
    e.comptoir(0);
    appui(0);
    bool refus = true;
    for (int k = 0; k < 3; k++) { appui(B_BAS); refus = refus && appui(B_VALIDER) == Demande::RIEN && e.page() == Ecrans::COMPTOIR; }
    verifier("comptoir : trop cher, acheté ou absent : refusé", refus && e.choix() == 3);
    verifier("comptoir : rond sort", appui(B_RETOUR) == Demande::REPRENDRE && e.jeu());

    // Quelques effets, sur un sol plat.
    Terrain t;
    auto s = std::make_shared<Solide>();
    bloc(*s, {-150, -1, -150}, {150, 0, 150});
    s->ranger();
    t.collision.poser("A", s);
    const float DT = 1 / 60.f;
    int englues[2] = {}, tricks[2] = {};
    for (int achete = 0; achete < 2; achete++) {
        Combat c;
        Joueur j;
        c.rencontres = false; c.scripte = true;
        j.placer({0, 0, 0}, 0);
        auto pas = [&](const Manette& b, int n) { for (int i = 0; i < n; i++) { j.permis.atouts.coups = achete ? uint32_t(Atouts::ETOURDIT) : 0u; j.permis.atouts.tricks_saut = achete; c.avancer(j, b, t, 0, DT); j.avancer(b, t, 0, DT); if (j.geste.a_jouer) { tricks[achete] += j.geste.nom.find("TRICK") != std::string::npos; j.geste.a_jouer = false; } } };
        pas({}, 10);
        c.engager(1, "THUG_JACK", {0, 1, 1.4f}, t);
        c.groupe[0].passif = true;
        Manette carre, triangle, croix;
        carre.frappe = true; triangle.esquive = true; croix.saut = true;
        pas(carre, 3); pas({}, 20); pas(carre, 3); pas({}, 20); pas(triangle, 3);
        for (int i = 0; i < 60; i++) { pas({}, 1); englues[achete] += c.groupe[0].etat == Adversaire::ENGLUE; }
        pas({}, 60); pas(croix, 40); pas({}, 10); pas(croix, 2); pas({}, 5);
    }
    verifier("carré, carré, triangle : étourdit, si on l'a acheté", !englues[0] && englues[1] > 20);
    verifier("trick aérien : seulement acheté", !tricks[0] && tricks[1] == 1);
}
