        // --- voix : 6.14 à 6.18 lancent, 6.27 à 6.31 attendent la fin ; un nom, ou un groupe où l'on tire au sort
        N(6, 142, { const std::string p = m.texte(f.prendre()); const uint32_t n = f.prendre(); if (n == w.heros_) w.heros_voix_.prefixe = p; else if (auto* e = w.entite(n)) e->prefixe = p == "nobody_here" ? "" : p; });
        N(6, 64, { auto* e = w.entite(f.prendre()); f.laisser(e ? float(e->variante) : 0.f); });      // laquelle de ses tenues : la voix va avec
        N(6, 14, { f.nombre(); const std::string g = m.texte(f.prendre()); w.dire_groupe(f.prendre(), g, false); });
        N(6, 15, { f.nombre(); const std::string s = m.texte(f.prendre()); w.dire(f.prendre(), s); });
        N(6, 17, { f.nombre(); const std::string g = m.texte(f.prendre()); w.dire_groupe(f.prendre(), g, false); });
        N(6, 18, { for (int k = 0; k < 6; k++) f.prendre(); const std::string g = m.texte(f.prendre()); w.dire_groupe(f.prendre(), g, true); });
        N(6, 27, { f.nombre(); const std::string s = m.texte(f.prendre()); const uint32_t e = f.prendre(); if (!f.reprise) w.dire(e, s); return ici(f, w.parleur_ == e ? f.compte + w.parole_ : 0, m.dt); });
        N(6, 29, { f.nombre(); const std::string g = m.texte(f.prendre()); const uint32_t e = f.prendre(); if (!f.reprise && !w.dire_groupe(e, g, true)) return true; return ici(f, w.parleur_ == e ? f.compte + w.parole_ : 0, m.dt); });
        N(6, 30, { for (int k = 0; k < 6; k++) f.prendre(); const std::string g = m.texte(f.prendre()); const uint32_t e = f.prendre(); if (!f.reprise && !w.dire_groupe(e, g, true)) return true; return ici(f, w.parleur_ == e ? f.compte + w.parole_ : 0, m.dt); });
        N(6, 31, { f.nombre(); const std::string s = m.texte(f.prendre()); const uint32_t e = f.prendre(); if (!f.reprise) w.dire(e, s); if (!ici(f, w.parleur_ == e ? f.compte + w.parole_ : 0, m.dt)) return false; f.laisser(1.f); });
        // --- échanges : une réplique (qui, quoi, à qui de parler), un échange entre deux personnages, une liste d'échanges
        N(0, 60, { const float n = f.nombre(); const std::string s = m.texte(f.prendre()); const uint32_t e = f.prendre(); while (w.repliques_.size() > 512) w.repliques_.erase(w.repliques_.begin()); const uint32_t k = Monde::REPLIQUE + w.prochain_++; w.repliques_[k] = {e, s, n}; f.laisser(k); });
        N(0, 61, {
            const int n = int(borner(f.nombre(), 0, 64));
            std::vector<uint32_t> x(size_t(n), 0u);
            for (int k = n - 1; k >= 0; k--) x[size_t(k)] = f.prendre();
            auto reel = [&](size_t k) { float v = 0; if (k < x.size()) std::memcpy(&v, &x[k], 4); return v; };
            Monde::Echange c;
            if (n >= 6) { c.a = x[0]; c.b = x[1]; c.seuil = reel(2); c.fois = int(reel(3)); c.poids = reel(4); for (size_t k = 6; k < x.size(); k++) c.lignes.push_back(x[k]); }
            while (w.echanges_.size() > 128) w.echanges_.erase(w.echanges_.begin());
            const uint32_t k = Monde::ECHANGE + w.prochain_++;
            w.echanges_[k] = c;
            f.laisser(k);
        });
        N(0, 62, { while (w.listes_.size() > 64) w.listes_.erase(w.listes_.begin()); const uint32_t n = Monde::LISTE + w.prochain_++; w.listes_[n]; f.laisser(n); });
        N(27, 0, { const auto r = w.repliques_.find(f.prendre()); f.laisser(r != w.repliques_.end() ? r->second.qui : 0u); });
        N(27, 1, { const auto r = w.repliques_.find(f.prendre()); f.laisser(r != w.repliques_.end() ? r->second.tour : 0.f); });
        N(27, 2, { const auto r = w.repliques_.find(f.prendre()); f.laisser(m.ecrire(r != w.repliques_.end() ? r->second.quoi : std::string())); });
        N(28, 0, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->b : 0u); });
        N(28, 1, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->a : 0u); });
        N(28, 2, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->vie : 0.f); });
        N(28, 3, { const auto* e = w.echange(f.prendre()); f.laisser(e ? float(e->fois) : 0.f); });
        N(28, 4, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->seuil : 0.f); });
        N(28, 5, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->cumul : 0.f); });
        N(28, 6, { const int k = int(f.nombre()); const auto* e = w.echange(f.prendre()); f.laisser(e && k >= 0 && size_t(k) < e->lignes.size() ? e->lignes[size_t(k)] : 0u); });
        N(28, 7, { const auto* e = w.echange(f.prendre()); f.laisser(e ? float(e->dits) : 0.f); });
        N(28, 8, { const auto* e = w.echange(f.prendre()); f.laisser(e ? float(e->lignes.size()) : 0.f); });
        N(28, 9, { const auto* e = w.echange(f.prendre()); f.laisser(e ? e->poids : 0.f); });
        N(28, 10, { if (auto* e = w.echange(f.prendre())) e->dits++; });
        N(28, 11, { const float v = f.nombre(); if (auto* e = w.echange(f.prendre())) e->vie = v; });
        N(28, 12, { const float v = f.nombre(); if (auto* e = w.echange(f.prendre())) e->cumul = v; });
        N(29, 0, { const uint32_t e = f.prendre(); auto l = w.listes_.find(f.prendre()); if (l != w.listes_.end() && l->second.size() < 256) l->second.push_back(e); });
        N(29, 1, { auto l = w.listes_.find(f.prendre()); if (l != w.listes_.end()) l->second.clear(); });
        N(29, 2, { const int i = int(f.nombre()); auto l = w.listes_.find(f.prendre()); f.laisser(l != w.listes_.end() && i >= 0 && size_t(i) < l->second.size() ? l->second[size_t(i)] : 0u); });
        N(29, 3, { auto l = w.listes_.find(f.prendre()); f.laisser(l != w.listes_.end() ? float(l->second.size()) : 0.f); });
        N(16, 4, { const float v = f.nombre(); auto l = w.nombres_.find(f.prendre()); if (l != w.nombres_.end()) l->second.erase(std::remove(l->second.begin(), l->second.end(), v), l->second.end()); });
        N(16, 6, { const float v = f.nombre(); const int i = int(f.nombre()); auto l = w.nombres_.find(f.prendre()); if (l != w.nombres_.end() && i >= 0 && size_t(i) < l->second.size()) l->second[size_t(i)] = v; });
