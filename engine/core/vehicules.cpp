#include "vehicules.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace sm2 {

namespace {
constexpr float FREIN = 6.5f, ELAN = 5.5f;              // m/s²
const V3 HAUT{0, 1, 0};
float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
std::string minuscules(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32); return s; }
V3 plat(V3 v) { return {v.x, 0, v.z}; }
float norme(V3 v) { return std::sqrt(scal(v, v)); }
float loin_au_sol(V3 a, V3 b) { return norme(plat(a - b)); }

M4 repere(V3 avant, V3 p) {
    const V3 d = unite(vect(HAUT, avant)), h = vect(avant, d);
    M4 m;
    const V3 l[4] = {d, h, avant, p};
    for (int i = 0; i < 4; i++) { m.m[i][0] = l[i].x; m.m[i][1] = l[i].y; m.m[i][2] = l[i].z; }
    return m;
}

// Une pièce sans os a une place relative à une autre ; le fichier ne garde pas laquelle. Lien déduit des squelettes des
// voitures de la circulation, qui nomment les mêmes pièces.
std::string porteur(const std::string& n, bool fourgon) {
    if (n.size() == 2) return n + "_NODE";
    if (n == "FRONT_B") return "FRONT_A";
    if (n == "REAR_B" || n == "REAR_C") return "REAR_A";
    if (n == "DOOR_RL_C") return "DOOR_RL";
    if (n == "DOOR_RR_C") return "DOOR_RR";
    if (!n.compare(0, 4, "HOOD") || !n.compare(0, 5, "TRUNK")) return "ROOF";
    if (!n.compare(0, 4, "PASS")) return "DRIVER_NODE";
    if (fourgon) return n == "BODY" ? "" : "BODY";
    if (n == "FRONT_A" || n == "REAR_A" || n == "POLICE_GEAR") return "INTERIOR";
    return "";
}

// Feux, pneus et vitres : la case de l'image commune à toutes les voitures, composée par Foule.
struct Coin { const char* nom; int x, y, l, h; };
const Coin COINS[] = {{"V_ITM_TIRE", 128, 0, 64, 64}, {"V_ITM_CAR_LIGHT1", 192, 0, 64, 32}, {"V_ITM_CAR_WINDOW", 192, 32, 64, 32}};
const char* const PETITS = "VOITURES_PETITS";
const char* const NOMS[] = {"V_MISSIONCARA", "ITM_ARMORED_CAR", "ITM_CAPRICE_WRECK", "V_CITYCARA", "V_CITYCARB"};
}  // namespace

bool est_vehicule(const std::string& m) { for (const char* n : NOMS) if (m == n) return true; return false; }

// ------------------------------------------------------------------ lecture

// Même disposition que dans lire_compose() ; après les N + 1 poses calculées viennent celles des os (nombre à +0xF4), puis
// celles des pièces sans os, dans l'ordre des étiquettes.
bool lire_pieces(const Paquet& paquet, const std::string& nom, std::vector<Partie>& l) {
    l.clear();
    const Ressource *r = paquet.trouver(nom, R_ENTITE), *rs = paquet.trouver(nom, R_SQUELETTE);
    if (!r) return false;
    const Vue v = paquet.vue(*r);
    const std::vector<Etiquette> e = lire_etiquettes(v, true);
    if (e.empty() || e[0].partie()) return false;
    const size_t p = e[0].p, n = v.u16(p + 0xD4), nos = v.u16(p + 0xF4);
    if (!n || n >= e.size() || v.u16(p + 0xD6) != 0x0100) return false;
    for (size_t k = 1; k <= n; k++) if (!e[k].partie()) return false;
    Squelette s;
    if (rs && !s.lire(paquet.vue(*rs))) return false;
    std::vector<size_t> blocs;
    for (size_t q = e[n].p + 0x60; q + 8 <= v.n && blocs.size() < n; q += 4) {
        const Etiquette& x = e[1 + blocs.size()];
        if (v.u32(q) == x.drapeaux && v.u32(q + 4) == (x.genre & 0x7FFFFFFF)) blocs.push_back(q);
    }
    if (blocs.size() != n) return false;
    size_t local = p + 0x130 + (n + 1 + (rs ? nos : 0)) * 64;
    std::map<std::string, V3> propres;                    // place relative de chaque pièce sans os
    bool fourgon = false;
    for (size_t k = 0; k < n; k++) {
        Partie x;
        x.nom = e[k + 1].nom;
        x.visible = e[k + 1].visible();
        fourgon = fourgon || x.nom == "BODY";
        if (v.u32(blocs[k] - 4) == 3) {
            const size_t b = (blocs[k] + 0x28 + 7) & ~size_t(7);
            x.modele = majuscules(v.texte(b + (v.u32(b + 0x3C) == 0x12000000 ? 0x44 : 0x24), 28));
            if (x.modele.size() < 5) x.modele = majuscules(v.texte(b + 4, 28));
        }
        if (s.trouver(minuscules(x.nom)) < 0) {
            if (!v.contient(local, 64)) return false;
            const V3 q{v.f32(local + 48), v.f32(local + 52), v.f32(local + 56)};
            if (!(std::fabs(q.x) < 20 && std::fabs(q.y) < 20 && std::fabs(q.z) < 20)) return false;
            propres[x.nom] = q;
            local += 64;
        }
        l.push_back(x);
    }
    for (Partie& x : l) {
        V3 q;
        std::string m = x.nom;
        for (int tour = 0; tour < 8 && !m.empty(); tour++) {
            auto i = propres.find(m);
            if (i == propres.end()) {
                int reste = int(s.os.size());             // des parents en boucle ne doivent pas bloquer
                for (int o = s.trouver(minuscules(m)); o >= 0 && reste-- > 0; o = s.os[size_t(o)].parent) q = q + s.os[size_t(o)].decalage;
                break;
            }
            q = q + i->second;
            m = porteur(m, fourgon);
        }
        x.pose.m[3][0] = q.x; x.pose.m[3][1] = q.y; x.pose.m[3][2] = q.z;
    }
    return true;
}

