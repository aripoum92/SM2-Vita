// Objets du décor que les scripts animent : portes, plates-formes, machines. Leur géométrie est assemblée avec le quartier ;
// ici, leurs parties se déplacent, et leurs murs suivent.
#include "monde.hpp"
#include "facade.hpp"
#include <algorithm>
#include <cstring>

namespace sm2 {

namespace {

V3 place(const M4& m) { return {m.m[3][0], m.m[3][1], m.m[3][2]}; }

// Pose rigide : l'inverse est la transposée.
M4 inverse(const M4& m) {
    M4 r;
    for (int i = 0; i < 3; i++) for (int k = 0; k < 3; k++) r.m[i][k] = m.m[k][i];
    const V3 t = place(m);
    for (int k = 0; k < 3; k++) r.m[3][k] = -(t.x * r.m[0][k] + t.y * r.m[1][k] + t.z * r.m[2][k]);
    return r;
}

M4 rotation(V3 axe, float angle) {
    const V3 a = unite(axe);
    const float c = std::cos(angle), s = std::sin(angle), u = 1 - c;
    M4 r;
    r.m[0][0] = c + a.x * a.x * u;       r.m[0][1] = a.x * a.y * u + a.z * s; r.m[0][2] = a.x * a.z * u - a.y * s;
    r.m[1][0] = a.x * a.y * u - a.z * s; r.m[1][1] = c + a.y * a.y * u;       r.m[1][2] = a.y * a.z * u + a.x * s;
    r.m[2][0] = a.x * a.z * u + a.y * s; r.m[2][1] = a.y * a.z * u - a.x * s; r.m[2][2] = c + a.z * a.z * u;
    return r;
}

}  // namespace

M4 Monde::place_de(const Entite& e) const {
    M4 m = e.repos;
    if (e.tour) m = composer(m, rotation({0, 1, 0}, e.tour));
    m.m[3][0] = e.p.x; m.m[3][1] = e.p.y; m.m[3][2] = e.p.z;
    return m;
}

M4 Monde::place_partie(uint32_t n) const {
    auto i = entites_.find(ENTITE + (n >> 5 & 0x7FFFF));
    if (i == entites_.end()) return M4();
    const Entite& e = i->second;
    const size_t k = n & 31;
    if (!e.decor || k >= e.parties.size()) { M4 m; const V3 p = position(i->first); m.m[3][0] = p.x; m.m[3][1] = p.y; m.m[3][2] = p.z; return m; }
    return composer(e.parties[k].locale, place_de(e));
}

V3 Monde::repere_de(uint32_t n, V3 v) const {
    if (n >> 24 == PARTIE >> 24) return place_partie(n).direction(v);
    auto i = entites_.find(n);
    return i != entites_.end() && i->second.decor ? place_de(i->second).direction(v) : v;
}

// Les murs d'une partie, là où elle se trouve.
void Monde::mur(const Entite& e, size_t k, bool present) {
    if (!e.decor || k >= e.decor->pieces.size() || e.decor->pieces[k].murs.empty()) return;
    Mur m;
    m.nom = "~" + std::to_string(e.numero) + "." + std::to_string(k);
    if (present) {
        const std::vector<V3>& t = e.decor->pieces[k].murs;
        const M4 d = composer(inverse(e.decor->objet.parties[k].pose), composer(e.parties[k].locale, place_de(e)));
        auto s = std::make_shared<Solide>();
        for (size_t i = 0; i + 2 < t.size(); i += 3) s->ajouter(d.point(t[i]), d.point(t[i + 1]), d.point(t[i + 2]));
        s->ranger();
        m.solide = s;
    }
    murs_.erase(std::remove_if(murs_.begin(), murs_.end(), [&](const Mur& x) { return x.nom == m.nom; }), murs_.end());
    murs_.push_back(m);
}

void Monde::appliquer_murs(Terrain& t) {
    for (const Mur& m : murs_) { if (m.solide) t.collision.poser(m.nom, m.solide); else t.collision.retirer(m.nom); }
    murs_.clear();
}

uint32_t Monde::par_nom(const std::string& nom) {
    for (auto& e : entites_) if (e.second.nom == nom) return e.first;
    // Un objet du décor que personne n'avait encore demandé.
    auto i = reperes_poses_.find(nom);
    if (i == reperes_poses_.end()) return 0;
    const uint32_t n = creer("", nom, "~" + i->second.quartier);
    if (Entite* e = entite(n)) {
        auto d = std::make_shared<Decor>();
        d->objet.nom = nom; d->objet.pose = i->second.pose;
        e->decor = d; e->quartier = i->second.quartier; e->repos = i->second.pose; e->p = place(i->second.pose);
        e->tour = e->vitesse = 0;
    }
    return n;
}

void Monde::poser_bouchon(const std::string& quartier, size_t k) {
    const auto& b = bouchons_[quartier][k];
    Mur m;
    m.nom = "~" + quartier + "." + std::to_string(k);
    if (b.second && !b.first.murs.empty()) {
        auto s = std::make_shared<Solide>();
        for (size_t i = 0; i + 2 < b.first.murs.size(); i += 3) s->ajouter(b.first.murs[i], b.first.murs[i + 1], b.first.murs[i + 2]);
        s->ranger();
        m.solide = s;
    }
    murs_.erase(std::remove_if(murs_.begin(), murs_.end(), [&](const Mur& x) { return x.nom == m.nom; }), murs_.end());
    murs_.push_back(m);
}

void Monde::ouvrir_passage(V3 p, bool ferme) {
    for (auto& q : bouchons_) for (size_t k = 0; k < q.second.size(); k++)
        if (q.second[k].second != ferme && dans_emprise(q.second[k].first.immeuble, p)) { q.second[k].second = ferme; poser_bouchon(q.first, k); }
}

std::shared_ptr<const Systeme> Monde::effet(const std::string& nom, const std::string& indice) {
    const auto i = effets_.find(nom);
    if (i != effets_.end()) return i->second;
    const std::string demande = nom + "|" + indice;
    if (const Coulisses::Colis* c = coulisses.colis(demande)) { effets_[nom] = c->effet; const auto e = c->effet; coulisses.rendre(demande); return e; }
    if (!coulisses.en_attente(demande)) coulisses.demander(demande);
    return nullptr;
}

bool Monde::eclater(const std::string& nom, V3 ou, V3 vers, float pendant, float age) {
    const auto s = effet(nom);
    if (!s) return false;
    M4 m;
    const V3 z = scal(vers, vers) > 0.01f ? unite(vers) : V3{0, 0, 1}, x = unite(vect(std::fabs(z.y) > 0.95f ? V3{1, 0, 0} : V3{0, 1, 0}, z)), y = vect(z, x);
    m = M4{{{x.x, x.y, x.z, 0}, {y.x, y.y, y.z, 0}, {z.x, z.y, z.z, 0}, {ou.x, ou.y, ou.z, 1}}};
    particules.lancer(s, m, pendant, age);
    return true;
}

std::string Monde::bilan_effets() const {
    char t[60];
    std::snprintf(t, sizeof t, " %d grains sur %.1f ecrans ;", particules.grains, double(particules.couverture));
    std::string s = t;
    for (const auto& e : effets_) s += " " + e.first + (e.second ? "" : "(absent)");
    return s;
}

void Monde::relayer_effets() {
    static const char* const COURANTS[] = {"PS_SMHITREACTA", "PS_SMHITREACTB", "PS_SMGOTHITREACTA", "PS_SMGOTHITREACTB", "PS_BULLETHITA", "PS_SMWATERSPLASH"};
    for (const char* n : COURANTS) effet(n, "CITY");                                     // prêts avant le premier coup
    if (eau.phase != 1) eau.vue = eau.relayee = false;
    else if (!eau.vue) { eau.vue = true; eau.relayee = eclater("PS_SMWATERSPLASH", eau.ou); }
    if (!combat) return;
    for (Combat::Etoile& e : combat->etoiles) if (!e.vue) {
        e.vue = true;
        if (e.taille > 0.8f) e.relayee = eclater(e.vif ? "PS_SMHITREACTB" : "PS_SMHITREACTA", e.p);
        else if (e.taille < 0.2f) e.relayee = eclater("PS_BULLETHITA", e.p);
    }
    if (combat->coups_recus > recus_en_effet_) eclater(combat->a_terre() ? "PS_SMGOTHITREACTB" : "PS_SMGOTHITREACTA", pieds_ + V3{0, 1.2f, 0});
    recus_en_effet_ = combat->coups_recus;
}

void Monde::poser_decors(const Quartier& q) {
    if (q.detail) effets_poses_[q.nom] = q.effets;
    for (const auto& r : q.reperes) reperes_poses_[r.first] = {q.nom, r.second};
    if (foule) foule->sieges(q.nom, q.sieges);
    if (q.detail && !bouchons_.count(q.nom)) {
        for (const auto& b : q.bouchons) bouchons_[q.nom].push_back({b, true});
        for (size_t k = 0; k < q.bouchons.size(); k++) poser_bouchon(q.nom, k);
    }
    for (const auto& s : q.scripts_objets) if (!attaches_.count(s.first) && machine.charger(s.first, Vue(s.second))) attaches_.insert(s.first);
    for (const auto& d : q.decors) {
        // Un quartier relu (lumière du soir, version détaillée) garde l'état de ses objets.
        Entite* e = nullptr;
        for (auto& i : entites_) if (i.second.decor && i.second.quartier == q.nom && i.second.nom == d->objet.nom && norme(place(i.second.decor->objet.pose) - place(d->objet.pose)) < 0.01f) { e = &i.second; break; }
        const bool nouveau = !e;
        if (nouveau) {
            const uint32_t n = creer(d->objet.classe, d->objet.nom, "~" + q.nom);
            e = entite(n);
            if (!e) continue;
            if (e->instance) machine.detruire(e->instance);          // relancé plus bas, une fois ses parties en place
            e->instance = 0; e->tour = e->vitesse = 0; e->echelle = 1;
            e->gabarit = nullptr;
            e->quartier = q.nom;
            e->visible = d->objet.visible;
            e->portee = 160;
            e->p = place(d->objet.pose);
            e->repos = d->objet.pose;
            e->parties.assign(d->objet.parties.size(), Etat());
            for (size_t k = 0; k < e->parties.size(); k++) { e->parties[k].locale = d->objet.parties[k].locale; e->parties[k].visible = d->objet.parties[k].visible; }
            for (int k = 0; k < 8; k++) e->variables["SD_NUM_" + std::to_string(k + 1)] = d->objet.nombres[k];
        }
        e->decor = d;
        e->place = int(modele_suivant_++);
        for (size_t k = 0; k < d->pieces.size(); k++) if (nouveau && e->visible) mur(*e, k, true);
        if (nouveau && attaches_.count(e->modele)) e->instance = machine.instancier(e->modele, "ENX_MASTER_OBJECT", {e->numero});
    }
}

void Monde::retirer_decors(const std::string& quartier) {
    effets_poses_.erase(quartier);
    if (foule) foule->sieges(quartier, {});
    for (auto r = reperes_poses_.begin(); r != reperes_poses_.end();) r = r->second.quartier == quartier ? reperes_poses_.erase(r) : std::next(r);
    if (auto b = bouchons_.find(quartier); b != bouchons_.end()) {
        for (size_t k = 0; k < b->second.size(); k++) { b->second[k].second = false; poser_bouchon(quartier, k); }
        bouchons_.erase(quartier);
    }
    std::vector<uint32_t> l;
    for (auto& i : entites_) if (i.second.decor && i.second.quartier == quartier) l.push_back(i.first);
    for (uint32_t n : l) {
        const Entite& e = *entite(n);
        for (size_t k = 0; k < e.parties.size(); k++) mur(e, k, false);
        mouvements_.erase(std::remove_if(mouvements_.begin(), mouvements_.end(), [&](const Mouvement& m) { return m.n == n || (m.n >> 24 == PARTIE >> 24 && ENTITE + (m.n >> 5 & 0x7FFFF) == n); }), mouvements_.end());
        for (auto d = declencheurs_.begin(); d != declencheurs_.end();) {
            if (d->second.entite >> 24 == PARTIE >> 24 && ENTITE + (d->second.entite >> 5 & 0x7FFFF) == n) { machine.oublier(d->first); d = declencheurs_.erase(d); } else ++d;
        }
        supprimer(n);
    }
}

void Monde::mouvoir(uint32_t n, V3 vers, V3 axe, float angle, float duree, const V3* autour) {
    Mouvement m{n, vers, axe, angle, std::max(duree, 0.001f), 0, M4(), V3(), autour != nullptr, autour ? *autour : V3()};
    if (n >> 24 == PARTIE >> 24) {
        Entite* e = entite(ENTITE + (n >> 5 & 0x7FFFF));
        const size_t k = n & 31;
        if (!e || k >= e->parties.size()) return;
        // Le déplacement est donné dans le monde : on le garde dans le repère de l'objet.
        const M4 i = inverse(place_de(*e));
        m.vers = i.direction(vers);
        m.depart = e->parties[k].locale;
        if (autour) { m.pivot = i.point(*autour); m.axe = i.direction(axe); }
        if (e->decor) mur(*e, k, false);
    } else {
        Entite* e = entite(n);
        if (!e) return;
        m.ou = e->acteur ? e->acteur->pieds : e->p;
        m.depart = e->repos;
        if (e->decor) for (size_t k = 0; k < e->parties.size(); k++) mur(*e, k, false);
    }
    // Un nouvel ordre remplace le mouvement en cours du même genre.
    mouvements_.erase(std::remove_if(mouvements_.begin(), mouvements_.end(), [&](const Mouvement& x) { return x.n == n && (x.angle != 0) == (angle != 0); }), mouvements_.end());
    mouvements_.push_back(m);
    if (duree <= 0) {                                     // sans durée, le script relit la place tout de suite
        std::vector<Mouvement> autres(mouvements_.begin(), mouvements_.end() - 1);
        mouvements_.erase(mouvements_.begin(), mouvements_.end() - 1);
        bouger(1);
        mouvements_ = std::move(autres);
    }
}

void Monde::bouger(float dt) {
    if (grande_vie >= 0) grande_vie = std::max(0.f, std::min(3.f, grande_vie + grande_vie_pas * dt));
    for (Mouvement& m : mouvements_) {
        const float avant = std::min(1.f, m.t / m.duree);
        m.t += dt;
        const float k = std::min(1.f, m.t / m.duree);
        const bool fini = m.t >= m.duree;
        if (m.n >> 24 == PARTIE >> 24) {
            Entite* e = entite(ENTITE + (m.n >> 5 & 0x7FFFF));
            const size_t q = m.n & 31;
            if (!e || q >= e->parties.size()) { m.duree = 0; continue; }
            M4& l = e->parties[q].locale;
            const V3 pas = m.vers * (k - avant);
            const V3 t = m.tourne ? m.pivot + rotation(m.axe, m.angle * k).direction(place(m.depart) - m.pivot) : place(l) + pas;
            const M4 ancienne = inverse(l);
            if (m.angle != 0) { M4 d = m.depart; d.m[3][0] = d.m[3][1] = d.m[3][2] = 0; l = composer(rotation(m.axe, m.angle * k), d); }
            l.m[3][0] = t.x; l.m[3][1] = t.y; l.m[3][2] = t.z;
            if (e->decor) for (size_t o = 0; o < e->parties.size(); o++) if (e->decor->objet.parties[o].porteur == int(q)) e->parties[o].locale = composer(composer(e->parties[o].locale, ancienne), l);
            if (!fini || !e->decor) continue;
            // Une porte ouverte ne gêne plus ; une plate-forme redevient solide là où elle s'arrête.
            const M4& r = e->decor->objet.parties[q].locale;
            const bool repos = norme(place(l) - place(r)) < 0.05f && l.m[0][0] * r.m[0][0] + l.m[0][1] * r.m[0][1] + l.m[0][2] * r.m[0][2] > 0.99f;
            if (repos || e->modele != "DOOR_MEGA") mur(*e, q, true);
            m.duree = 0;
        } else {
            Entite* e = entite(m.n);
            if (!e) { m.duree = 0; continue; }
            if (m.angle != 0) { M4 d = m.depart; d.m[3][0] = d.m[3][1] = d.m[3][2] = 0; e->repos = composer(rotation(m.axe, m.angle * k), d); if (m.tourne) e->p = m.pivot + rotation(m.axe, m.angle * k).direction(m.ou - m.pivot); }
            else if (e->acteur) e->acteur->pieds = e->acteur->pieds + m.vers * (k - avant);
            else e->p = e->p + m.vers * (k - avant);
            e->change = true;
            if (fini && e->decor && e->visible) for (size_t q = 0; q < e->parties.size(); q++) mur(*e, q, true);
        }
        if (fini) m.duree = 0;
    }
    mouvements_.erase(std::remove_if(mouvements_.begin(), mouvements_.end(), [](const Mouvement& m) { return m.duree == 0; }), mouvements_.end());
}

void Monde::changer_lumiere(const Lumiere& l) {
    lumiere = l;
    for (auto& i : entites_) {
        Entite& e = i.second;
        if (!e.decor) continue;
        for (Decor::Piece& p : const_cast<Decor&>(*e.decor).pieces)
            for (Lot& o : p.lots) if (!o.brut.empty() && o.brut.size() == o.sommets.size()) { l.peindre(o.brut, o.teintes, o.sommets[0].c, sizeof(SommetRendu)); e.change = true; }
    }
}

uint32_t Monde::zone_nommee(const std::string& script, const std::string& nom, int quartier) {
    if (nom == "WATER") return 0;
    const Quartier::Zone* trouvee = nullptr;
    for (const auto& z : zones_) {
        if (quartier >= 0 && (z.first.size() != 3 || std::atoi(z.first.c_str() + 1) != quartier)) continue;
        for (const Quartier::Zone& x : z.second) if (x.nom == nom && (!trouvee || z.first == script)) trouvee = &x;
    }
    if (!trouvee) return 0;
    const uint32_t d = DECLENCHEUR + prochain_++;
    Declencheur& y = declencheurs_[d];
    y.script = script; y.p = trouvee->place; y.zone = trouvee->boite; y.plans = trouvee->plans;
    return d;
}

bool Monde::dans(const Declencheur& d, V3 a, V3 b) const {
    if (d.plans) for (int k = 0; k < 6; k++) {            // boîte tournée : ses côtés exacts, d'abord
        const float* q = &(*d.plans)[size_t(k) * 4];
        const V3 p = b - d.p;
        if (scal(p, {q[0], q[1], q[2]}) > q[3] + (q[1] < -0.9f ? 1.6f : 0)) return false;
    }
    const M4 m = d.entite ? inverse(place_partie(d.entite)) : M4();
    const V3 p = d.entite ? m.point(a) : a - d.p, v = d.entite ? m.point(b) - p : b - a;
    // Le corps va des pieds à la tête : la boîte est agrandie d'autant vers le bas.
    const V3 bas{d.zone.min.x, d.zone.min.y - 1.6f, d.zone.min.z}, haut = d.zone.max;
    float t0 = 0, t1 = 1;
    for (int i = 0; i < 3; i++) {
        const float o = (&p.x)[i], u = (&v.x)[i], x = (&bas.x)[i], y = (&haut.x)[i];
        if (std::fabs(u) < 1e-6f) { if (o < x || o > y) return false; continue; }
        float e = (x - o) / u, s = (y - o) / u;
        if (e > s) std::swap(e, s);
        t0 = std::max(t0, e); t1 = std::min(t1, s);
        if (t0 > t1) return false;
    }
    return true;
}

void Monde::montrer_decors(V3 oeil, V3 avant) {
    uint64_t rang = 0;
    for (const auto& q : effets_poses_) for (const Quartier::Effet& x : q.second) {
        rang++;
        const V3 d = place(x.pose) - oeil;
        if (x.systeme != "PS_SUNNOON" && scal(d, d) < 110 * 110) particules.montrer(uint64_t(1) << 60 | rang, effet(x.systeme, q.first), x.pose);
    }
    std::set<std::string> vus;
    for (const Fiche_& i : decors_) {
        if (!i.e) continue;
        const Entite& e = *i.e;
        if (!e.decor || !e.visible) continue;
        const V3 d = e.p - oeil;
        const float loin = scal(d, d);
        if (loin > e.portee * e.portee || (loin > 40 * 40 && scal(d, avant) < 0)) continue;
        const M4 ici = place_de(e);
        for (size_t k = 0; k < e.parties.size(); k++) {
            const Partie& partie = e.decor->objet.parties[k];
            if (partie.sorte == 0x17 && e.parties[k].visible && partie.modele != "PS_SUNNOON")
                particules.montrer(uint64_t(i.n) << 8 | k, effet(partie.modele, e.quartier), composer(e.parties[k].locale, ici), e.parties[k].couleur[3]);
            if (!e.parties[k].visible || e.decor->pieces[k].lots.empty()) continue;
            Objet o;
            o.nom = "DECOR" + std::to_string(i.n & 0xFFFFFF) + "." + std::to_string(k);
            o.lots = &e.decor->pieces[k].lots; o.images = &e.decor->images;
            const M4 pose = composer(e.parties[k].locale, ici);
            o.place = composer(inverse(e.decor->objet.parties[k].pose), pose);
            const V3 c = place(pose);
            float r = 1;
            const V3 repos = place(e.decor->objet.parties[k].pose);
            for (const Lot& l : *o.lots) if (!l.sommets.empty()) for (size_t s = 0; s < l.sommets.size(); s += std::max<size_t>(1, l.sommets.size() / 12)) r = std::max(r, norme(V3{l.sommets[s].x, l.sommets[s].y, l.sommets[s].z} - repos) + 0.5f);
            o.boite.ajouter(c - V3{r, r, r}); o.boite.ajouter(c + V3{r, r, r});
            o.modele = uint32_t(e.place); o.version = 0;
            const Etat& etat = e.parties[k];
            if (std::memcmp(etat.couleur, etat.teinte, sizeof etat.teinte)) {
                std::memcpy(etat.teinte, etat.couleur, sizeof etat.teinte);
                etat.version++;
                etat.teints = std::make_shared<std::vector<Lot>>(e.decor->pieces[k].lots);
                for (Lot& l : *etat.teints) {
                    const bool verre = l.melange == Melange::TRANSPARENT || l.melange == Melange::ADDITIF;
                    if (etat.teinte[3] < 1 && !verre) l.melange = Melange::TRANSPARENT;
                    for (SommetRendu& v : l.sommets) {
                        for (int c = 0; c < 3; c++) v.c[c] = uint8_t(std::min(255.f, float(v.c[c]) * std::max(0.f, etat.teinte[c])));
                        v.c[3] = uint8_t(float(v.c[3]) * std::max(0.f, std::min(1.f, etat.teinte[3])));
                    }
                }
            }
            if (etat.teints) { o.lots = etat.teints.get(); o.version = etat.version; o.modele = uint32_t(e.place) | (etat.teinte[3] < 1 ? 0x80000000u : 0x40000000u); }
            vus.insert(o.nom);
            objets_.push_back(o);
        }
    }
    for (const std::string& n : decors_montres_) if (!vus.count(n)) { Objet o; o.nom = n; objets_.push_back(o); }
    decors_montres_ = std::move(vus);
}

}  // namespace sm2
