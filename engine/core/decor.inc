        // Objets du décor (decor.cpp) : parties, déclencheurs en boîte, mouvements.
        N(0, 107, { const uint32_t n = f.prendre(); const auto* e = n >> 24 == Monde::PARTIE >> 24 ? w.entite(Monde::ENTITE + (n >> 5 & 0x7FFFF)) : nullptr;
            if (!e || !e->decor || (n & 31) >= e->decor->objet.parties.size() || e->decor->objet.parties[n & 31].zone.vide()) { f.laisser(0u); return true; }
            const uint32_t d = Monde::DECLENCHEUR + w.prochain_++;
            Monde::Declencheur x; x.script = f.prog->code.nom; x.entite = n; x.zone = e->decor->objet.parties[n & 31].zone;
            w.declencheurs_[d] = x; f.laisser(d); });
        // Un déclencheur nommé d'un quartier (0.109) ou de là où tourne le script (0.108). « water » : le jeu s'en sert pour les noyades, réglées ici.
        // La barre démesurée de Mysterio : montrée ou cachée, puis remplie ou vidée en tant de secondes par couche (il y en a trois).
        N(0, 280, { w.grande_vie = f.nombre() != 0 ? 0.f : -1.f; w.grande_vie_pas = 0; });
        N(0, 99, { const float v = f.nombre(); w.grande_vie_pas = v != 0 ? 1 / v : 0; });
        // La jauge d'un boss : (genre, objet, ?) la montre, 0.276(0) la retire. Genres vus : 0 Octopus, 5 Shocker, 6 Mysterio.
        N(0, 275, { f.prendre(); w.compteurs[0].visible = false; w.jauge_objet_ = f.prendre(); w.jauge_genre_ = int(f.nombre()); });
        N(0, 276, { if (f.nombre() == 0) { w.jauge_objet_ = 0; w.compteurs[0].visible = false; } });
        N(6, 128, { const float v = f.nombre(); if (auto* e = w.entite(f.prendre())) e->intouchable = v != 0; });
        N(0, 108, { f.laisser(w.zone_nommee(f.prog->code.nom, majuscules(m.texte(f.prendre())), -1)); });
        N(0, 109, { const std::string s = majuscules(m.texte(f.prendre())); f.laisser(w.zone_nommee(f.prog->code.nom, s, int(f.nombre()))); });
        N(31, 2, { auto d = w.declencheurs_.find(f.prendre()); f.laisser(d != w.declencheurs_.end() ? d->second.qui ? d->second.qui : w.heros_ : 0u); });      // qui l'a franchi
        N(31, 9, { const float v = f.nombre(); auto d = w.declencheurs_.find(f.prendre()); if (d != w.declencheurs_.end()) d->second.tous = v != 0; });      // les autres aussi le déclenchent
        N(31, 3, { auto d = w.declencheurs_.find(f.prendre()); const uint32_t l = Monde::LISTE + w.prochain_++; auto& v = w.listes_[l]; if (w.listes_.size() > 200) { w.listes_.erase(w.listes_.begin()); } if (d != w.declencheurs_.end() && d->second.dedans) w.listes_[l].push_back(w.heros_); (void)v; f.laisser(l); });
        N(31, 5, { const float v = f.nombre(); auto d = w.declencheurs_.find(f.prendre()); if (d != w.declencheurs_.end()) d->second.actif = v != 0; });
        N(6, 96, { const uint32_t a = f.prendre(); const uint32_t b = f.prendre(); f.laisser(a == b ? 1.f : 0.f); });
        N(6, 161, { const float t = f.nombre(); const V3 v = f.vecteur(); const uint32_t n = f.prendre(); if (!f.reprise) w.mouvoir(n, w.repere_de(n, v), V3(), 0, t); return w.patienter(f, t); });      // dans le repère de l'objet
        N(6, 162, { const float t = f.nombre(); const V3 v = f.vecteur(); const uint32_t n = f.prendre(); if (!f.reprise) { if (n == w.marky_) { auto& c = w.marky_vue_; if (t > 0.01f) { c.delta = v; c.duree = c.reste = t; } else { c.oeil = c.oeil + v; c.reste = 0; } } else w.mouvoir(n, v, V3(), 0, t); } return w.patienter(f, t); });
        // Tourner autour d'un point : (objet, point, axe, angle, durée). Comme les trois autres, elle rend la main au script à la fin du mouvement.
        N(6, 159, { const float t = f.nombre(), a = f.nombre(); const V3 axe = f.vecteur(), o = f.vecteur(); const uint32_t n = f.prendre(); if (!f.reprise) w.mouvoir(n, V3(), axe, a, t, &o); return w.patienter(f, t); });
        N(0, 81, { const V3 b = f.vecteur(); const V3 a = f.vecteur(); f.laisser(scal(a, b)); });
        N(0, 226, { w.recul = borner(f.nombre() / 4, 0.3f, 2); });       // distance de la caméra : 4 dehors, 2 dans un intérieur
        // Répliques : 6.16 lance, 6.28 lance et attend, 6.10 parle-t-il encore ?, 6.23 le fait taire.
        N(6, 16, { for (int k = 0; k < 6; k++) f.prendre(); const std::string n = m.texte(f.prendre()); w.dire(f.prendre(), n); });
        N(6, 28, {
            float x[6]; for (float& v : x) v = f.nombre(); const std::string n = m.texte(f.prendre()); const uint32_t e = f.prendre();
            if (!f.reprise) w.dire(e, n);
            (void)x; if (!ici(f, w.parleur_ == e ? f.compte + w.parole_ : 0, m.dt)) return false;
        });
        N(6, 10, { const uint32_t e = f.prendre(); f.laisser(w.parole_ > 0 && w.parleur_ == e ? 1.f : 0.f); });
        N(6, 23, { if (f.prendre() == w.parleur_ && w.parole_ > 0) { w.parole_ = 0; if (w.bruiteur) w.bruiteur->taire(); } });
        N(0, 136, { const uint32_t e = f.prendre(); uint32_t ia = 0; for (const auto& c : w.comportements_) if (c.second.entite == e) { ia = c.first; break; } f.laisser(ia ? ia : e); });
        N(6, 114, { const V3 v = f.vecteur(); w.regarder(f.prendre(), v); });      // se tourner vers un point