bool lire_vehicule(const Paquet& p, const std::string& nom, GabaritVehicule& g) {
    std::vector<Partie> parties;
    const Ressource* r = p.trouver(nom, R_MODELE);
    Modele m;
    if (!r || !lire_modele(nom, p.vue(*r), m) || !lire_pieces(p, nom, parties)) return false;
    g = GabaritVehicule();
    g.nom = nom;
    std::vector<std::string> listes;
    auto image = [&](const std::string& tex) {
        for (const auto& i : g.images) if (i.first == tex) return;
        const Ressource* q = p.trouver(tex, R_TEXTURE);
        auto im = std::make_shared<Image>();
        if (q && lire_texture(p.vue(*q), *im) == Lecture::OK) g.images.push_back({tex, im});
    };
    auto convertir = [&](const Morceau& o, V3 d, GabaritVehicule::Bout& b) {
        b.texture = majuscules(o.texture);
        const Coin* coin = nullptr;
        for (const Coin& c : COINS) if (b.texture == c.nom) coin = &c;
        if (const Ressource* q = p.trouver(b.texture, R_LISTE)) {
            size_t k = size_t(std::find(listes.begin(), listes.end(), b.texture) - listes.begin());
            if (k == listes.size()) {
                listes.push_back(b.texture);
                g.peaux.push_back({});
                const std::string t = majuscules(p.vue(*q).texte(0, 1024));
                for (size_t a = 0; a < t.size();) {
                    const size_t f = t.find(".TGA", a);
                    if (f == std::string::npos) break;
                    while (a < f && t[a] <= ' ') a++;
                    g.peaux.back().push_back(t.substr(a, f - a));
                    image(g.peaux.back().back());
                    a = f + 4;
                }
            }
            if (!g.peaux[k].empty()) b.peau = int(k);
        } else if (coin) b.texture = PETITS;
        else image(b.texture);
        b.peint = o.programme == "smshiny" && o.matiere != "no tint" && nom != "ITM_ARMORED_CAR" && b.texture.find("TAXI") == std::string::npos;
        b.lot.texture = b.texture;
        for (const Sommet& s : o.sommets) {
            const V3 q = s.p + d;
            float tu = s.u, tv = s.v;
            if (coin) { tu = (float(coin->x) + 0.5f + borner(tu, 0, 1) * float(coin->l - 1)) / 256; tv = (float(coin->y) + 0.5f + borner(tv, 0, 1) * float(coin->h - 1)) / 64; }
            SommetRendu x{q.x, q.y, q.z, tu, tv, {s.c[0], s.c[1], s.c[2], 255}};
            if (o.programme == "smglass" || o.programme == "smfxenv") x.c[0] = x.c[1] = x.c[2] = 128;
            b.lot.sommets.push_back(x);
            b.normales.push_back(s.n);
        }
        for (uint32_t i : o.indices) b.lot.indices.push_back(uint16_t(i));
    };
    auto place = [](const Partie& q) { return V3{q.pose.m[3][0], q.pose.m[3][1], q.pose.m[3][2]}; };
    // Les roues : un essieu porte les siennes ; dans la circulation, un seul modèle fait les deux.
    float bas[2] = {0, 0}, long_[2] = {0, 0};
    int comptees[2] = {0, 0};
    for (const Partie& q : parties) {
        const bool simple = q.nom == "DF" || q.nom == "PF" || q.nom == "DR" || q.nom == "PR", double_ = q.nom == "WHEEL_FRONT" || q.nom == "WHEEL_REAR";
        if (!simple && !double_) continue;
        const int k = q.nom == "DR" || q.nom == "PR" || q.nom == "WHEEL_REAR";
        V3 c = place(q);
        if (double_) {
            Squelette s;
            const Ressource* rs = p.trouver(nom, R_SQUELETTE);
            if (!rs || !s.lire(p.vue(*rs))) return false;
            V3 b[2];
            for (int j = 0; j < 2; j++) { int reste = 64; for (int o = s.trouver(j ? (k ? "pr" : "pf") : (k ? "dr" : "df")); o >= 0 && reste-- > 0; o = s.os[size_t(o)].parent) b[j] = b[j] + s.os[size_t(o)].decalage; }
            c = (b[0] + b[1]) * 0.5f;
        }
        for (const Morceau& o : m.morceaux) {
            if (q.modele.empty() || majuscules(o.sous_modele) != q.modele || o.programme == "smtranslucent") continue;
            GabaritVehicule::Bout b;
            convertir(o, {c.x, 0, 0}, b);
            if (g.roues[k].empty()) g.roues[k].push_back(b.lot);
            else {
                Lot& x = g.roues[k][0];
                const uint16_t base = uint16_t(x.sommets.size());
                x.sommets.insert(x.sommets.end(), b.lot.sommets.begin(), b.lot.sommets.end());
                for (uint16_t i : b.lot.indices) x.indices.push_back(uint16_t(base + i));
            }
        }
        bas[k] += c.y; long_[k] += c.z; comptees[k]++;
    }
    if (g.roues[0].empty()) g.roues[0] = g.roues[1];
    if (g.roues[1].empty()) g.roues[1] = g.roues[0];
    if (!comptees[0] || !comptees[1] || g.roues[0].empty()) return false;
    g.rayon = 0;
    for (const SommetRendu& s : g.roues[0][0].sommets) g.rayon = std::max(g.rayon, s.y);
    g.avant = long_[0] / float(comptees[0]); g.arriere = long_[1] / float(comptees[1]);
    g.sol = bas[0] / float(comptees[0]) - g.rayon;
    const float milieu = (g.avant + g.arriere) / 2;       // tout est ramené au milieu des essieux, au sol
    const V3 origine{0, g.sol, milieu};
    g.avant -= milieu; g.arriere -= milieu;
    Boite b;
    std::vector<float> hauteurs;
    for (const Partie& q : parties) {
        GabaritVehicule::Piece x;
        x.nom = q.nom;
        x.p = place(q) - origine;
        const bool roue = q.nom.size() == 2 || !q.nom.compare(0, 6, "WHEEL_");
        if (!roue && q.nom != "INTERIOR" && q.nom != "SHADOW" && q.nom != "GROUND_LIGHT")
            for (const Morceau& o : m.morceaux) {
                if (q.modele.empty() || majuscules(o.sous_modele) != q.modele || o.programme == "smtranslucent") continue;
                const std::string t = majuscules(o.texture);
                if ((t == "V_ITM_CAR_INTERIOR" && q.nom != "POLICE_GEAR") || !t.compare(0, 12, "ITM_MONEYBAG")) continue;
                GabaritVehicule::Bout y;
                convertir(o, x.p, y);
                if (q.nom != "POLICE_GEAR" && q.nom != "TAXI_SIGN") for (const SommetRendu& s : y.lot.sommets) b.ajouter({s.x, s.y, s.z});
                x.bouts.push_back(std::move(y));
            }
        g.pieces.push_back(std::move(x));
    }
    if (b.vide()) return false;
    g.demi_largeur = (b.max.x - b.min.x) / 2; g.z0 = b.min.z; g.z1 = b.max.z; g.toit = b.max.y;
    g.cabine0 = 1e9f; g.cabine1 = -1e9f; g.capot = 0;
    for (int tour = 0; tour < 2; tour++)
        for (const auto& x : g.pieces) for (const auto& y : x.bouts) for (const SommetRendu& s : y.lot.sommets) {
            if (x.nom == "POLICE_GEAR" || x.nom == "TAXI_SIGN") continue;
            if (!tour) { if (s.y > g.toit - 0.2f) { g.cabine0 = std::min(g.cabine0, s.z); g.cabine1 = std::max(g.cabine1, s.z); } }
            else if (s.z < g.cabine0 - 0.6f || s.z > g.cabine1 + 0.6f) g.capot = std::max(g.capot, s.y);
        }
    g.capot = g.capot > 0 ? std::min(g.capot, g.toit) : g.toit;
    return true;
}

