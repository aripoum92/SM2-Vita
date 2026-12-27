// Objets animés du décor, sur un quartier fabriqué : une porte dont la partie tourne, son mur, sa zone, et les intérieurs.
static void essai_decor() {
    Quartier q;
    q.nom = "D34"; q.boite.ajouter({-50, 0, -50}); q.boite.ajouter({50, 20, 50});
    auto d = std::make_shared<Decor>();
    d->objet.nom = "PORTE"; d->objet.classe = "DOOR_MEGA"; d->objet.visible = true;
    d->objet.pose.m[3][0] = 10;
    Partie x;
    x.nom = "DOOR"; x.modele = "PORTE001"; x.visible = true; x.sorte = 3; x.pose = d->objet.pose;
    d->objet.parties.push_back(x);
    Partie z;
    z.nom = "TRIG_ENTER"; z.sorte = 0; z.pose = d->objet.pose; z.zone.ajouter({-2, 0, -2}); z.zone.ajouter({2, 3, 2});
    d->objet.parties.push_back(z);
    Decor::Piece piece;
    piece.lots.resize(1);
    piece.murs = {{9, 0, 0}, {11, 0, 0}, {9, 3, 0}, {9, 3, 0}, {11, 0, 0}, {11, 3, 0}};
    d->pieces = {piece, Decor::Piece()};
    q.decors.push_back(d);
    M4 repere;
    repere.m[3][2] = 7;
    q.reperes.push_back({"SPAWNPOINT_1", repere});

    Monde m;
    Terrain t;
    Impact i;
    m.poser(q);
    m.appliquer_murs(t);
    verifier("porte fermée : son mur arrête", t.collision.rayon({10, 1, -3}, {0, 0, 1}, 6, i) && std::fabs(i.distance - 3) < 0.01f);
    verifier("quartier numéro 34 chargé, 35 non", m.la(34) && !m.la(35));
    verifier("point du quartier, vu du dessus", m.dans_quartier({0, 300, 0}, 34) && !m.dans_quartier({80, 0, 0}, 34));
    m.retirer("D34");
    m.appliquer_murs(t);
    verifier("quartier retiré : plus de mur", !t.collision.rayon({10, 1, -3}, {0, 0, 1}, 6, i) && !m.la(34));

    // Intérieurs : reconnus à leur nom, et sol sûr sous la ville.
    verifier("noms des intérieurs", est_salle("D34I01") && est_salle("XA01") && est_souterrain("XA01") && !est_souterrain("D34I01") && !est_salle("D34") && !est_salle("CITY"));
    Quartier s;
    s.nom = "XA01"; s.boite.ajouter({0, -500, 0}); s.boite.ajouter({20, -480, 20});
    t.poser(s);
    verifier("dedans, pas perdu ; dehors, perdu", t.dans_une_salle({10, -499, 10}) && !t.perdu({10, -499, 10}) && t.perdu({300, -499, 10}) && !t.perdu({0, 0, 0}) && t.perdu({0, -5, 0}));

    // Peter Parker : ni saut, ni mur, ni toile.
    m.reglages["DISABLE_JUMP"] = m.reglages["DISABLE_CRAWL"] = m.reglages["DISABLE_SWING"] = m.reglages["PUNY_HUMAN"] = 1;
    Joueur j;
    j.permis = m.permis();
    Manette p;
    p.y = 1; p.saut = p.toile = p.frappe = true;
    p = j.permise(p);
    verifier("Peter marche seulement", j.civil() && p.y == 1 && !p.saut && !p.toile && !p.frappe);
    m.reglages["LOCK_CONTROLS"] = 1;
    j.permis = m.permis();
    verifier("commandes verrouillées", j.permise(p).y == 0);
}
