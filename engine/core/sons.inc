        // Les sons que les scripts tiennent (classe 23) : un nom ou un groupe, un porteur, un volume, puis jouer, fondre, arrêter. Les musiques passent
        // par la même porte ; le gestionnaire de CITY (« music_manager ») choisit celles de la ville et des missions, les scripts d'histoire les leurs.
        static auto creer_son = [](Monde& w, const Fil& f, const std::string& nom) {
            for (auto i = w.sons_.begin(); w.sons_.size() > 256 && i != w.sons_.end();) i = i->second.boucle || i->second.reste > 0 || i->first == w.musique_ || i->second.script == "CITY" ? std::next(i) : w.sons_.erase(i);
            const uint32_t n = Monde::SON + w.prochain_++;
            const size_t k = nom.find_last_of("\\/");
            w.sons_[n].nom = majuscules(k == std::string::npos ? nom : nom.substr(k + 1));
            w.sons_[n].script = f.prog->code.nom;
            return n;
        };
        static auto le_son = [](Monde& w, uint32_t n) -> Monde::Bruit* { auto i = w.sons_.find(n); return i == w.sons_.end() ? nullptr : &i->second; };
        static auto jouer_son = [](Monde& w, uint32_t n, const V3* ou, float fondu) {
            Monde::Bruit* s = le_son(w, n);
            if (!s || s->nom.empty() || !w.bruiteur) return;
            const Bruiteur::Genre g = w.bruiteur->genre(s->nom);
            s->reste = w.bruiteur->duree(s->nom);
            s->parle = g == Bruiteur::VOIX;
            if (g == Bruiteur::MUSIQUE_) { s->boucle = false; w.musique_ = n; w.bruiteur->jouer_musique(s->nom, s->volume, fondu); return; }
            if (s->parle) { w.bruiteur->parler(s->nom); return; }
            s->boucle = w.bruiteur->boucle(s->nom) || !s->nom.compare(0, 3, "LP_");
            const V3 p = ou ? *ou : s->entite && s->entite != w.heros_ ? w.position(s->entite) : V3();
            s->voix = w.bruiteur->jouer(s->nom, s->volume, ou || (s->entite && s->entite != w.heros_) ? &p : nullptr, s->boucle);
        };
        // Sous un volume nul, il s'arrête : les scripts ne le rallument jamais autrement qu'en le rejouant.
        static auto fondre_son = [](Monde& w, uint32_t n, float volume, float duree) {
            Monde::Bruit* s = le_son(w, n);
            if (!s || !w.bruiteur) return;
            s->volume = volume;
            if (n == w.musique_) { if (volume > 0) w.bruiteur->volume_musique(volume, duree); else { w.bruiteur->taire_musique(duree); w.musique_ = 0; } return; }
            if (volume > 0) return;
            if (s->parle) { if (s->reste > 0) w.bruiteur->taire(); } else if (s->voix >= 0) w.bruiteur->couper(s->voix);
            s->reste = 0; s->boucle = false; s->voix = -1;
        };
        N(0, 58, { f.laisser(creer_son(w, f, m.texte(f.prendre()))); });
        N(0, 59, { f.laisser(creer_son(w, f, m.texte(f.prendre()))); });                      // le même, lu au fil du disque
        N(0, 57, { f.laisser(creer_son(w, f, "")); });
        N(23, 15, { const std::string t = m.texte(f.prendre()); if (auto* s = le_son(w, f.prendre())) s->nom = majuscules(t); });
        N(23, 16, {                                                                          // un groupe de répliques de son porteur
            const std::string t = m.texte(f.prendre()); auto* s = le_son(w, f.prendre());
            if (!s) return true;
            Monde::Entite* e = s->entite == w.heros_ || !s->entite ? &w.heros_voix_ : w.entite(s->entite);
            if (e == &w.heros_voix_) e->numero = w.heros_;
            const std::string r = e ? w.replique_de(*e, t) : "";
            s->nom = r.empty() ? majuscules(t) : r;
        });
        N(23, 6, { auto* s = le_son(w, f.prendre()); f.laisser(s && !s->nom.empty() ? 1.f : 0.f); });
        N(23, 11, { const uint32_t e = f.prendre(); if (auto* s = le_son(w, f.prendre())) s->entite = e; });
        N(23, 17, { const float v = f.nombre(); const uint32_t n = f.prendre(); if (auto* s = le_son(w, n)) { s->volume = v; if (n == w.musique_ && w.bruiteur) w.bruiteur->volume_musique(v, 0.2f); } });
        N(23, 5, { auto* s = le_son(w, f.prendre()); f.laisser(s ? s->volume : 0.f); });
        N(23, 14, { const float h = f.nombre(); const uint32_t n = f.prendre(); if (auto* s = le_son(w, n)) { s->hauteur = h; if (n == w.musique_ && w.bruiteur) w.bruiteur->hauteur_musique(h); } });      // l'air de la pizzeria s'emballe
        N(23, 3, { auto* s = le_son(w, f.prendre()); f.laisser(s ? s->hauteur : 1.f); });
        N(23, 4, { const uint32_t n = f.prendre(); auto* s = le_son(w, n); f.laisser(s && (n == w.musique_ ? w.bruiteur && w.bruiteur->musique_en_cours() : s->boucle || s->reste > 0) ? 3.f : 5.f); });
        N(23, 7, { f.nombre(); jouer_son(w, f.prendre(), nullptr, 0.1f); });
        N(23, 8, { f.nombre(); const V3 p = f.vecteur(); jouer_son(w, f.prendre(), &p, 0.1f); });
        N(23, 0, { const float v = f.nombre(), d = f.nombre(); const uint32_t n = f.prendre(); if (auto* s = le_son(w, n)) s->volume = v; jouer_son(w, n, nullptr, d); });      // il monte en `d` secondes
        N(23, 1, { const float d = f.nombre(); fondre_son(w, f.prendre(), 0, d); });
        N(23, 2, { const float v = f.nombre(), d = f.nombre(); fondre_son(w, f.prendre(), v, d); });
        N(23, 18, { f.nombre(); fondre_son(w, f.prendre(), 0, 0.25f); });
        for (int k : {9, 10, 12, 13}) cible.native(23, k, [](Machine&, Fil& f, void*) -> bool { f.nombre(); f.prendre(); return true; });       // préparation et distances : réglées ici
