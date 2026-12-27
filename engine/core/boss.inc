        // --- personnages à part : trajets, rythme, attente (inclus à la fin par monde.cpp : ces fonctions remplacent les précédentes)
        N(6, 132, { const std::string t = m.texte(f.prendre()); w.suivre(f.prendre(), t); });
        N(6, 145, {                                       // le temps passe plus ou moins vite pour lui
            const float v = f.nombre(); const uint32_t n = f.prendre();
            if (n == w.heros_) { w.fige = v < 0.01f; return true; }
            if (auto* e = w.entite(n)) if (e->boss) e->boss->rythme = borner(v, 0, 5);
        });
        N(6, 150, { const uint32_t n = f.prendre(); if (n == w.heros_) w.fige = true; else if (auto* e = w.entite(n)) e->suspendu = true; });
        N(6, 151, { const uint32_t n = f.prendre(); if (n == w.heros_) w.fige = false; else if (auto* e = w.entite(n)) e->suspendu = false; });
        N(0, 174, { w.plans_.push_back(m.texte(f.prendre())); w.plans_joues_.push_back(w.plans_.back()); for (auto& e : w.entites_) if (e.second.boss) e.second.boss->place = false; });
        N(6, 103, { const uint32_t n = f.prendre(); f.laisser(n != w.heros_ || w.etat_ == Joueur::SOL ? 1.f : 0.f); });      // a-t-il les pieds par terre ?
        // Un voleur monte en voiture : sans les gestes, il disparaît au bout d'un instant et le script est prévenu.
        N(6, 65, {
            f.nombre(); f.nombre(); const int place = int(f.nombre()); const uint32_t a = f.prendre(), n = f.prendre();
            if (w.vehicules.trouver(a)) { w.monter(n, a, place); return true; }
            if (auto* e = w.entite(n)) { e->suspendu = true; w.montees_.push_back({n, 1.5f}); }
        });
        // « Ce quartier est-il là ? » Les arènes sous la ville sont en plusieurs salles et le script attend les voisines sans les demander :
        // la question vaut demande (hypothèse ; dans le jeu, les salles contiguës se chargent d'elles-mêmes).
        N(0, 147, {
            const int n = int(f.nombre()); const bool la = !w.transport && w.la(n);
            if (!la && n >= 5100 && n < 5900 && w.en_histoire()) w.salles_voulues.insert(w.nom_salle(n));
            f.laisser(la ? 1.f : 0.f);
        });
        N(6, 117, {                                       // un point donné à une intelligence : TETHER_POINT, le piquet dont il ne s'éloigne pas
            const V3 v = f.vecteur(); const std::string n = majuscules(m.texte(f.prendre())), s = majuscules(m.texte(f.prendre()));
            const uint32_t h = f.prendre();
            if (auto* e = w.entite(h)) { e->champs[s + "." + n] = v; if (n == "JUMPY_GOTO_POS" && e->boss) w.bondir(h, v); }
        });
        N(6, 3, {                                         // met une intelligence en service ; « grapple » rend quelqu'un transportable
            const std::string s = majuscules(m.texte(f.prendre())); auto* e = w.entite(f.prendre());
            if (e && e->boss && !(e->priorites[s] > 0)) e->priorites[s] = 1;
            if (e && s == "GRAPPLE" && e->acteur) e->portable = true;
        });
        // L'arme d'un chef : 3.21 la nomme, 11.0 la lui fait lâcher, 11.1 la lance ; elle dit quand elle touche terre.
        N(3, 21, {
            f.prendre(); const uint32_t n = w.porteur(f.prendre()); auto* e = w.entite(n);
            if (!e || !e->boss || e->modele != "RHINO") { f.laisser(0u); return true; }
            if (!e->boss->arme || !w.entite(e->boss->arme)) {
                const uint32_t x = w.creer("items\\entities\\itm_rhweapon", "", e->script);
                e = w.entite(n);
                e->boss->arme = x;
                if (auto* o = w.entite(x)) { o->visible = false; o->p = e->p + V3{0, 1.2f, 0} + V3{e->avant.x, 0, e->avant.z}; }
            }
            f.laisser(e->boss->arme);
        });
        N(11, 0, { const uint32_t n = f.prendre(); if (auto* e = w.entite(n)) { e->parent = 0; e->visible = true; } f.laisser(n); });
        N(11, 1, { const float vite = f.nombre(); const V3 v = f.vecteur(); if (auto* e = w.entite(f.prendre())) { e->elan = v * vite; e->visible = true; e->rebond = true; e->vitesse = 5; e->variables["ENABLED"] = e->variables["GRAVITY"] = 1; } });