V3 Vehicule::noeud(int k) const {
    const GabaritVehicule rien;
    const GabaritVehicule& g = gabarit ? *gabarit : rien;
    const float z = k == 0 ? std::max(g.cabine1 + 0.5f, g.z1 - 1.1f) : k == 1 ? (g.cabine0 + g.cabine1) / 2 : std::min(g.cabine0 - 0.5f, g.z0 + 0.8f);
    return p + dir * z + V3{0, k == 1 ? g.toit : g.capot, 0};
}

// ------------------------------------------------------------------ trajets

Vehicule& Vehicules::ajouter(uint32_t entite, const std::string& modele) {
    Vehicule& v = l_[entite];
    v = Vehicule();
    v.entite = entite;
    v.modele = modele;
    v.vu = ++vu_;
    return v;
}

void Vehicules::placer(Vehicule& v, V3 c) {
    v.p = c + V3{0, v.gabarit ? v.gabarit->sol : -0.78f, 0};
    v.pose = false;
    v.v = 0;
    v.ecart = v.ecart_voulu = 0;
    v.route.clear();
    v.voie = -1;
    v.reseau = nullptr;
}

void Vehicules::rouler(Vehicule& v, V3 but, float vitesse, bool presse) {
    v.ordre = Vehicule::ROULE;
    v.but = but;
    v.allure = v.course > 0 ? v.course : borner(vitesse, 3, 30);
    v.presse = presse;
    v.faites.clear();
}

