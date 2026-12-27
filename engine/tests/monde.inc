// Scripts, machine et monde : un petit script fabriqué ici, écrit octet par octet, comme le jeu les range.
struct Atelier_ {
    struct F { std::string signature; uint32_t parametres = 0, debut = 0; bool methode = false; };
    struct O { std::string nom; uint32_t statique = 0, taille = 0; std::vector<F> f; };
    struct V { uint32_t place; int genre; uint32_t valeur; int objet; std::string nom; };
    Octets code;
    std::vector<O> objets;                 // le premier est l'objet global
    std::vector<std::string> textes;
    std::vector<V> variables;
    void mot(uint32_t m) { code.push_back(uint8_t(m)); code.push_back(uint8_t(m >> 8)); }
    void op(int o, int genre = 0, int taille = 0) { mot(uint32_t(o << 9 | genre << 4 | taille)); }
    void op1(int o, int genre, int taille, int a) { op(o, genre, taille); mot(uint32_t(a) & 0xFFFF); }
    void op2(int o, int genre, int taille, int a, int b) { op1(o, genre, taille, a); mot(uint32_t(b) & 0xFFFF); }
    void nombre(float x, int o = 29) { uint32_t i; std::memcpy(&i, &x, 4); op2(o, 1, 4, int(i >> 16), int(i & 0xFFFF)); }
    void texte(const char* t) { textes.push_back(t); op2(29, 3, 4, int(textes.size()) - 1, 0); }
    void native(int c, int n) { op2(4, 10, 0, c, n); }
    void fonction(size_t objet, const char* signature, uint32_t parametres = 0) { objets[objet].f.push_back({signature, parametres, uint32_t(code.size()), objet != 0}); }
    void retour() { op(30); }
    static void chaine(Octets& o, const std::string& s) { const size_t p = o.size(); mettre32(o, p, uint32_t(s.size() + 1)); o.insert(o.end(), s.begin(), s.end()); o.push_back(0); while (o.size() & 3) o.push_back(0xE3); }
    static void fiche(Octets& o, uint32_t parametres, uint32_t debut, uint32_t mots, uint32_t drapeaux, const std::string& s) {
        const size_t p = o.size(); o.resize(p + 0x20);
        mettre32(o, p + 8, parametres); mettre32(o, p + 12, debut); mettre32(o, p + 16, mots); mettre32(o, p + 28, drapeaux); chaine(o, s);
    }
    Octets fichier(const char* nom) const {
        Octets o(0x68);
        mettreT(o, 0x10, nom);
        mettre32(o, 0x34, uint32_t(code.size())); mettre32(o, 0x40, uint32_t(objets.size())); mettre32(o, 0x4C, uint32_t(textes.size()));
        o.insert(o.end(), code.begin(), code.end());
        while (o.size() & 3) o.push_back(0);
        for (const O& x : objets) {
            size_t p = o.size(); o.resize(p + 0x54);
            mettreT(o, p, x.nom.c_str());
            mettre32(o, p + 0x3C, x.statique); mettre32(o, p + 0x48, x.taille); mettre32(o, p + 0x50, uint32_t(x.f.size()));
            for (const F& f : x.f) fiche(o, f.parametres, f.debut, 1, f.methode ? 4 : 5, f.signature);
        }
        for (size_t i = 0; i < objets.size(); i++) mettre32(o, o.size(), uint32_t(i));
        size_t p = o.size(); o.resize(p + 0x20);
        mettreT(o, p, nom); mettre32(o, p + 0x1C, 0x0C000000);
        o.resize(o.size() + textes.size() * 4);
        for (const std::string& t : textes) chaine(o, t);
        for (const V& v : variables) { p = o.size(); o.resize(p + 0x1C); mettre32(o, p + 12, v.place); mettre32(o, p + 16, uint32_t(v.genre)); mettre32(o, p + 20, v.valeur); mettre32(o, p + 24, uint32_t(v.objet)); }
        for (const V& v : variables) if (v.genre == -2) chaine(o, v.nom);
        return o;
    }
};

