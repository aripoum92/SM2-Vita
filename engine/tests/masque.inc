// Masque des immeubles et découpage des lots : ce qui est écarté doit vraiment être caché, et aucun triangle ne doit se perdre.
static void masque() {
    auto coupe = [](const Immeuble& b, V3 o, V3 c) {      // le segment traverse-t-il l'immeuble ?
        const float a = b.angle * 0.0174532925f, k = std::cos(a), s = std::sin(a);
        auto ici = [&](V3 p) { const V3 d = p - b.base; return V3{d.x * k + d.z * s, d.y, d.z * k - d.x * s}; };
        const V3 p = ici(o), v = ici(c) - p;
        const float bas[3] = {-b.cote / 2, -1e6f, -b.profondeur / 2}, haut[3] = {b.cote / 2, b.hauteur, b.profondeur / 2}, q[3] = {p.x, p.y, p.z}, w[3] = {v.x, v.y, v.z};
        float t0 = 0, t1 = 1;
        for (int i = 0; i < 3; i++) {
            if (std::fabs(w[i]) < 1e-9f) { if (q[i] < bas[i] || q[i] > haut[i]) return false; continue; }
            const float x = (bas[i] - q[i]) / w[i], y = (haut[i] - q[i]) / w[i];
            t0 = std::max(t0, std::min(x, y)); t1 = std::min(t1, std::max(x, y));
        }
        return t0 <= t1;
    };
    auto boite = [](V3 c, float r, float h) { Boite b; b.ajouter({c.x - r, c.y, c.z - r}); b.ajouter({c.x + r, c.y + h, c.z + r}); return b; };
    Masque m;
    m.preparer({0, 2, 0});
    m.poser({{0, 0, 60}, 40, 20, 50, 0, 0});
    m.fermer();
    verifier("derrière un immeuble : caché", m.cache(boite({0, 0, 120}, 5, 20)));
    verifier("plus haut que lui, devant, à côté ou dans le dos : visible", !m.cache(boite({0, 0, 120}, 5, 150)) && !m.cache(boite({0, 0, 30}, 5, 5)) && !m.cache(boite({80, 0, 120}, 5, 20)) && !m.cache(boite({0, 0, -120}, 5, 20)));
    m.preparer({0, 100, 0});
    m.poser({{0, 0, 60}, 40, 20, 50, 0, 0});
    m.fermer();
    verifier("vu de haut : la rue au pied, de l'autre côté, est cachée ; au loin, non", m.cache(boite({0, 0, 100}, 4, 2)) && !m.cache(boite({0, 0, 300}, 4, 2)));

    std::mt19937 g(5);
    auto h = [&](float a, float b) { return a + (b - a) * float(g() % 100000) / 100000.f; };
    int caches = 0, faux = 0;
    for (int n = 0; n < 400; n++) {
        const V3 o{0, h(1, 120), 0};
        std::vector<Immeuble> l;
        m.preparer(o);
        for (int i = 0; i < 25; i++) {
            const float a = h(0, 6.283f), r = h(35, 300);
            l.push_back({{std::sin(a) * r, 0, std::cos(a) * r}, h(10, 45), h(10, 45), h(8, 150), h(0, 90), 0});
            m.poser(l.back());
        }
        m.fermer();
        for (int i = 0; i < 60; i++) {
            const float a = h(0, 6.283f), r = h(20, 500);
            const Boite b = boite({std::sin(a) * r, 0, std::cos(a) * r}, h(1, 12), h(1, 60));
            if (!m.cache(b)) continue;
            caches++;
            bool bon = true;
            for (int k = 0; k < 8; k++) {
                const V3 c{k & 1 ? b.max.x : b.min.x, k & 2 ? b.max.y : b.min.y, k & 4 ? b.max.z : b.min.z};
                bool arrete = false;
                for (const Immeuble& x : l) arrete = arrete || coupe(x, o, c);
                bon = bon && arrete;
            }
            faux += !bon;
        }
    }
    verifier("au hasard : ce qui est écarté l'est à raison", caches > 2000 && faux * 1000 < caches);

    Lot l;
    for (int i = 0; i < 1000; i++) {
        const float x = h(-150, 150), z = h(-150, 150);
        for (int k = 0; k < 3; k++) { SommetRendu s{}; s.x = x + float(k); s.z = z + float(k == 1); l.sommets.push_back(s); l.indices.push_back(uint16_t(i * 3 + k)); }
    }
    std::vector<uint16_t> avant = l.indices;
    trancher(l);
    uint32_t suite = 0;
    bool dedans = l.tranches.size() > 20;
    for (const Tranche& t : l.tranches) {
        dedans = dedans && t.debut == suite && t.boite.max.x - t.boite.min.x < 53 && t.boite.max.z - t.boite.min.z < 53;
        for (uint32_t k = t.debut; k < t.debut + t.nombre; k++) { const SommetRendu& s = l.sommets[l.indices[k]]; dedans = dedans && s.x >= t.boite.min.x && s.x <= t.boite.max.x; }
        suite += t.nombre;
    }
    std::vector<uint16_t> apres = l.indices;
    std::sort(apres.begin(), apres.end());
    verifier("un lot en cases garde tous ses triangles", dedans && suite == 3000 && apres == avant);
    Lot vide;
    trancher(vide);
    verifier("un lot vide reste vide", vide.tranches.empty());
}