bool Vehicules::tout_droit(Vehicule& v, V3 but, const Terrain* t) {
    Impact i;
    but.y = t && t->collision.rayon(but + V3{0, 3, 0}, HAUT * -1.f, 9, i) ? i.point.y : v.p.y;
    if (loin_au_sol(v.p, but) < 1) return false;
    auto libre = [&](V3 a, V3 b) {
        const V3 d = plat(b - a);
        const float l = norme(d);
        if (!t || l < 1) return true;
        const V3 cote = V3{d.z, 0, -d.x} * (0.9f / l);
        for (float k : {-1.f, 0.f, 1.f}) if (t->collision.rayon(a + cote * k + V3{0, 0.9f, 0}, d, l, i)) return false;
        return true;
    };
    // En ligne droite, sinon par l'un des deux coins de rue.
    std::vector<V3> l{v.p, but};
    if (!libre(v.p, but)) {
        l.clear();
        for (V3 coin : {V3{v.p.x, but.y, but.z}, V3{but.x, but.y, v.p.z}}) if (l.empty() && libre(v.p, coin) && libre(coin, but)) l = {v.p, coin, but};
        if (l.empty()) return false;
    }
    rouler(v, but, 15, true);
    v.route.clear();
    auto poser = [&](V3 p) { v.route.push_back({p, v.route.empty() ? 0 : v.route.back().s + norme(p - v.route.back().p)}); };
    // Les virages s'arrondissent : celui du départ, d'après le sens de la voiture, et celui du coin.
    poser(v.p);
    for (size_t k = 1; k < l.size(); k++) {
        const V3 de = l[k - 1], d = l[k] - de, u = unite(d), avant = k == 1 ? unite(plat(v.dir)) : unite(l[k - 1] - l[k - 2]);
        const float long_ = norme(d), r = std::min(7.f, long_ * 0.4f);
        const bool dernier = k + 1 == l.size();
        const V3 p0 = v.route.back().p, p1 = k == 1 ? p0 + avant * (r * 0.5f) : de, p2 = de + u * r;
        for (float x = 0.2f; x < 1.01f; x += 0.2f) poser(p0 * ((1 - x) * (1 - x)) + p1 * (2 * x * (1 - x)) + p2 * (x * x));
        const float fin = dernier ? long_ : long_ - std::min(7.f, long_ * 0.4f);
        for (float s = r + 4; s < fin; s += 4) poser(de + u * s);
        poser(de + u * fin);
    }
    v.s = 0; v.ecart = v.ecart_voulu = 0; v.voie = -1; v.reseau.reset();
    v.bout = true;
    return true;
}

void Vehicules::suivre(Vehicule& v, uint32_t autre) {
    v.ordre = Vehicule::SUIT;
    v.suivi = autre;
    v.presse = true;
}

bool Vehicules::prendre(const Terrain& t, V3 p, V3 dir, bool sens, Prise& x) {
    float mieux = 40;
    x = Prise();
    for (const auto& q : t.voies) {
        if (!q.second || !(p.x > q.second->boite.min.x - 20 && p.x < q.second->boite.max.x + 20 && p.z > q.second->boite.min.z - 20 && p.z < q.second->boite.max.z + 20)) continue;
        for (size_t i = 0; i < q.second->routes.size(); i++) {
            const Voie& w = q.second->routes[i];
            float s = 0;
            for (size_t k = 0; k + 1 < w.points.size(); k++) {
                const V3 a = w.points[k], d = w.points[k + 1] - a;
                const float l = norme(d);
                if (l < 0.01f) continue;
                const float u = borner(scal(plat(p - a), d) / (l * l), 0, 1);
                const V3 c = a + d * u;
                float e = loin_au_sol(c, p) + std::fabs(c.y - p.y) * 0.5f;
                if (sens && scal(unite(plat(d)), dir) < 0.3f) e += 12;        // à contresens : seulement faute de mieux
                if (e < mieux) { mieux = e; x.r = q.second; x.voie = int(i); x.s = s + l * u; }
                s += l;
            }
        }
    }
    return x.voie >= 0;
}

bool Vehicules::sur_une_voie(const Terrain& t, V3 p, V3& ou, V3& sens) {
    Prise x;
    if (!prendre(t, p, {}, false, x)) return false;
    float s = x.s;
    const Voie& w = x.r->routes[size_t(x.voie)];
    for (size_t k = 0; k + 1 < w.points.size(); k++) {
        const V3 d = w.points[k + 1] - w.points[k];
        const float l = norme(d);
        if (l < 0.01f) continue;
        sens = unite(plat(d));
        ou = w.points[k] + d * (std::min(s, l) / l);
        if (s <= l) return true;
        s -= l;
    }
    return true;
}

void Vehicules::ajouter(Vehicule& v, V3 p, const Terrain& t) {
    const V3 a = v.route.empty() ? p : v.route.back().p + V3{0, 1, 0};
    const V3 d = p - a;
    const float l = norme(d);
    if (!v.route.empty() && l < 0.05f) return;
    const int n = std::max(1, int(std::ceil(l / 6)));
    for (int k = v.route.empty() ? n : 1; k <= n; k++) {
        V3 q = a + d * (float(k) / float(n));
        Impact i;
        q.y = t.collision.rayon(q + V3{0, 0.5f, 0}, HAUT * -1.f, 3, i) ? i.point.y : q.y - 1;
        v.route.push_back({q, v.route.empty() ? 0.f : v.route.back().s + norme(q - v.route.back().p)});
    }
}