static void scripts() {
    // compte(num) : fait la somme de 1 à n dans la variable partagée 16, en passant par une attente.
    Atelier_ a;
    a.objets.push_back({"_essai", 16, 0, {}});
    a.objets.push_back({"garde", 0, 8, {}});
    a.fonction(0, "_essai(num)", 4);
    a.op1(33, 4, 0, -4); a.retour();
    a.fonction(0, "compte(num)", 4);
    const int boucle = int(a.code.size());
    a.op1(29, 6, 4, -4); a.op2(29, 17, 4, 16, 0); a.op(0); a.op2(28, 17, 4, 16, 0);          // somme += n
    a.op(63);                                                                              // une image
    a.op(8); a.op(10, 0, 4); a.op1(2, 5, 0, 4);                                             // n - 1 ; zéro : on sort
    a.op1(3, 5, 0, boucle - int(a.code.size()) - 4);
    a.op1(33, 4, 0, -4); a.retour();
    a.fonction(1, "garde()", 4);                                                            // constructeur : range 7 dans l'instance
    a.nombre(7); a.op1(29, 6, 4, -8); a.op1(28, 7, 4, 4); a.op1(33, 4, 0, -4); a.retour();
    a.variables = {{0, -3, 0x40A00000, 0, ""}, {8, -2, 0, 1, "gardien"}};
    const Octets f = a.fichier("ESSAI");
    CodeScript c;
    verifier("script fabriqué : objets, fonctions, variables", c.lire(f) && c.objets.size() == 2 && c.global == 0 && c.objets[0].fonctions.size() == 2 && c.objets[1].taille == 8 && c.variables.size() == 2 && c.variables[1].nom == "gardien");
    for (size_t n = 0; n < f.size(); n++) { CodeScript d; const Octets g(f.begin(), f.begin() + long(n)); d.lire(g); }
    verifier("script tronqué partout : jamais hors limites", true);

    Machine m;
    verifier("machine : le script s'installe", m.charger("ESSAI", f) && m.nombre_instances() == 1);
    m.avancer(0.1f);
    const float dix = 10;
    uint32_t mot;
    std::memcpy(&mot, &dix, 4);
    verifier("machine : fonction lancée par son nom", m.lancer("ESSAI", "compte(", {mot}));
    int images = 0;
    while (m.nombre_fils() && images < 50) { m.avancer(0.1f); images++; }
    verifier("machine : 1 + 2 + ... + 10, une image par tour", m.partagee(0, 16) == 55 && images == 11 && !m.fautes);
    m.lancer("ESSAI", "compte(", {mot});
    m.avancer(0.1f);
    m.decharger("ESSAI");
    m.avancer(0.1f);
    verifier("machine : décharger arrête tout", !m.nombre_fils() && !m.nombre_instances() && !m.lancer("ESSAI", "compte(", {mot}));

    // Du code au hasard ne doit jamais sortir de sa mémoire.
    uint32_t alea = 7;
    for (int k = 0; k < 400; k++) {
        Octets g = f;
        for (int i = 0; i < 6; i++) { alea = alea * 1103515245 + 12345; g[0x68 + (alea >> 8) % a.code.size()] = uint8_t(alea >> 20); }
        Machine h;
        if (h.charger("ESSAI", g)) { h.lancer("ESSAI", "compte(", {mot}); for (int i = 0; i < 3; i++) h.avancer(0.03f); }
    }
    verifier("machine : code abîmé, aucun débordement", true);
}

