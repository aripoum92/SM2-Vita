// Table des missions de l'histoire, sur des données fabriquées : plans de caméra, ancrages et conditions en plus des listes ordinaires.
static void histoire() {
    Octets o(0x58);
    const uint32_t n[8] = {1, 3, 1, 1, 1, 0, 0, 2};
    for (size_t i = 0; i < 8; i++) mettre32(o, 0x14 + i * 8, 0x01000000 | n[i]);
    auto f = [&](std::initializer_list<float> l) { for (float x : l) mettreF(o, o.size(), x); };
    auto u = [&](std::initializer_list<uint32_t> l) { for (uint32_t x : l) mettre32(o, o.size(), x); };
    f({1, 2, 3});                                                                            // une position
    const size_t plans = o.size();
    for (int k = 0; k < 3; k++) { const float b = float(k) * 10; f({b, b + 1, b + 2, b + 3, b + 4, b + 5}); }
    f({40, 41, 42, 0, 0, 1, 0, 1, 0});                                                       // un repère
    f({50, 51, 52, 53, 54, 55, 1, 0, 0, 0, 1, 0});                                           // un ancrage
    f({7});
    const size_t fiche = o.size();
    u({0, 0, 0, 0x01000001, 0, 0x01000002, 0, 0x00020100, 0x00000000, 0});                   // un cas : une position, deux plans ; deux conditions
    u({0, 0, 0, 0x01000001, 0, 0x01000002, 0, 0x01010000, 0x00000101, 0});                   // un cas : un plan, un repère, un ancrage, un nombre
    const size_t cas = o.size();
    f({5, 6, 7}); u({0, 0, 0, 0, 0, 0, 0, 0, 9});
    u({0x2C}); f({8}); u({0x201, 0xD6C}); f({3}); u({0x241});
    Atelier_::chaine(o, "chapitre_a");
    f({8, 9, 10}); u({0, 1, 2, 0, 0, 0, 0, 0, 9});
    u({8, 0x57C, 0x350, 0xD6C}); f({17}); u({0x244});
    Atelier_::chaine(o, "chapitre_b");

    std::vector<CasMission> l;
    const bool lue = lire_missions(o, l) && l.size() == 2;
    verifier("histoire : table lue", lue && l[0].nom == "chapitre_a" && l[1].nom == "chapitre_b" && l[1].ou.z == 10);
    if (!lue) return;
    verifier("histoire : plans de caméra", l[0].plans.size() == 2 && l[0].plans[1].cible.x == 10 && l[0].plans[1].oeil.z == 15 && l[1].plans.size() == 1 && l[1].plans[0].cible.y == 21);
    verifier("histoire : ancrage", l[0].ancrages.empty() && l[1].ancrages.size() == 1 && l[1].ancrages[0].p.z == 52 && l[1].ancrages[0].q.x == 53 && l[1].ancrages[0].haut.y == 1);
    verifier("histoire : les listes d'avant restent à leur place", l[0].positions.size() == 1 && l[0].positions[0].y == 2 && l[1].reperes.size() == 1 && l[1].reperes[0].p.x == 40 &&
             l[1].nombres.size() == 1 && l[1].nombres[0] == 7 && l[0].reperes.empty() && l[0].nombres.empty());
    const std::vector<Condition>&a = *l[0].conditions, &b = *l[1].conditions;
    verifier("histoire : conditions", a.size() == 2 && a[0].variable == 0x2C && a[0].valeur == 8 && a[0].egalite() && !a[0].partie && a[1].partie && a[1].valeur == 3 &&
             b.size() == 2 && b[0].autre && !b[0].autre_partie && b[0].place == 0x57C && !b[0].egalite() && !b[1].egalite());
    verifier("histoire : numéro demandé", numero_histoire(l[0]) == 3 && numero_histoire(l[1]) == -1 && numero_histoire(CasMission()) == -1);

    bool refusees = true;
    for (size_t k = 0; k < o.size() - 8; k++) { const Octets g(o.begin(), o.begin() + long(k)); refusees = refusees && !lire_missions(g, l); }
    verifier("histoire : table tronquée refusée", refusees);
    Octets g = o;
    g[fiche + 0x1C + 2] = 4;                                                                 // plus de plans que la liste
    verifier("histoire : trop de plans refusé", !lire_missions(g, l));
    g = o;
    mettre32(g, cas + 0x14, 0xFFFFFFFF);                                                     // rang de départ absurde
    verifier("histoire : rang de plan refusé", !lire_missions(g, l));
    g = o;
    g[fiche + 0x28 + 0x1C + 4] = 2;                                                          // plus d'ancrages que la liste
    verifier("histoire : trop d'ancrages refusé", !lire_missions(g, l));
    g = o;
    mettre32(g, 0x14 + 6 * 8, 0x01000001);                                                   // septième liste : jamais vue sur le disque
    verifier("histoire : liste inconnue refusée", !lire_missions(g, l));
    for (size_t k = plans - 0x58; k < o.size(); k += 3) { g = o; g[k] ^= 0xFF; lire_missions(g, l); }
    verifier("histoire : table abîmée, aucun débordement", true);
}