// La suite du trajet : d'une voie à celle qui mène le plus près du but.
void Vehicules::prolonger(Vehicule& v, const Terrain& t) {
    v.bout = false;
    if (v.voie < 0) {
        Prise x;
        ajouter(v, v.p + V3{0, 1, 0}, t);
        if (!prendre(t, v.p + V3{0, 1, 0}, v.dir, true, x)) { v.bout = true; return; }
        const Voie& w = x.r->routes[size_t(x.voie)];
        float s = 0;
        for (size_t k = 0; k < w.points.size(); k++) {
            if (k) s += norme(w.points[k] - w.points[k - 1]);
            if (s > x.s + 4 || k + 1 == w.points.size()) ajouter(v, w.points[k], t);
        }
        v.reseau = x.r;
        v.voie = x.voie;
        return;
    }
    const Voie& w = v.reseau->routes[size_t(v.voie)];
    const V3 a = w.points.back(), da = unite(plat(a - w.points[w.points.size() - 2])), dr{da.z, 0, -da.x};
    struct { std::shared_ptr<const Voies> r; int voie = -1; float note = 1e9f; } c;
    auto depuis = [&](const std::shared_ptr<const Voies>& r, int carrefour) {
        for (size_t i = 0; i < r->routes.size(); i++) {
            const Voie& q = r->routes[i];
            if (q.depuis != carrefour) continue;
            const V3 e = plat(q.points[0] - a), db = unite(plat(q.points[1] - q.points[0]));
            const float l = norme(e), droit = scal(da, db), cote = std::fabs(scal(e, dr));
            if (droit < -0.3f || l > 60 || scal(e, da) < -3) continue;
            float note = loin_au_sol(q.points.back(), v.but) + (droit > 0.75f ? cote * 3 : 0);       // rester dans sa file
            for (size_t k = 0; k < v.faites.size(); k++) if (v.faites[k].first == r.get() && v.faites[k].second == int(i)) note += 250;
            if (note < c.note) { c.r = r; c.voie = int(i); c.note = note; }
        }
    };
    if (w.vers >= 0 && size_t(w.vers) < v.reseau->carrefours.size()) {
        depuis(v.reseau, w.vers);
        if (const uint16_t bord = v.reseau->carrefours[size_t(w.vers)].bord)
            for (const auto& q : t.voies) if (q.second && q.second->quartier != v.reseau->quartier)
                for (size_t i = 0; i < q.second->carrefours.size(); i++) if (q.second->carrefours[i].bord == bord) depuis(q.second, int(i));
    }
    if (c.voie < 0) { v.bout = true; return; }
    const Voie& q = c.r->routes[size_t(c.voie)];
    const V3 b = q.points[0], db = unite(plat(q.points[1] - b));
    const float l = loin_au_sol(a, b);
    if (scal(da, db) < 0.95f || std::fabs(scal(plat(b - a), dr)) > 0.6f) {
        const V3 c1 = a + da * (l * 0.45f), c2 = b - db * (l * 0.45f);
        for (int i = 1; i < 8; i++) { const float u = float(i) / 8, n = 1 - u; ajouter(v, a * (n * n * n) + c1 * (3 * n * n * u) + c2 * (3 * n * u * u) + b * (u * u * u), t); }
    }
    for (const V3& x : q.points) ajouter(v, x, t);
    v.faites.push_back({v.reseau.get(), v.voie});
    if (v.faites.size() > 24) v.faites.erase(v.faites.begin());
    v.reseau = c.r;
    v.voie = c.voie;
}

V3 Vehicules::sur_route(const Vehicule& v, float s, V3* dir) {
    const auto& r = v.route;
    size_t i = 0;
    while (i + 2 < r.size() && r[i + 1].s < s) i++;
    const V3 d = r[i + 1].p - r[i].p;
    const float l = std::max(1e-3f, r[i + 1].s - r[i].s);
    if (dir) *dir = d * (1 / l);
    return r[i].p + d * borner((s - r[i].s) / l, 0, 1);
}

// ------------------------------------------------------------------ conduite

