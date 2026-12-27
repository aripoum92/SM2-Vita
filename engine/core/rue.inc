        // --- la rue : véhicules, missions des passants (inclus par monde.cpp, en dernier : ses définitions remplacent les autres)
        // Listes de nombres. La mission en cours se lit de la même façon.
        N(0, 55, { while (w.nombres_.size() > 256) w.nombres_.erase(w.nombres_.begin()); const uint32_t n = Monde::NOMBRES + w.prochain_++; w.nombres_[n]; f.laisser(n); });
        N(16, 0, { const float v = f.nombre(); auto l = w.nombres_.find(f.prendre()); if (l != w.nombres_.end() && l->second.size() < 4096) l->second.push_back(v); });
        N(16, 1, { const uint32_t l = f.prendre(); f.laisser(l); f.laisser(0u); f.laisser(0u); });
        N(16, 2, { auto l = w.nombres_.find(f.prendre()); if (l != w.nombres_.end()) l->second.clear(); });
        N(16, 3, { const int i = int(f.nombre()); auto l = w.nombres_.find(f.prendre()); const auto* c = w.cas(); const std::vector<float>* v = l != w.nombres_.end() ? &l->second : c ? &c->nombres : nullptr; f.laisser(v && i >= 0 && size_t(i) < v->size() ? (*v)[size_t(i)] : 0.f); });
        N(16, 5, { f.prendre(); const uint32_t i = f.prendre(); f.prendre(); const uint32_t n = f.prendre(); auto l = w.nombres_.find(n); if (l != w.nombres_.end() && i < l->second.size()) l->second.erase(l->second.begin() + long(i)); f.laisser(n); f.laisser(i); f.laisser(0u); });
        N(16, 7, { auto l = w.nombres_.find(f.prendre()); const auto* c = w.cas(); f.laisser(float(l != w.nombres_.end() ? l->second.size() : c ? c->nombres.size() : 0)); });
        N(33, 3, { const int i = int(f.nombre()); auto l = w.vecteurs_.find(f.prendre()); f.laisser(l != w.vecteurs_.end() && i >= 0 && size_t(i) < l->second.size() ? l->second[size_t(i)] : V3()); });
        N(32, 2, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(Monde::norme(a - b) < 0.001f ? 1.f : 0.f); });
        N(32, 7, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(Monde::norme(a - b) < 0.001f ? 0.f : 1.f); });
        N(7, 1, { const uint32_t l = f.prendre(); f.laisser(l); f.laisser(0u); f.laisser(0u); });      // début, fin, valeur, suivant
        N(7, 2, { auto l = w.listes_.find(f.prendre()); if (l != w.listes_.end()) l->second.clear(); });
        N(7, 3, { const uint32_t n = f.prendre(); auto l = w.listes_.find(n); f.laisser(n); f.laisser(uint32_t(l != w.listes_.end() ? l->second.size() : 0)); f.laisser(0u); });
        N(8, 0, { f.prendre(); const uint32_t i = f.prendre(); auto l = w.listes_.find(f.prendre()); f.laisser(l != w.listes_.end() && i < l->second.size() ? l->second[i] : 0u); });
        N(8, 1, { f.prendre(); const uint32_t j = f.prendre(), m2 = f.prendre(); f.prendre(); const uint32_t i = f.prendre(), m1 = f.prendre(); f.laisser(i != j || m1 != m2 ? 1.f : 0.f); });
        N(8, 2, { const uint32_t z = f.prendre(), i = f.prendre(), l = f.prendre(); f.laisser(l); f.laisser(i + 1); f.laisser(z); });
        N(0, 132, { f.laisser(uint32_t(Monde::MISSION)); });                                             // ses textes
        N(24, 0, { const int i = int(f.nombre()); f.prendre(); const auto* c = w.cas(); f.laisser(m.ecrire(c && i >= 0 && size_t(i) < c->textes.size() ? c->textes[size_t(i)] : "")); });
        N(6, 95, { const uint32_t b = f.prendre(), a = f.prendre(); f.laisser(a != b ? 1.f : 0.f); });      // différent (0x4786C0) ; 6.96 est l'égalité
        // --- rayons : tirer de a vers b et lire ce qui est touché
        N(0, 54, { const V3 b = f.vecteur(), a = f.vecteur(); while (w.rayons_.size() > 32) w.rayons_.erase(w.rayons_.begin()); const uint32_t n = Monde::RAYON + w.prochain_++; w.rayons_[n] = {a, b, b, {0, 1, 0}}; f.laisser(n); });
        N(0, 74, { w.rayons_.erase(f.prendre()); });
        N(12, 0, {
            f.nombre(); f.nombre(); auto r = w.rayons_.find(f.prendre()); bool touche = false;
            if (r != w.rayons_.end() && w.terrain) {
                const V3 d = r->second.b - r->second.a; Impact i;
                if (Monde::norme(d) > 0.01f && w.terrain->collision.rayon(r->second.a, d, Monde::norme(d), i)) { touche = true; r->second.touche = i.point; r->second.normale = i.normale; }
            }
            f.laisser(touche ? 1.f : 0.f);
        });
        N(12, 2, { auto r = w.rayons_.find(f.prendre()); f.laisser(r != w.rayons_.end() ? r->second.b : V3()); });
        N(12, 3, { auto r = w.rayons_.find(f.prendre()); f.laisser(r != w.rayons_.end() ? r->second.normale : V3{0, 1, 0}); });
        N(12, 4, { auto r = w.rayons_.find(f.prendre()); f.laisser(r != w.rayons_.end() ? r->second.touche : V3()); });
        N(12, 5, { auto r = w.rayons_.find(f.prendre()); f.laisser(r != w.rayons_.end() ? r->second.a : V3()); });
        N(12, 6, { const V3 v = f.vecteur(); auto r = w.rayons_.find(f.prendre()); if (r != w.rayons_.end()) r->second.b = v; });
        N(12, 7, { const V3 v = f.vecteur(); auto r = w.rayons_.find(f.prendre()); if (r != w.rayons_.end()) r->second.a = v; });
        N(0, 212, { f.laisser(std::sin(f.nombre())); });
        N(0, 136, { f.laisser(f.prendre()); });           // sa fiche d'intelligence : la même entité, vue autrement (voir porteur())
        // --- présence : « banni » = figé, invisible, sans intelligence
        N(6, 131, { const uint32_t pere = f.prendre(), n = f.prendre(); if (auto* e = w.entite(n)) { const V3 q = w.position(n); const bool objet = pere >> 24 == Monde::PARTIE >> 24 || pere >> 24 == Monde::PIECE >> 24; e->parent = w.entite(pere) || pere == w.heros_ || objet ? pere : 0; if (!e->acteur) e->p = e->parent ? w.tourner(e->parent, q - w.position(e->parent), true) : q; } });      // change de porteur sans bouger
        N(6, 46, { if (auto* e = w.entite(f.prendre())) e->endormi = true; });
        N(6, 48, { if (auto* e = w.entite(f.prendre())) e->endormi = false; });
        N(6, 56, { const std::string n = majuscules(m.texte(f.prendre())); const uint32_t h = f.prendre(); const auto* v = w.vehicules.trouver(h); if (h == w.heros_) f.laisser(w.reglages.count(n) ? w.reglages[n] : 0.f); else f.laisser(v && n == "SPEED_MODIFIER" ? v->facteur : n == "SPEED_MODIFIER" ? 1.f : 0.f); });
        N(6, 55, {
            const std::string n = majuscules(m.texte(f.prendre())), c = majuscules(m.texte(f.prendre())); const uint32_t h = f.prendre(); auto* e = w.entite(h);
            const auto* v = w.vehicules.trouver(h);
            for (const auto& k : w.comportements_) {              // une intelligence écrite en script répond elle-même
                uint32_t r = 0;
                if (k.second.entite == h && c == "SCRIPTED_" + k.second.nom && n != "PRIORITY_MOD" && m.demander(k.second.instance, "get_num(", {m.ecrire(n)}, r)) { f.laisser(r); return true; }
            }
            if (v && n == "TRAFFIC_GOTO_ACTIVE") f.laisser(v->ordre != Vehicule::ARRETE ? 1.f : 0.f);
            else if (v && n == "IS_IN_INTERSECTION") f.laisser(0.f);
            else if (n == "IS_IN_SERVICE" && c.find("_CHASE") != std::string::npos) f.laisser(w.en_cavale(h) ? 1.f : 0.f);
            else if (n == "IS_IN_SERVICE" && e && e->modele == "WOODENDUMMY") f.laisser(e->variables[c + "." + n]);      // tenir_arcade()
            else if (n == "IS_IN_SERVICE" && (c == "WEB_TRAP" || c == "WEB_YANK" || c == "GRAPPLE")) {      // tenu, ligoté ou lancé par notre toile
                const Adversaire* a = e && e->engage && w.combat ? w.combat->trouver(h) : nullptr;
                f.laisser(a && (a->etat == Adversaire::ENGLUE || a->etat == Adversaire::PROJETE) ? 1.f : 0.f);
            } else if (n == "REACHED_FINAL_DESTINATION") f.laisser(!w.en_cavale(h) && !w.en_route(h) ? 1.f : 0.f);
            else f.laisser(e && e->variables.count(c + "." + n) ? e->variables[c + "." + n] : 0.f);
        });
        N(6, 98, { const float vite = f.nombre(); const V3 v = f.vecteur(); if (auto* e = w.entite(f.prendre())) if (scal(v, v) > 0.01f) e->elan = unite(v) * std::min(12.f, vite * 0.7f); });      // lancé dans cette direction
        // --- personnes que l'on porte : le service « grapple » rend quelqu'un transportable
        N(6, 12, { const std::string n = majuscules(m.texte(f.prendre())); if (auto* e = w.entite(f.prendre())) if (n == "GRAPPLE") e->portable = false; });
        N(3, 26, { f.prendre(); f.laisser(w.porte_ ? 1.f : 0.f); });
        N(6, 9, { if (f.prendre() == w.heros_) w.lacher(); });
        N(3, 23, { const V3 v = f.vecteur(); const uint32_t n = w.porteur(f.prendre()); const V3 d = v - w.position(n); f.laisser(std::atan2(d.x, d.z)); });       // l'angle vers un point
        N(3, 2, { const float a = f.nombre(); const uint32_t n = w.porteur(f.prendre()); w.regarder(n, w.position(n) + V3{std::sin(a), 0, std::cos(a)}); });
        N(3, 12, { const uint32_t a = f.prendre(), n = w.porteur(f.prendre()); if (w.position(a).y || a == w.heros_) w.regarder(n, w.position(a)); });
        N(6, 157, {                                       // joue une animation du disque par son nom, et attend sa fin
            f.nombre(); const int drapeaux = int(f.nombre()); f.nombre(); const std::string g = majuscules(m.texte(f.prendre())); const uint32_t n = f.prendre();
            if (!f.reprise) {
                f.compte = 0; w.jouer(n, g, drapeaux & 4);
                if (g == "WDATTACK") w.retards_.push_back({0.22f, n, "entity::ATTACK"});      // le maillet s'abat
                return false;
            }
            f.compte += m.dt;
            if (f.compte < 0.3f || (f.compte < 8 && !w.geste_fini(n))) return false;
        });
        // --- véhicules
        N(0, 46, { const float r = f.nombre(); const V3 v = f.vecteur(); if (w.foule) w.foule->degager(v, r); });
        N(0, 44, { const float r = f.nombre(); const V3 v = f.vecteur(); if (w.foule) w.foule->degager(v, r, true); });
        N(0, 119, {                                       // la chaussée la plus proche : le point, puis un point plus loin sur la voie
            auto l = w.vecteurs_.find(f.prendre()); const V3 v = f.vecteur(); f.nombre(); V3 ou = v, sens{0, 0, 1};
            if (w.terrain) Vehicules::sur_une_voie(*w.terrain, v, ou, sens);
            if (l != w.vecteurs_.end()) { l->second.push_back(ou); l->second.push_back(ou + sens); }
        });
        N(6, 129, { const float v = f.nombre(); const uint32_t n = f.prendre(); std::string p; if (auto* a = w.piece_auto(n, p)) { if (v != 0) a->cachees.insert(p); else a->cachees.erase(p); a->refaire = true; } });
        N(6, 25, { f.nombre(); const bool presse = f.nombre() != 0; const float vite = f.nombre(); const V3 v = f.vecteur(); if (auto* a = w.vehicules.trouver(f.prendre())) {
            // Le deuxième apprentissage donne sa rue point par point : quand la voie est libre, on y va, plutôt que de faire le tour du pâté.
            if (a->course > 0 && w.terrain && w.vehicules.tout_droit(*a, v, w.terrain)) {}
            else w.vehicules.rouler(*a, v, vite, presse);
        } });
        N(6, 24, { const uint32_t autre = f.prendre(); if (auto* a = w.vehicules.trouver(f.prendre())) w.vehicules.suivre(*a, autre); });
        N(6, 26, { if (auto* a = w.vehicules.trouver(f.prendre())) w.vehicules.arreter(*a); });
        N(6, 50, { if (auto* a = w.vehicules.trouver(f.prendre())) a->combat = true; });
        N(6, 47, { const uint32_t n = f.prendre(); if (auto* a = w.vehicules.trouver(n)) a->combat = false; if (w.monture_ == n) w.descendre(); });
        N(6, 121, { for (int k = 0; k < 6; k++) f.nombre(); const float pv = f.nombre(); const int k = int(f.nombre()); if (auto* a = w.vehicules.trouver(f.prendre())) if (k >= 0 && k < 3) a->noeuds[k] = pv; });
        N(0, 117, { f.laisser(w.monture_ ? float(w.noeud_) : -1.f); });
        N(0, 24, { w.jauge_ = f.prendre(); });
        N(0, 76, { w.jauge_ = 0; });
        N(6, 65, { f.nombre(); f.nombre(); const int place = int(f.nombre()); const uint32_t a = f.prendre(), n = f.prendre(); w.monter(n, a, place); });
        N(6, 70, { w.sortir(f.prendre()); });
        N(6, 81, { f.laisser(w.vehicules.trouver(f.prendre()) ? 1.f : 0.f); });