// Une table de deux missions : la première a deux emplacements, la seconde un texte.
static void missions() {
    Octets o(0x58);
    const uint32_t n[8] = {3, 0, 1, 0, 5, 1, 0, 2};
    for (size_t i = 0; i < 8; i++) mettre32(o, 0x14 + i * 8, 0x01000000 | n[i]);
    auto f = [&](std::initializer_list<float> l) { for (float x : l) mettreF(o, o.size(), x); };
    auto u = [&](std::initializer_list<uint32_t> l) { for (uint32_t x : l) mettre32(o, o.size(), x); };
    f({1, 2, 3, 4, 5, 6, 7, 8, 9});                                                          // trois positions
    f({10, 11, 12, 0, 0, 1, 0, 1, 0});                                                       // un repère
    f({100, 101, 102, 103, 104});
    u({0xCDCDCDCD});
    const size_t fiche = o.size();
    u({0, 0, 0, 0x01000002, 0, 0x01000001, 0, 0x00000100, 0x00000200, 0});                   // deux cas : une position, deux nombres
    u({0, 0, 0, 0x01000001, 0, 0x01000000, 0, 0x01000100, 0x00010100, 0});                   // un cas : une position, un repère, un nombre, un texte
    f({50, 1, 60}); u({0, 0, 0, 0, 0, 0, 0, 0, 9});
    f({70, 1, 80}); u({0, 1, 0, 0, 0, 2, 0, 0, 9});
    u({0x440, 0x3F800000, 0x201});
    Atelier_::chaine(o, "vol_a_la_tire");
    f({90, 1, 95}); u({0, 2, 0, 0, 0, 4, 0, 0, 9});
    Atelier_::chaine(o, "course");
    while (o.size() & 15) o.push_back(0xE3);
    Atelier_::chaine(o, "EGOUT01");
    std::vector<CasMission> l;
    verifier("missions : table lue", lire_missions(o, l) && l.size() == 3 && l[0].nom == "vol_a_la_tire" && l[1].ou.x == 70 && l[2].nom == "course");
    verifier("missions : chaque cas a ses valeurs", l.size() == 3 && l[1].positions.size() == 1 && l[1].positions[0].x == 4 && l[1].nombres.size() == 2 && l[1].nombres[0] == 102 && l[2].reperes.size() == 1 &&
             l[2].reperes[0].p.y == 11 && l[2].nombres[0] == 104 && l[2].textes.size() == 1 && l[2].textes[0] == "EGOUT01");
    bool refusees = true;
    for (size_t k = 0; k < o.size() - 8; k++) { const Octets g(o.begin(), o.begin() + long(k)); refusees = refusees && !lire_missions(g, l); }
    verifier("missions : table tronquée refusée", refusees);
    Octets g = o;
    g[fiche + 12] = 200;                                                                     // plus de cas que la table n'en contient
    verifier("missions : nombre absurde refusé", !lire_missions(g, l));
    g = o;
    g[fiche + 0x28 + 0x1C + 3] = 90;                                                         // plus de repères que la liste
    verifier("missions : rang hors liste refusé", !lire_missions(g, l));
}