void Vehicules::conduire(Vehicule& v, const Terrain& t, V3 heros, bool heros_dessus, float dt) {
    const GabaritVehicule rien;
    const GabaritVehicule& g = v.gabarit ? *v.gabarit : rien;
    if (!v.pose) {                                        // là où le script l'a mis, mais les roues au sol
        Impact i;
        if (t.collision.rayon(v.p + V3{0, 1.6f, 0}, HAUT * -1.f, 5, i)) { v.p = i.point; v.pose = true; }
    }
    // Le quartier arrive parfois après la voiture : posée sur le sol de secours, 90 cm plus bas, elle s'y enfonçait (00.17).
    if ((v.verif -= dt) <= 0) {
        v.verif = 0.7f;
        Impact i;
        if (t.collision.rayon(v.p + V3{0, 2.2f, 0}, HAUT * -1.f, 6, i) && std::fabs(i.normale.y) > 0.6f && std::fabs(i.point.y - v.p.y) > 0.05f) {
            const float ecart = i.point.y - v.p.y;
            v.p.y += ecart;
            if (v.voie < 0 && v.bout) for (Vehicule::Point& q : v.route) q.p.y += ecart;      // sa route avait été tracée sur le même mauvais sol
        }
    }
    if (v.ordre == Vehicule::ARRETE) v.v = std::max(0.f, v.v - 7 * dt);
    if (v.v < 0.05f && v.ordre == Vehicule::ARRETE) { v.v = 0; return; }
    if (v.ordre == Vehicule::SUIT) if (const Vehicule* q = trouver(v.suivi)) v.but = q->p;
    if (v.route.size() < 2 || (v.route.back().s - v.s < 45 && (!v.bout || v.bloque > 1))) {
        if (v.bout) v.bloque = 0;
        prolonger(v, t);
        if (v.route.size() < 2) { v.route.clear(); v.v = std::max(0.f, v.v - 7 * dt); v.p = v.p + v.dir * (v.v * dt); return; }
    }
    float permise = v.ordre == Vehicule::ARRETE ? 0 : v.allure * v.facteur;
    auto s_arreter = [&](float d) { permise = std::min(permise, d <= 0 ? 0.f : std::sqrt(2 * FREIN * d)); };
    if (v.bout) s_arreter(v.route.back().s - v.s - 1);
    if (v.ordre == Vehicule::SUIT) if (const Vehicule* q = trouver(v.suivi)) { const float d = loin_au_sol(q->p, v.p); permise = std::min(30.f, std::max(8.f, q->v + (d - 14) * 0.5f)); if (d < 9) permise = std::min(permise, q->v * 0.6f); }

    // Ce qu'il y a devant : virages, voitures, Spider-Man. En fuite, il change de file plutôt que d'attendre.
    const float vue = 9 + v.v * v.v / (2 * FREIN);
    V3 d0;
    sur_route(v, v.s, &d0);
    auto pris = [&](V3 p, V3 dir) {
        for (const Bloc& b : t.mobiles.liste) {
            if (loin_au_sol(b.centre, v.p) < 0.8f) continue;       // lui-même
            const V3 e = p - b.centre;
            if (std::fabs(e.y) > 3) continue;
            const float le = std::fabs(scal(e, b.avant)), la = std::fabs(scal(e, V3{b.avant.z, 0, -b.avant.x}));
            if (le < b.demi_longueur + 0.6f && la < b.demi_largeur + g.demi_largeur && scal(b.centre - v.p, dir) > 0) return true;
        }
        for (const auto& q : l_) {
            if (&q.second == &v || !q.second.visible) continue;
            const V3 e = p - q.second.p;
            if (std::fabs(e.y) < 3 && std::fabs(scal(e, q.second.dir)) < 3.6f && std::fabs(scal(e, q.second.droite())) < g.demi_largeur + 1.3f && scal(q.second.p - v.p, dir) > 0) return true;
        }
        return false;
    };
    auto obstacle = [&](float ecart) {
        for (float d = 2; d < vue; d += 1.6f) {
            V3 dir;
            V3 p = sur_route(v, std::min(v.s + g.avant + d, v.route.back().s), &dir);
            p = p + V3{dir.z, 0, -dir.x} * ecart;
            if (pris(p, dir)) return d;
        }
        return 1e9f;
    };
    float dv = 1;                                         // virage le plus serré à venir
    for (float d = 2; d < 14; d += 4) { V3 x; sur_route(v, std::min(v.s + d, v.route.back().s), &x); dv = std::min(dv, scal(unite(plat(x)), unite(plat(d0)))); }
    if (dv < 0.93f) permise = std::min(permise, v.presse ? 9.f : 5.5f);
    bool gene = false;
    if (v.ordre != Vehicule::ARRETE) {
        float libre = obstacle(v.ecart_voulu);
        if (v.presse && libre < vue) for (float e : {0.f, -3.2f, 3.2f}) { const float x = obstacle(e); if (x > libre + 4) { libre = x; v.ecart_voulu = e; } }
        else if (v.presse && v.ecart_voulu != 0 && obstacle(0) > 1e8f) v.ecart_voulu = 0;
        if (libre < 1e8f) { if (v.bloque < 4) s_arreter(libre - 2.5f); gene = libre < 6; }
        if (!heros_dessus && !v.presse) {
            const V3 e = heros - v.p;
            const float devant = scal(plat(e), v.dir);
            if (devant > 0 && devant < vue && std::fabs(scal(e, v.droite())) < 1.8f && std::fabs(e.y) < 1.5f) { s_arreter(devant - 4.5f); gene = true; }
        }
    }
    v.v = std::max(0.f, v.v + borner(permise - v.v, -(gene ? 14.f : 8.f) * dt, ELAN * dt));
    v.bloque = v.v < 0.3f && v.ordre != Vehicule::ARRETE ? v.bloque + dt : std::max(0.f, v.bloque - dt * 0.5f);       // après quatre secondes, il force le passage
    v.ecart += borner(v.ecart_voulu - v.ecart, -3.5f * dt, 3.5f * dt) * std::min(1.f, v.v / 4);
    const float s = v.s + v.v * dt;
    if (s >= v.route.back().s && !v.bout) { prolonger(v, t); }
    v.s = std::min(s, v.route.back().s);
    V3 dir;
    V3 but = sur_route(v, v.s, &dir);
    dir = unite(dir);
    but = but + V3{dir.z, 0, -dir.x} * v.ecart;
    // L'essieu arrière est tiré par l'avant.
    const V3 d = but + dir * 1.2f - (v.p - v.dir * 1.2f);
    const V3 voulu = unite(scal(d, d) > 0.01f ? d : v.dir);
    v.dir = unite(v.dir + (voulu - v.dir) * std::min(1.f, (2 + v.v) * dt));
    v.p = v.p + (but - v.p) * std::min(1.f, 9 * dt);
    v.roue = std::fmod(v.roue + v.v * dt / g.rayon, 6.2831853f);
    if (v.route.size() > 40 && v.s > 60) {                // oublier la route faite
        size_t k = 0;
        while (k + 2 < v.route.size() && v.route[k + 1].s < v.s - 5) k++;
        v.route.erase(v.route.begin(), v.route.begin() + long(k));
        const float zero = v.route[0].s;
        for (Vehicule::Point& q : v.route) q.s -= zero;
        v.s -= zero;
    }
}

