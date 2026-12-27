        // --- les jeux de la salle d'arcade : tableau de score et mannequins armés (inclus par monde.cpp)
        N(0, 13, { w.arcade_ = Monde::Arcade(); w.arcade_.visible = f.nombre() != 0; w.compter_arcade(); });
        N(0, 14, { w.arcade_.record = int(f.nombre()); w.compter_arcade(); });
        N(0, 15, { w.arcade_.vies = int(f.nombre()); w.compter_arcade(); });
        N(0, 17, { w.arcade_.manche = int(f.nombre()); w.compter_arcade(); });
        N(0, 18, { w.arcade_.score = int(f.nombre()); w.compter_arcade(); });
        N(0, 248, { w.consigne.clear(); });                                  // l'invite de la borne s'efface
        N(3, 20, { f.prendre(); f.laisser(w.heros_); });                     // à qui il en veut
        N(3, 6, { f.prendre(); w.armes_.insert(w.porteur(f.prendre())); f.laisser(1u); });       // il sort son arme
        N(3, 22, { f.nombre(); f.laisser(w.armes_.count(w.porteur(f.prendre())) ? 1.f : 0.f); });
        N(3, 37, { const V3 v = f.vecteur(); f.nombre(); w.regarder(w.porteur(f.prendre()), v); });      // il vise
        N(3, 10, {                                                           // il tire
            f.nombre(); f.prendre();
            const uint32_t n = w.porteur(f.prendre());
            const V3 de = w.position(n) + V3{0, 0.4f, 0}, d = w.pieds_ + V3{0, 1, 0} - de;
            if (w.entite(n) && Monde::norme(d) > 1 && w.tirs_.size() < 24) w.tirs_.push_back({de + unite(d) * 0.8f, unite(d) * 24.f, 3, 0.16f, 1, false, n, {255, 220, 90, 255}});
            w.jouer(n, "WDFIRER", false);
            f.laisser(1u);
        });
        N(20, 1, { f.prendre(); f.laisser(w.arcade_.stick < -0.5f ? 1.f : 0.f); });       // manche à gauche, à droite
        N(20, 2, { f.prendre(); f.laisser(w.arcade_.stick > 0.5f ? 1.f : 0.f); });
        N(6, 34, { f.nombre(); const uint32_t n = f.prendre(); if (auto* e = w.entite(n)) if (!e->mort) { e->mort = true; e->visible = false; m.signaler(n, "entity::DESTROYED"); } });      // il disparaît
        N(6, 67, { f.prendre(); f.laisser(w.heros_); });                     // qui l'a frappé en dernier
        N(0, 10, { f.laisser(w.arcade_.temps); });                           // « combat aérien » : le chronomètre du mannequin
        N(0, 12, { w.arcade_.meilleur = f.nombre(); w.compter_arcade(); });
        N(0, 19, { w.arcade_.temps = std::max(0.f, f.nombre()); w.compter_arcade(); });
        N(0, 20, { w.arcade_.compte = false; });
        N(0, 21, { w.arcade_.compte = true; });