static void monde() {
    // Le constructeur pose un déclencheur de 2 m autour de (10, 0, 0) ; y entrer donne 50 points et demande une sauvegarde.
    Atelier_ a;
    a.objets.push_back({"_quartier", 8, 0, {}});
    a.fonction(0, "gagne(num)", 4);
    a.op1(29, 6, 4, -4); a.native(0, 215);
    a.nombre(3); a.op2(28, 17, 4, 32, 1);                                                    // variable de la partie
    a.nombre(0); a.native(0, 213);
    a.op1(33, 4, 0, -4); a.retour();
    a.fonction(0, "_quartier(num)", 4);
    a.texte("items\\entities\\itm_essai_clone"); a.texte("jeton"); a.native(0, 51); a.op2(28, 8, 4, 0, 0);
    a.op2(29, 8, 4, 0, 0); a.nombre(10); a.nombre(0); a.nombre(0); a.native(6, 137);
    a.op2(29, 8, 4, 0, 0); a.nombre(2); a.native(0, 63);                                       // déclencheur attaché à l'entité
    a.textes.push_back("trigger::ENTER");
    a.op1(29, 16, 4, int(a.textes.size()) - 1);
    a.nombre(50); a.op2(45, 9, 0, 0, 0);                                                     // une seule fois : gagne(50)
    a.op1(33, 4, 0, -4); a.retour();
    Quartier q;
    q.nom = "A07";
    q.script = std::make_shared<Octets>(a.fichier("A07"));
    q.boite.ajouter({0, 0, -10}); q.boite.ajouter({20, 5, 10});
    Monde w;
    w.poser(q);
    w.avancer({900, 0, 0}, false, 0.03f);
    verifier("monde : loin du quartier, son script dort", !w.scripts_actifs() && !w.nombre_entites());
    for (int i = 0; i < 5; i++) w.avancer({0, 0, 0}, false, 0.03f);
    const auto l = w.liste();
    verifier("monde : le script pose son entité", w.scripts_actifs() == 1 && l.size() == 1 && l[0].nom == "JETON" && l[0].modele == "ITM_ESSAI" && l[0].ou.x == 10 && w.nombre_declencheurs() == 1);
    verifier("monde : rien tant qu'on reste dehors", !w.points && !w.a_garder && !w.machine.fautes);
    for (int i = 0; i < 3; i++) w.avancer({9, -1, 0}, false, 0.03f);
    verifier("monde : entrer dans le rayon donne les points", w.points == 50 && w.a_garder && w.machine.partagee(1, 32) == 3);
    for (int i = 0; i < 3; i++) w.avancer({0, 0, 0}, false, 0.03f);
    for (int i = 0; i < 3; i++) w.avancer({9, 0, 0}, false, 0.03f);
    verifier("monde : l'abonnement ne sert qu'une fois", w.points == 50);

    const std::string chemin = "/tmp/sm2_essai_partie.bin";
    Monde x;
    verifier("partie : gardée puis reprise", w.garder(chemin) && !w.a_garder && x.reprendre(chemin) && x.points == 50 && x.machine.partagee(1, 32) == 3);
    if (FILE* f = std::fopen(chemin.c_str(), "r+b")) { std::fseek(f, 5000, SEEK_SET); std::fputc(1, f); std::fclose(f); }
    Monde y;
    verifier("partie : fichier abîmé refusé", !y.reprendre(chemin) && !y.points);
    std::remove(chemin.c_str());

    // À 60 m/s, le jeton est traversé entre deux images.
    Monde z;
    z.poser(q);
    for (int i = 0; i < 5; i++) z.avancer({5, 0, 0}, false, 0.03f);
    z.avancer({15, 0, 0}, false, 0.03f);
    verifier("monde : pas de jeton manqué à grande vitesse", z.points == 50);
    z.avancer({2000, 0, 0}, false, 0.03f);
    verifier("monde : quartier quitté, tout est retiré", !z.scripts_actifs() && !z.nombre_entites() && !z.nombre_declencheurs() && !z.machine.fautes);

    // Les délits du jeu : le monde donne les emplacements proches, le combat y place son groupe.
    Quartier rue;
    rue.nom = "B08";
    auto cas = std::make_shared<std::vector<CasMission>>();
    CasMission vol;
    vol.nom = "sh_purse_snatch_00"; vol.ou = {100, 1, 0}; cas->push_back(vol);
    vol.nom = "vm_medical_00"; vol.ou = {90, 1, 0}; cas->push_back(vol);
    vol.nom = "sh_gang_war_00"; vol.ou = {900, 1, 0}; cas->push_back(vol);
    rue.missions = cas;
    Monde d;
    d.poser(rue);
    Combat c;
    d.delits({0, 0, 0}, 170, c.lieux);
    verifier("délits : ceux du voisinage, et eux seuls", c.lieux.size() == 1 && c.lieux[0].ou.x == 100 && c.lieux[0].sorte == Combat::ARRACHE);
    Quartier sol;
    sol.nom = "SOL";
    auto dalle = std::make_shared<Solide>();
    dalle->ajouter({-300, 0, -300}, {-300, 0, 300}, {300, 0, -300});
    dalle->ajouter({300, 0, -300}, {-300, 0, 300}, {300, 0, 300});
    dalle->ranger();
    sol.solide = dalle;
    Terrain t;
    t.poser(sol);
    Joueur j;
    j.placer({0, 0.05f, 0}, 0);
    for (int i = 0; i < 600 && c.groupe.empty(); i++) c.avancer(j, Manette(), t, 0, 1 / 60.f);
    const V3 m = c.centre();
    verifier("délits : le groupe attend à l'emplacement du jeu", c.groupe.size() >= 3 && c.sorte == Combat::ARRACHE && std::fabs(m.x - 100) < 4 && std::fabs(m.z) < 4);
    d.recompenser(100);
    verifier("délits : cent points, comptés aussi dans la partie", d.points == 100 && d.a_garder && d.machine.partagee(1, 0x10EC) == 100);
}
