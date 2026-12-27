        // --- l'histoire : ce que ses missions demandent au moteur (inclus par monde.cpp)
        N(0, 85, { w.affichage_ = f.nombre() != 0; });                                             // jauges, carte et repères
        N(0, 277, { w.passer = f.nombre() != 0; });                                                // « POUR PASSER », pendant une scène jouée dans le décor
        N(0, 25, { w.voile_vite = std::max(0.f, f.nombre()); w.voile_but = 0; });                  // l'image revient
        N(0, 26, { w.voile_vite = std::max(0.f, f.nombre()); w.voile_but = 1; });                  // fondu au noir
        N(0, 146, { f.laisser(std::fabs(w.voile - w.voile_but) > 0.01f ? 1.f : 0.f); });
        N(0, 106, { f.laisser(f.vecteur()); });
        N(0, 113, { const float mn = f.nombre(), h = f.nombre(); w.regler_heure(w.jour_file() ? 3 * 3600 : h * 3600 + mn * 60); });      // le survol : à 3 h quand il commence, d'après les couleurs du ciel du vrai jeu, plan par plan
        N(0, 204, { const float v = f.nombre(); if (v > 0) w.allure_jour_ = v;
            // L'horloge du disque part de minuit et file pendant le chargement du début : le survol s'ouvre sur le lever du soleil.
            if (w.jour_file()) w.regler_heure(3 * 3600); });                      // combien de fois plus vite que le vrai temps
        N(0, 140, { f.laisser(m.dt); });
        N(0, 166, { f.nombre(); const V3 v = f.vecteur(); if (!v.x && !v.y && !v.z) return true;      // place pas encore donnée par le script du toit du Bugle
            w.transport_ou = v; w.transport = true; w.apres_transport_ = 5; });
        N(0, 115, { f.laisser(float(m.fils_nommes(m.texte(f.prendre())))); });
        N(0, 293, { if (w.transport) return false; });                                             // attend que les quartiers soient là
        N(0, 168, {
            const std::string n = m.texte(f.prendre());
            if (!w.joue_films) return true;
            if (!f.reprise) { w.film = n; return false; }
            if (!w.film.empty()) return false;
        });
        N(0, 294, {
            const std::string n = m.texte(f.prendre());
            if (!w.joue_scenes) { w.plans_.clear(); return w.patienter(f, 0.5f); }      // les bancs : une scène dure toujours un peu, des scripts comptent dessus
            if (!f.reprise) { w.scene = n; w.plans_scene.swap(w.plans_); w.plans_.clear(); return false; }
            if (!w.scene.empty()) return false;
        });
        N(0, 174, { w.plans_.push_back(m.texte(f.prendre())); });                                  // un plan de plus pour la prochaine scène
        N(21, 0, { const int n = int(f.nombre()); const uint32_t o = f.prendre(); m.signaler(o, "script_mfg::SIGNAL_" + std::to_string(n)); });
        N(0, 35, { w.conte_.rate = true; });
        N(0, 33, { w.poursuite = f.nombre() != 0 ? 0.f : -1.f; });
        N(0, 155, { w.poursuite = -1; });
        N(0, 203, { const float v = f.nombre(); if (w.poursuite >= 0) w.poursuite = std::max(0.f, std::min(1.f, v)); });
        N(0, 238, { f.laisser(w.etat_ == Joueur::MUR ? 1.f : 0.f); });
        N(0, 240, { f.laisser(w.etat_ == Joueur::AIR ? 1.f : 0.f); });
        N(0, 87, {
            const bool oui = f.nombre() != 0;
            if (oui && !w.marky_vue_.active && w.marky_vue_.oeil.x == 0 && w.marky_vue_.oeil.z == 0) { w.marky_vue_.oeil = w.oeil_; w.marky_vue_.vers = w.oeil_ + w.axes_[2] * 5; }      // elle part de celle du joueur
            w.marky_vue_.active = oui; w.marky_vue_.libre = 0;
        });      // la caméra du script
        N(0, 78, { f.nombre(); w.marky_vue_.active = false; });                          // celle du jeu
        N(6, 39, { const V3 v = f.vecteur(); const uint32_t n = f.prendre(); if (n == w.marky_) w.marky_vue_.vers = v; if (auto* e = w.entite(n)) e->champs["VISEE"] = v; });
        N(6, 38, { const uint32_t n = f.prendre(); if (n == w.marky_) { f.laisser(w.marky_vue_.vers); return true; } auto* e = w.entite(n); f.laisser(e && e->champs.count("VISEE") ? e->champs["VISEE"] : V3()); });
        N(0, 127, { const int i = int(f.nombre()); const auto* c = w.cas(); f.laisser(c && i >= 0 && size_t(i) < c->plans.size() ? uint32_t(Monde::PLAN + unsigned(i)) : 0u); });
        N(13, 0, { const uint32_t n = f.prendre() - Monde::PLAN; const auto* c = w.cas(); f.laisser(c && n < c->plans.size() ? c->plans[n].cible : V3()); });
        N(13, 1, { const uint32_t n = f.prendre() - Monde::PLAN; const auto* c = w.cas(); f.laisser(c && n < c->plans.size() ? c->plans[n].oeil : V3()); });
        N(32, 0, { const V3 v = f.vecteur(); f.laisser(Monde::norme(v)); });
        N(32, 1, { const V3 v = f.vecteur(); f.laisser(scal(v, v)); });
