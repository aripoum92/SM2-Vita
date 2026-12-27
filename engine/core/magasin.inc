        // --- le magasin d'améliorations (inclus par monde.cpp ; voir magasin.hpp)
        N(0, 6, {                                          // un article de plus
            Magasin::Article a;
            a.image = majuscules(m.texte(f.prendre()));
            const std::string etat = m.texte(f.prendre()), prix = m.texte(f.prendre());
            f.prendre();                                   // plafond : « gv_holder », toujours vide, ou le plein de santé
            a.variable = m.texte(f.prendre());
            a.genre = int(f.nombre()); a.details = int(f.nombre()); a.nom = int(f.nombre()); a.rayon = int(f.nombre()); a.comptoir = int(f.nombre());
            int g[3] = {};
            if (w.magasin.variable(a.variable, g[0], a.valeur) && w.magasin.variable(prix, g[1], a.prix) && w.magasin.variable(etat, g[2], a.etat) && g[0] == 1 && g[1] == 1 && g[2] == 1) w.magasin.inscrire(a);
        });
        N(0, 39, { w.magasin.rayon_ = int(f.nombre()); w.magasin.comptoir_ = int(f.nombre()); w.magasin.demande = w.magasin.pret(); });
        N(0, 7, { const int icone = int(f.nombre()); const V3 v = f.vecteur(); w.magasin.lieux_.push_back({v, icone, true}); f.laisser(float(w.magasin.lieux_.size() - 1)); });
        N(0, 209, { const bool v = f.nombre() != 0; const int n = int(f.nombre()); if (n >= 0 && size_t(n) < w.magasin.lieux_.size()) w.magasin.lieux_[size_t(n)].visible = v; });
        // --- la mission 2 (TUTORIAL_01) : elle apprend à se balancer, puis envoie au magasin
        N(0, 196, { const float v = f.nombre(); if (v > 0) w.rythme = std::min(1.f, v); });          // vitesse du temps
        N(0, 295, {                                        // la même, atteinte en t secondes ; attend d'y être
            const float t = f.nombre(), v = f.nombre();
            if (t <= 0) { w.rythme = borner(v, 0.001f, 1); return true; }
            if (!f.reprise) f.compte = w.rythme;           // d'où l'on part
            const float pas = (v - f.compte) * m.dt / t;
            w.rythme = std::fabs(v - w.rythme) <= std::fabs(pas) + 1e-4f ? v : borner(w.rythme + pas, 0.001f, 1);
            if (w.rythme != v) return false;
        });
        N(0, 122, { f.laisser(m.texte(f.prendre()) == "opt_easy_swinging" && w.balancement_facile ? 1.f : 0.f); });
        N(0, 239, { f.laisser(w.etat_ == Joueur::AIR ? 1.f : 0.f); });
        N(0, 68, { const V3 b = f.vecteur(), a = f.vecteur(); f.laisser(vect(a, b)); });
        N(0, 167, { const V3 v = f.vecteur(); f.laisser(Monde::norme(v) > 1e-4f ? v * (1 / Monde::norme(v)) : v); });
        N(0, 101, { f.laisser(f.vecteur()); });             // sans doute le point praticable le plus proche (hypothèse)