void Vehicules::avancer(const Terrain& t, V3 heros, bool heros_dessus, float dt, std::vector<uint32_t>& arrives) {
    for (auto& i : l_) {
        Vehicule& v = i.second;
        if (!v.gabarit) { auto g = gabarits.find(v.modele); if (g != gabarits.end()) { v.gabarit = g->second; v.refaire = true; } }
        conduire(v, t, heros, heros_dessus, dt);
        for (int k = 0; k < Vehicule::SIEGES; k++) {      // ouverte en un tiers de seconde, repoussée quand le passager est dehors
            float& q = v.portes[k];
            if (q >= 0 && (q += dt) > 2.3f) q = -1;
            const int cran = q < 0 ? 0 : int(8 * std::max(0.f, std::min({1.f, q / 0.35f, (2.2f - q) / 0.4f})) + 0.5f);
            if (cran != v.crans[k]) { v.crans[k] = cran; v.refaire = true; }
        }
        if (v.ordre == Vehicule::ROULE && loin_au_sol(v.p, v.but) < (v.voie < 0 && v.bout ? 3.f : 14.f)) { v.ordre = Vehicule::ARRETE; arrives.push_back(i.first); }
    }
}

void Vehicules::publier(Terrain& t, Foule* f) const {
    if (f) f->obstacles.clear();
    for (const auto& i : l_) {
        const Vehicule& v = i.second;
        if (!v.visible || (!v.p.x && !v.p.z)) continue;      // à l'origine : le script ne l'a pas encore placée
        const GabaritVehicule rien;
        const GabaritVehicule& g = v.gabarit ? *v.gabarit : rien;
        Bloc b;
        b.avant = unite(plat(v.dir));
        b.vitesse = v.dir * v.v;
        b.demi_largeur = g.demi_largeur - 0.08f;
        b.centre = v.p + v.dir * ((g.z0 + g.z1) / 2);
        b.demi_longueur = (g.z1 - g.z0) / 2;
        b.hauteur = g.capot;
        t.mobiles.liste.push_back(b);
        if (f) f->obstacles.push_back(b);
        b.centre = v.p + v.dir * ((g.cabine0 + g.cabine1) / 2);
        b.demi_longueur = (g.cabine1 - g.cabine0) / 2;
        b.hauteur = g.toit;
        if (g.toit > g.capot + 0.05f) t.mobiles.liste.push_back(b);
    }
}

std::vector<std::pair<uint32_t, const Vehicule*>> Vehicules::liste() const {
    std::vector<std::pair<uint32_t, const Vehicule*>> l;
    for (const auto& i : l_) l.push_back({i.first, &i.second});
    return l;
}

// ------------------------------------------------------------------ dessin

void Vehicules::assembler(Vehicule& v) {
    v.lots.clear(); v.normales.clear(); v.couleurs.clear();
    for (const GabaritVehicule::Piece& x : v.gabarit->pieces) {
        if (v.cachees.count(x.nom)) continue;
        auto teinte = v.teintes.find(x.nom);
        // Une portière ouverte tourne autour de sa charnière, son origine.
        static const char* const PORTES[Vehicule::SIEGES] = {"DOOR_FL", "DOOR_FR", "DOOR_RL", "DOOR_RR"};
        float ouverte = 0;
        for (int q = 0; q < Vehicule::SIEGES; q++) if (v.crans[q] && !x.nom.compare(0, 7, PORTES[q])) ouverte = float(v.crans[q]) * (q % 2 ? -0.135f : 0.135f);
        const float co = std::cos(ouverte), si = std::sin(ouverte);
        for (const GabaritVehicule::Bout& b : x.bouts) {
            std::string tex = b.texture;
            bool peint = b.peint;
            if (b.peau >= 0) { const auto& l = v.gabarit->peaux[size_t(b.peau)]; tex = l[size_t(std::max(0, v.variante)) % l.size()]; }
            if (tex.find("COP") != std::string::npos || tex.find("POLICE") != std::string::npos) peint = false;
            size_t k = 0;
            while (k < v.lots.size() && v.lots[k].texture != tex) k++;
            if (k == v.lots.size()) { v.lots.push_back({}); v.lots.back().texture = tex; v.normales.push_back({}); v.couleurs.push_back({}); }
            Lot& l = v.lots[k];
            const uint16_t base = uint16_t(l.sommets.size());
            l.sommets.insert(l.sommets.end(), b.lot.sommets.begin(), b.lot.sommets.end());
            for (uint16_t i : b.lot.indices) l.indices.push_back(uint16_t(base + i));
            v.normales[k].insert(v.normales[k].end(), b.normales.begin(), b.normales.end());
            if (ouverte != 0) for (size_t i = base; i < l.sommets.size(); i++) {
                SommetRendu& s = l.sommets[i];
                const float dx = s.x - x.p.x, dz = s.z - x.p.z;
                s.x = x.p.x + dx * co + dz * si; s.z = x.p.z + dz * co - dx * si;
                V3& n = v.normales[k][i];
                n = {n.x * co + n.z * si, n.y, n.z * co - n.x * si};
            }
            const V3 t = peint && teinte != v.teintes.end() ? teinte->second * 1.2f : V3{1, 1, 1};
            for (const SommetRendu& s : b.lot.sommets) v.couleurs[k].push_back({float(s.c[0]) * t.x, float(s.c[1]) * t.y, float(s.c[2]) * t.z});
        }
    }
    v.refaire = false;
    v.vu = ++vu_;
}

void Vehicules::peindre(Vehicule& v) {
    const M4 r = repere(unite(plat(v.dir)), {});
    const V3 soleil = unite(lumiere.soleil);
    for (size_t k = 0; k < v.lots.size(); k++)
        for (size_t i = 0; i < v.lots[k].sommets.size(); i++) {
            const float d = std::max(0.f, scal(r.direction(v.normales[k][i]), soleil));
            const V3& c = v.couleurs[k][i];
            uint8_t* q = v.lots[k].sommets[i].c;
            q[0] = uint8_t(std::min(255.f, c.x * (lumiere.ambiant.x + lumiere.direct.x * d)));
            q[1] = uint8_t(std::min(255.f, c.y * (lumiere.ambiant.y + lumiere.direct.y * d)));
            q[2] = uint8_t(std::min(255.f, c.z * (lumiere.ambiant.z + lumiere.direct.z * d)));
        }
    v.dir_peinte = v.dir;
    v.version++;
}

void Vehicules::montrer(V3 oeil, V3 regard, std::vector<Objet>& objets) {
    std::vector<std::pair<float, Vehicule*>> l;
    for (auto& i : l_) {
        Vehicule& v = i.second;
        const V3 d = v.p - oeil;
        if (!v.visible || !v.gabarit || (!v.p.x && !v.p.z) || norme(d) > 260 || scal(d, regard) < -8) continue;
        l.push_back({norme(d), &v});
    }
    std::sort(l.begin(), l.end());
    for (int k = 0; k < MONTRES; k++) {
        Objet o[3];
        for (int i = 0; i < 3; i++) o[i].nom = "AUTO" + std::to_string(k) + (i ? (i == 1 ? "A" : "B") : "");
        if (size_t(k) < l.size()) {
            Vehicule& v = *l[size_t(k)].second;
            const GabaritVehicule& g = *v.gabarit;
            if (images_communes) {                        // les gabarits n'ont que leurs propres images
                bool la = false;
                for (const auto& i : g.images) la = la || i.first == PETITS;
                if (!la) { auto h = std::make_shared<GabaritVehicule>(g); for (const auto& i : *images_communes) h->images.push_back(i); gabarits[v.modele] = h; v.gabarit = h; }
            }
            if (v.refaire) { assembler(v); peindre(v); }
            else if (scal(v.dir, v.dir_peinte) < 0.96f) peindre(v);
            const M4 place = repere(v.dir, v.p);
            for (int i = 0; i < 3; i++) {
                o[i].images = &v.gabarit->images;
                o[i].modele = v.vu;
                o[i].boite.ajouter(v.p - V3{4.6f, 0.3f, 4.6f}); o[i].boite.ajouter(v.p + V3{4.6f, 3.4f, 4.6f});
                o[i].version = i ? 1 : v.version;
                o[i].lots = i ? &v.gabarit->roues[i - 1] : &v.lots;
                o[i].place = place;
                if (!i) continue;
                M4 r;
                const float co = std::cos(v.roue), si = std::sin(v.roue);
                r.m[1][1] = co; r.m[1][2] = si; r.m[2][1] = -si; r.m[2][2] = co;
                r.m[3][1] = v.gabarit->rayon; r.m[3][2] = i == 1 ? v.gabarit->avant : v.gabarit->arriere;
                o[i].place = r * place;
            }
        }
        for (const Objet& x : o) objets.push_back(x);
    }
}

}  // namespace sm2
