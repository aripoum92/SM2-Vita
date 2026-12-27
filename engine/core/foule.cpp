#include "foule.hpp"
#include <algorithm>

namespace sm2 {

namespace {
constexpr float TRONCON = 2.5f, LARGEUR = 1;   // trottoirs : tronçons de 2,5 m et sept couloirs d'un mètre
constexpr int COULOIRS = 7;
constexpr float FREIN = 4.5f, AVANCEE = 1.3f;   // freinage en m/s² ; du pare-chocs à l'essieu avant, en m
const V3 HAUT{0, 1, 0};

float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
V3 plat(V3 v) { return {v.x, 0, v.z}; }
V3 droite_de(V3 a) { return {a.z, 0, -a.x}; }
float loin_au_sol(V3 a, V3 b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z)); }
float ecart_couloir(int c) { return float(c - COULOIRS / 2) * LARGEUR; }
bool libre_en(uint8_t masque, int c) { return c >= 0 && c < COULOIRS && (masque >> c & 1); }

M4 repere(V3 avant, V3 haut, V3 p) {
    const V3 d = unite(vect(haut, avant)), h = vect(avant, d);
    M4 m;
    const V3 l[4] = {d, h, avant, p};
    for (int i = 0; i < 4; i++) { m.m[i][0] = l[i].x; m.m[i][1] = l[i].y; m.m[i][2] = l[i].z; }
    return m;
}

const char* const MODELES[] = {"PED_MALE_NORM_TEE", "PED_FEM_NORM", "PED_MALE_FAT_COAT", "PED_FEM_TRNDY", "PED_MALE_NORM_COAT", "PED_MALE_FAT_JACKET"};
constexpr int NB_MODELES = int(sizeof MODELES / sizeof *MODELES);

// Vitesse au sol d'une marche : recul du pied posé, dans le repère du personnage.
float vitesse_du_pied(const Personnage& p, const Animation& a) {
    const int pieds[2] = {p.squelette.trouver("bip01 l foot"), p.squelette.trouver("bip01 r foot")};
    if (pieds[0] < 0 || pieds[1] < 0) return 0;
    std::vector<float> v;
    std::vector<M4> os;
    float avant[2] = {};
    for (int i = 0; i < a.images; i++) {
        p.squelette.poser(a.image(i), os);
        const M4 &g = os[size_t(pieds[0])], &d = os[size_t(pieds[1])];
        const int b = g.m[3][1] < d.m[3][1] ? 0 : 1;
        if (i) v.push_back((avant[b] - (b ? d : g).m[3][2]) * a.ips);
        avant[0] = g.m[3][2]; avant[1] = d.m[3][2];
    }
    if (v.empty()) return 0;
    std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
    return v[v.size() / 2];
}

// Cherche où est le milieu d'un carrefour et ce qui en part, dans ce quartier et chez le voisin qui le partage.
template <class F> void autour(const Terrain& t, const std::shared_ptr<const Voies>& r, int carrefour, F f) {
    if (carrefour < 0 || size_t(carrefour) >= r->carrefours.size()) return;
    f(r, carrefour);
    const uint16_t bord = r->carrefours[size_t(carrefour)].bord;
    if (!bord) return;
    for (auto& q : t.voies)
        if (q.second && q.second->quartier != r->quartier)
            for (size_t i = 0; i < q.second->carrefours.size(); i++)
                if (q.second->carrefours[i].bord == bord) f(q.second, int(i));
}

struct Assemblage { const char* modele; int parties[3]; int poids; };
// Numéros de sous-modèles : A = 0 taxi, 1 enseigne, 2-3 avants, 4-6 arrières, 7-8 essieux ; B = 0-1 essieux, 2-3 avants,
// 4 plateau, 5 familiale, 6 dépanneuse chargée, 7 fourgon.
const Assemblage ASSEMBLAGES[] = {
    {"V_CITYCARA", {0, 1, -1}, 9}, {"V_CITYCARA", {2, 4, -1}, 3}, {"V_CITYCARA", {3, 4, -1}, 3}, {"V_CITYCARA", {2, 5, -1}, 2}, {"V_CITYCARA", {3, 5, -1}, 2},
    {"V_CITYCARA", {2, 6, -1}, 1}, {"V_CITYCARA", {3, 6, -1}, 1}, {"V_CITYCARB", {2, 4, -1}, 1}, {"V_CITYCARB", {3, 4, -1}, 1}, {"V_CITYCARB", {2, 5, -1}, 1},
    {"V_CITYCARB", {3, 5, -1}, 1}, {"V_CITYCARB", {2, 7, -1}, 2}, {"V_CITYCARB", {3, 6, -1}, 1},
};

// Les carrosseries sont grises dans le jeu : la couleur les multiplie.
const float COULEURS[][3] = {{1.2f, 1.2f, 1.2f}, {0.95f, 0.98f, 1.02f}, {0.7f, 0.72f, 0.76f}, {0.26f, 0.27f, 0.3f}, {1.1f, 0.24f, 0.2f},
                             {0.62f, 0.14f, 0.18f}, {0.3f, 0.42f, 0.95f}, {0.2f, 0.28f, 0.55f}, {0.25f, 0.5f, 0.36f}, {1.1f, 0.95f, 0.7f}, {0.5f, 0.62f, 0.7f}};
constexpr int NB_COULEURS = int(sizeof COULEURS / sizeof *COULEURS);

constexpr float IMPASSE = 1e9f;
}  // namespace

// ------------------------------------------------------------------ chargement

Foule::Foule() {
    modeles_.resize(size_t(NB_MODELES));
    gens_.reserve(PASSANTS_MAX);
    autos_vivantes_.reserve(VOITURES_MAX);
}

bool Foule::etape(Archive& a) {
    if (etape_ > NB_MODELES) return false;
    if (etape_ == 0) { if (charger_voitures(a)) voitures_pretes_.store(true, std::memory_order_release); }
    else if (charger_passant(a, passants_prets_.load(std::memory_order_relaxed))) passants_prets_.fetch_add(1, std::memory_order_release);
    return ++etape_ <= NB_MODELES;
}

bool Foule::charger_passant(Archive& a, int rang) {
    ModelePassant& m = modeles_[size_t(rang)];
    m = ModelePassant();
    const std::string nom = MODELES[etape_ - 1];
    if (!m.p.charger(a, nom, nom, "ped_male_skel")) return false;
    m.femme = nom.find("FEM") != std::string::npos;
    const std::string s = m.femme ? "F" : "M";
    std::vector<std::string> marches, courses = {"CIV" + s + "RUN2"}, attentes = {"CIVSWAITIDL", "CIVMIDL", "CIVSCELLTALK", "CIVSCELLLISTEN"},
                             saluts = {"CIVSPOINT_45DEG", "CIVSWAVE1", "CIVSCHEER1", "CIVSCHEER2"}, assis = {"CIVSSIT", "CIVSSIT2", "CIVSSIT3"};
    for (const char* n : {"WALK", "WALK1", "WALK2", "WALK3", "WALK4", "WALK5", "WALK6"}) marches.push_back("CIV" + s + n);
    std::vector<std::string> tous = marches;
    for (auto* l : {&courses, &attentes, &saluts, &assis}) tous.insert(tous.end(), l->begin(), l->end());
    m.p.prendre_animations(a, nom, tous);
    m.p.prendre_animations(a, "CITY", tous);
    auto ranger = [&](const std::vector<std::string>& noms, std::vector<Allure>& l, bool mesurer) {
        for (const std::string& n : noms)
            if (const Animation* x = m.p.animation(n)) {
                const float v = mesurer ? vitesse_du_pied(m.p, *x) : 0;
                if (!mesurer || v > 0.6f) l.push_back({x, v});      // les pas de flânerie bloqueraient les autres
            }
    };
    ranger(marches, m.marches, true); ranger(courses, m.courses, true);
    ranger(attentes, m.attentes, false); ranger(saluts, m.saluts, false); ranger(assis, m.assis, false);
    if (m.marches.empty()) return false;
    if (m.courses.empty()) m.courses = m.marches;
    // Les listes de textures du jeu donnent des habits ; on les combine plus librement.
    m.habits.resize(m.p.lots.size());
    for (int v = 0; v < m.p.variantes(); v++) {
        const Corps c = m.p.nouveau_corps(0, v);
        for (size_t k = 0; k < c.lots.size(); k++)
            if (std::find(m.habits[k].begin(), m.habits[k].end(), c.lots[k].texture) == m.habits[k].end()) m.habits[k].push_back(c.lots[k].texture);
    }
    return true;
}

// Une voiture du jeu est un assemblage : un avant, un arrière et deux essieux, placés par le squelette de l'ensemble.
bool Foule::charger_voitures(Archive& a) {
    const auto tenu = a.partage("CITY");
    if (!tenu) return false;
    const Paquet& p = *tenu;
    // Feux, pneus, vitres et enseigne tiennent dans une seule image : un appel d'affichage au lieu de quatre.
    struct Coin { const char* nom; int x, y, l, h; };
    const Coin COINS[] = {{"V_ITM_TAXI_SIGN", 0, 0, 128, 64}, {"V_ITM_TIRE", 128, 0, 64, 64}, {"V_ITM_CAR_LIGHT1", 192, 0, 64, 32}, {"V_ITM_CAR_WINDOW", 192, 32, 64, 32}};
    auto petits = std::make_shared<Image>();
    petits->l = 256; petits->h = 64;
    petits->rgba.assign(256 * 64 * 4, 255);
    auto lire = [&](const std::string& nom, Image& im) {
        const Ressource* r = p.trouver(nom, R_TEXTURE);
        return r && lire_texture(p.vue(*r), im) == Lecture::OK && im.l > 0 && im.h > 0;
    };
    for (const Coin& c : COINS) {
        Image im;
        if (!lire(c.nom, im)) continue;
        for (int y = 0; y < c.h; y++)
            for (int x = 0; x < c.l; x++)
                for (int k = 0; k < 3; k++) petits->rgba[size_t(((c.y + y) * 256 + c.x + x) * 4 + k)] = im.rgba[size_t(((y * im.h / c.h) * im.l + x * im.l / c.l) * 4 + k)];
    }
    images_autos_.push_back({"VOITURES_PETITS", petits});

    struct Source { Modele m; Squelette s; };
    std::map<std::string, Source> sources;
    for (const char* n : {"V_CITYCARA", "V_CITYCARB"}) {
        const Ressource *r = p.trouver(n, R_MODELE), *s = p.trouver(n, R_SQUELETTE);
        Source& o = sources[n];
        if (!r || !s || !lire_modele(n, p.vue(*r), o.m) || !o.s.lire(p.vue(*s))) return false;
    }
    for (const Assemblage& as : ASSEMBLAGES) {
        const Source& src = sources[as.modele];
        const bool grande = as.modele[9] == 'B';
        auto os = [&](const char* nom) {
            V3 q;
            int reste = int(src.s.os.size());             // des parents en boucle ne doivent pas bloquer
            for (int i = src.s.trouver(nom); i >= 0 && reste-- > 0; i = src.s.os[size_t(i)].parent) q = q + src.s.os[size_t(i)].decalage;
            return q;
        };
        const V3 av = os("df"), ar = os("dr"), av2 = os("pf");
        ModeleVoiture v;
        v.poids = as.poids;
        v.taxi = as.parties[0] == 0;
        auto numero = [](const Morceau& o) { return o.sous_modele.size() < 3 ? -1 : std::atoi(o.sous_modele.c_str() + o.sous_modele.size() - 3); };
        auto ajouter = [&](std::vector<Lot>& lots, const Morceau& o, V3 decalage, bool corps) {
            if (o.programme == "smtranslucent") return;             // ombre et faisceau des phares
            std::string tex = majuscules(o.texture);
            const Coin* coin = nullptr;
            for (const Coin& c : COINS) if (tex == c.nom) coin = &c;
            if (coin) tex = "VOITURES_PETITS";
            else {
                bool deja = false;
                for (auto& i : images_autos_) deja = deja || i.first == tex;
                auto im = std::make_shared<Image>();
                if (!deja && lire(tex, *im)) images_autos_.push_back({tex, im});
            }
            size_t k = 0;
            while (k < lots.size() && lots[k].texture != tex) k++;
            if (k == lots.size()) { lots.push_back({}); lots.back().texture = tex; if (corps) { v.normales.push_back({}); v.teinte.push_back({}); } }
            Lot& l = lots[k];
            const uint16_t base = uint16_t(l.sommets.size());
            const bool peint = o.programme == "smshiny" && o.matiere != "no tint" && tex.find("TAXI") == std::string::npos && tex != "V_ITM_WRECKED" && tex != "V_ITM_GEN_2_TRK";
            for (const Sommet& s : o.sommets) {
                const V3 q = s.p + decalage;
                float tu = s.u, tv = s.v;
                if (coin) {                // une demi-case de marge : les voisines ne débordent pas
                    tu = (float(coin->x) + 0.5f + borner(tu, 0, 1) * float(coin->l - 1)) / 256;
                    tv = (float(coin->y) + 0.5f + borner(tv, 0, 1) * float(coin->h - 1)) / 64;
                }
                SommetRendu r{q.x, q.y, q.z, tu, tv, {s.c[0], s.c[1], s.c[2], 255}};
                if (o.programme == "smglass") r.c[0] = r.c[1] = r.c[2] = 128;
                l.sommets.push_back(r);
                if (corps) { v.normales[k].push_back(s.n); v.teinte[k].push_back(peint); }
            }
            for (uint32_t i : o.indices) l.indices.push_back(uint16_t(base + i));
        };
        for (const Morceau& o : src.m.morceaux) if (numero(o) == (grande ? 0 : 7)) ajouter(v.essieu, o, {}, false);
        v.rayon = 0;
        for (const Lot& l : v.essieu) for (const SommetRendu& s : l.sommets) v.rayon = std::max(v.rayon, s.y);
        if (v.essieu.empty() || v.rayon <= 0) return false;
        // Repère d'une voiture : sur le sol, au milieu des quatre roues.
        const V3 origine{(av.x + av2.x) / 2, av.y - v.rayon, (av.z + ar.z) / 2};
        v.avant = av.z - origine.z;
        v.arriere = ar.z - origine.z;
        for (int part : as.parties) {
            if (part < 0) continue;
            const char* nom = v.taxi ? (part ? "taxi_sign" : "taxi") : part < 4 ? "front_a" : "rear_a";
            for (const Morceau& o : src.m.morceaux) if (numero(o) == part) ajouter(v.lots, o, os(nom) - origine, true);
        }
        Boite b;
        for (const Lot& l : v.lots) for (const SommetRendu& s : l.sommets) b.ajouter({s.x, s.y, s.z});
        if (b.vide()) return false;
        v.demi_largeur = (b.max.x - b.min.x) / 2;
        v.z0 = b.min.z; v.z1 = b.max.z; v.toit = b.max.y;
        // Deux boîtes suffisent pour se poser dessus : la caisse et la cabine.
        v.cabine0 = 1e9f; v.cabine1 = -1e9f;
        const float seuil = v.toit - (v.taxi ? 0.6f : 0.2f);        // le taxi porte une enseigne
        for (const Lot& l : v.lots) for (const SommetRendu& s : l.sommets) if (s.y > seuil) { v.cabine0 = std::min(v.cabine0, s.z); v.cabine1 = std::max(v.cabine1, s.z); }
        for (const Lot& l : v.lots) for (const SommetRendu& s : l.sommets) if (s.z < v.cabine0 - 0.6f || s.z > v.cabine1 + 0.6f) v.capot = std::max(v.capot, s.y);
        if (v.taxi) v.toit -= 0.35f;
        v.capot = v.capot > 0 ? std::min(v.capot, v.toit) : v.toit;
        autos_.push_back(std::move(v));
    }
    return !autos_.empty();
}

// ------------------------------------------------------------------ réseau

V3 Foule::point(const Voie& w, float s, V3& dir) {
    s = borner(s, 0, w.longueur);
    for (size_t i = 0; i + 1 < w.points.size(); i++) {
        const V3 d = w.points[i + 1] - w.points[i];
        const float l = std::sqrt(scal(d, d));
        if (l < 1e-4f) continue;
        dir = d * (1 / l);
        if (s <= l || i + 2 >= w.points.size()) return w.points[i] + dir * std::min(s, l);
        s -= l;
    }
    return w.points.empty() ? V3{} : w.points.back();
}

bool Foule::voit(V3 p) const {
    const V3 d = plat(p - oeil_);
    const float l = std::sqrt(scal(d, d));
    return l < 4 || scal(d, regard_) > 0.6f * l;
}

// Hors de vue entre `pres` et `pres` + 15 m, ou bien au loin. Au tout début, tout près aussi : la rue est déjà habitée.
bool Foule::endroit_permis(V3 p, bool& visible) const {
    const float d = loin_au_sol(p, joueur_);
    visible = voit(p);
    if (peuplement_ > 0) return d > 7 && d < pres + 10;
    return d < loin && d > (visible ? loin * 0.85f : pres) && (visible || d < pres + 15);
}

bool Foule::choisir_voie(const Terrain& t, bool trottoir, std::shared_ptr<const Voies>& r, int& voie, float& s) {
    int n = 0;
    auto proche = [&](const std::shared_ptr<const Voies>& q) {
        return q && joueur_.x > q->boite.min.x - loin && joueur_.x < q->boite.max.x + loin && joueur_.z > q->boite.min.z - loin && joueur_.z < q->boite.max.z + loin;
    };
    for (auto& q : t.voies) if (proche(q.second)) n += int((trottoir ? q.second->trottoirs : q.second->routes).size());
    int k = tirer(n);
    for (auto& q : t.voies) {
        if (!proche(q.second)) continue;
        const std::vector<Voie>& l = trottoir ? q.second->trottoirs : q.second->routes;
        if (k >= int(l.size())) { k -= int(l.size()); continue; }
        r = q.second;
        voie = k;
        s = tirer() * l[size_t(k)].longueur;
        return n > 0;
    }
    return false;
}

// Un tronçon de trottoir est coupé en sept couloirs. Un couloir est praticable si le sol y est à la hauteur du
// trottoir et si ni mur ni mobilier ne le coupe.
uint8_t Foule::couloirs(const Terrain& t, const Voie& w, float s0, float s1) const {
    V3 da, db, dm;
    const V3 a = point(w, s0, da), b = point(w, s1, db), m = point(w, (s0 + s1) / 2, dm);
    const V3 na = droite_de(da), nb = droite_de(db), nm = droite_de(dm);
    const bool pont = w.options & 0x20;
    auto sol = [&](V3 p, float& y) {
        Impact i;
        if (!t.collision.rayon(p + V3{0, 0.6f, 0}, HAUT * -1.f, 2.4f, i)) return false;
        y = i.point.y;
        return true;
    };
    float ya, yb, ym;
    if (!sol(a, ya) || !sol(b, yb) || !sol(m, ym) || std::fabs(ya - ym) > 0.12f || (!pont && (yb < b.y - 1.12f || yb > b.y - 0.4f || std::fabs(yb - ym) > 0.12f))) return 0;
    // Distance aux murs, de chaque côté.
    float mur[2] = {3.4f, 3.4f};
    for (int c = 0; c < 2; c++) {
        Impact i;
        if (t.collision.rayon(m + V3{0, 0.1f, 0}, nm * (c ? 1.f : -1.f), 3.8f, i)) mur[c] = i.distance - 0.4f;
    }
    uint8_t masque = 0;
    for (int c = 0; c < COULOIRS; c++) {
        const float e = ecart_couloir(c);
        if (std::fabs(e) > mur[e > 0] || (pont && std::fabs(e) > 1)) continue;
        const V3 pa = a + na * e, pb = b + nb * e;
        float y;
        bool plan = sol(m + nm * e, y) && std::fabs(y - ym) < 0.1f;
        for (float x : {-0.3f, 0.3f})      // les deux pieds, pas seulement l'axe
            plan = plan && sol(pa + na * x, y) && std::fabs(y - ya) < 0.1f && sol(pb + nb * x, y) && std::fabs(y - yb) < 0.1f;
        if (!plan) continue;
        const V3 d = pb - pa;
        const float l = std::sqrt(scal(d, d)) + 0.3f;
        bool bouche = false;
        const V3 essais[3] = {nm * 0.28f + V3{0, yb + 0.35f - a.y, 0}, nm * -0.28f + V3{0, yb + 0.35f - a.y, 0}, V3{0, yb + 1.25f - a.y, 0}};
        for (int k = 0; k < 3 && !bouche; k++) {
            Impact i;
            bouche = t.collision.rayon(pa + essais[k], d, l, i) || t.mobilier.rayon(pa + essais[k], d, l, i);
        }
        if (!bouche) masque |= uint8_t(1 << c);
    }
    return masque;
}

// Peut-on aller droit de a à b (au sol) sans descendre du trottoir ni toucher un mur ?
bool Foule::passage(const Terrain& t, V3 a, V3 b) const {
    const V3 d = plat(b - a);
    const float l = std::sqrt(scal(d, d));
    if (l < 0.05f) return true;
    const V3 u = d * (1 / l), n = droite_de(u);
    Impact i;
    const int pas = std::max(2, int(std::ceil(l / 0.6f)));
    // Le milieu d'abord : si c'est la chaussée, inutile de continuer.
    for (int k = 0; k <= pas; k++) {
        const int r = k == 0 ? pas / 2 : k <= pas / 2 ? k - 1 : k;
        const V3 q = a + d * (float(r) / float(pas));
        for (float e : {0.f, 0.25f, -0.25f})
            if (!t.collision.rayon({q.x + n.x * e, a.y + 0.6f, q.z + n.z * e}, HAUT * -1.f, 0.75f, i) || std::fabs(i.point.y - a.y) > 0.1f) return false;
    }
    for (V3 e : {n * 0.28f + V3{0, 0.35f, 0}, n * -0.28f + V3{0, 0.35f, 0}, V3{0, 1.25f, 0}})
        if (t.collision.rayon(a + e, u, l + 0.3f, i) || t.mobilier.rayon(a + e, u, l + 0.3f, i)) return false;
    return true;
}

// ------------------------------------------------------------------ passants

// Couloirs du tronçon suivant, dans le sens de la marche. Au bout de la voie, ceux d'ici.
void Foule::regarder_devant(Passant& p, const Terrain& t) const {
    const Voie& w = p.reseau->trottoirs[size_t(p.voie)];
    const int k = p.troncon + p.sens;
    p.devant = k >= 0 && float(k) * TRONCON < w.longueur ? couloirs(t, w, float(k) * TRONCON, std::min(w.longueur, float(k + 1) * TRONCON)) : p.libre;
}

void Foule::jouer(Passant& p, const Animation* a, float cadence) {
    p.cadence = cadence;
    if (!a || a == p.anim) return;
    p.depart = p.trame;
    p.fondu = p.anim ? 0.25f : 0;
    p.anim = a;
    p.temps = tirer() * a->duree;          // deux voisins ne marchent pas au même pas
}

// Un nouvel individu dans cet emplacement ; ses sommets resservent s'il a le même corps que le précédent.
void Foule::habiller(Passant& p, int modele) {
    const unsigned vu = p.modele_vu, version = p.version;
    const ModelePassant& m = modeles_[size_t(modele)];
    Corps corps = !p.corps.lots.empty() && p.modele == modele ? std::move(p.corps) : m.p.nouveau_corps(0, 0);
    p = Passant();
    p.modele = modele;
    p.corps = std::move(corps);
    for (size_t l = 0; l < p.corps.lots.size(); l++) p.corps.lots[l].texture = m.habits[l][size_t(tirer(int(m.habits[l].size())))];
    p.trame = p.depart = m.p.squelette.repos;
    p.modele_vu = vu + 1;
    p.version = version + 1;
}

void Foule::sieges(const std::string& quartier, const std::vector<Quartier::Siege>& l) {
    for (Place& x : places_) if (x.quartier == quartier && x.par >= 0 && size_t(x.par) < gens_.size()) gens_[size_t(x.par)].actif = false;
    places_.erase(std::remove_if(places_.begin(), places_.end(), [&](const Place& x) { return x.quartier == quartier; }), places_.end());
    for (const Quartier::Siege& x : l) if (tirer() < x.part) places_.push_back({quartier, x.p, x.avant});
}

// Au plus huit personnes assises, à moins de 30 m. Elles prennent la place d'un passant que l'on ne voit pas.
void Foule::asseoir(const Terrain& t) {
    const int prets = passants_prets_.load(std::memory_order_acquire);
    int assis = 0;
    for (size_t k = 0; k < places_.size(); k++) {
        Place& x = places_[k];
        if (x.par >= 0 && (size_t(x.par) >= gens_.size() || !gens_[size_t(x.par)].actif || gens_[size_t(x.par)].conduite != ASSIS || gens_[size_t(x.par)].troncon != int(k))) x.par = -1;
        const float d = std::max(loin_au_sol(x.p, joueur_), std::fabs(x.p.y - joueur_.y) * 5);
        if (x.par >= 0) { if (d > 36) { gens_[size_t(x.par)].actif = false; x.par = -1; } else assis++; }
        if (x.par >= 0 || d > 30 || assis >= std::min(8, passants) || !prets) continue;
        int libre = -1;
        for (size_t i = 0; i < gens_.size() && i < size_t(passants); i++) {
            const Passant& p = gens_[i];
            if (!p.actif) { libre = int(i); break; }
            if (libre < 0 && p.conduite != ASSIS && !voit(p.pos)) libre = int(i);
        }
        if (libre < 0) continue;
        const int modele = tirer(prets);
        const ModelePassant& m = modeles_[size_t(modele)];
        if (m.assis.empty()) continue;
        Passant& p = gens_[size_t(libre)];
        habiller(p, modele);
        p.conduite = ASSIS;
        p.troncon = int(k);
        p.pos = x.p;
        p.avant = x.avant;
        Impact i;
        if (t.collision.rayon(x.p + V3{0, 0.4f, 0}, HAUT * -1.f, 1.2f, i)) p.pos.y = i.point.y;      // sous la table et l'assise
        jouer(p, m.assis[size_t(tirer(int(m.assis.size())))].a, 0.9f + 0.2f * tirer());
        if (std::getenv("ASSIS")) std::printf("ASSIS %d siege %.2f %.2f %.2f sol %.2f\n", int(k), x.p.x, x.p.y, x.p.z, p.pos.y);
        p.actif = true;
        x.par = libre;
        assis++;
    }
}

void Foule::naitre(Passant& p, const Terrain& t) {
    const int prets = passants_prets_.load(std::memory_order_acquire);
    if (!prets) return;
    std::shared_ptr<const Voies> r;
    int voie = 0;
    float s = 0;
    for (int essai = peuplement_ > 0 ? 30 : 5; essai-- > 0;) {
        if (!choisir_voie(t, true, r, voie, s)) return;
        const Voie& w = r->trottoirs[size_t(voie)];
        V3 dir, c = point(w, s, dir);
        bool visible;
        if (!endroit_permis(c, visible)) continue;
        bool pris = false;
        for (const Passant& q : gens_) pris = pris || (q.actif && loin_au_sol(q.pos, c) < 3);
        if (pris) continue;
        const int k = int(s / TRONCON);
        const float s0 = float(k) * TRONCON, s1 = std::min(w.longueur, s0 + TRONCON);
        if (s1 - s0 < 0.1f) continue;
        const uint8_t libre = couloirs(t, w, s0, s1);
        if (!libre) continue;
        int choix = tirer(COULOIRS);
        while (!libre_en(libre, choix)) choix = (choix + 1) % COULOIRS;

        habiller(p, tirer(prets));
        const ModelePassant& m = modeles_[size_t(p.modele)];
        p.marche = m.marches[size_t(tirer(int(m.marches.size())))];
        p.course = m.courses[size_t(tirer(int(m.courses.size())))];
        p.allure = 0.92f + 0.2f * tirer();
        p.reseau = r;
        p.voie = voie;
        p.s = s;
        p.troncon = k;
        p.libre = p.devant = libre;
        p.couloir = choix;
        p.cote = ecart_couloir(choix);
        p.sens = tirer() < 0.5f ? 1 : -1;
        // Plutôt vers le joueur : avec peu de monde, les rues proches restent peuplées.
        if (peuplement_ <= 0 && tirer() < 0.8f) p.sens = scal(dir, plat(joueur_ - c)) > 0 ? 1 : -1;
        regarder_devant(p, t);
        p.avant = unite(plat(dir)) * float(p.sens);
        p.pos = c + droite_de(dir) * p.cote - V3{0, 1, 0};
        Impact i;
        if (t.collision.rayon(p.pos + V3{0, 1.6f, 0}, HAUT * -1.f, 2.5f, i)) p.pos.y = i.point.y;
        p.curieux = 3;
        if (tirer() < 0.18f && !m.attentes.empty()) { p.conduite = PAUSE; p.reste = 6 + 20 * tirer(); jouer(p, m.attentes[size_t(tirer(int(m.attentes.size())))].a, 1); }
        else { jouer(p, p.marche.a, p.allure); p.vitesse = p.marche.vitesse * p.allure; }
        p.actif = true;
        return;
    }
}

void Foule::effrayer(V3 centre, float rayon, const Terrain& t) {
    for (Passant& p : gens_) {
        if (!p.actif || p.conduite == ASSIS || loin_au_sol(p.pos, centre) > rayon || std::fabs(p.pos.y - centre.y) > 6) continue;
        p.conduite = FUITE;
        p.reste = 5 + 4 * tirer();
        p.sourd = 1;
        if (p.coin.empty() && scal(p.avant, p.pos - centre) < 0) { p.sens = -p.sens; regarder_devant(p, t); }   // tourner le dos au danger
        jouer(p, p.course.a, 1);
    }
}

// Au bout d'une voie : passer au trottoir voisin par le coin de l'immeuble, sinon faire demi-tour. Personne ne traverse la rue.
void Foule::tourner_au_coin(Passant& p, const Terrain& t) {
    const std::shared_ptr<const Voies> ici = p.reseau;
    const Voie& w = ici->trottoirs[size_t(p.voie)];
    struct Choix { std::shared_ptr<const Voies> r; int voie, sens; float d; };
    std::vector<Choix> choix;
    autour(t, ici, p.sens > 0 ? w.vers : w.depuis, [&](const std::shared_ptr<const Voies>& r, int c) {
        for (size_t i = 0; i < r->trottoirs.size(); i++) {
            const Voie& q = r->trottoirs[i];
            if ((q.depuis != c && q.vers != c) || (r == ici && int(i) == p.voie)) continue;
            const int sens = q.depuis == c ? 1 : -1;
            const float d = loin_au_sol(sens > 0 ? q.points.front() : q.points.back(), p.pos);
            // Loin du joueur, plutôt le trottoir qui s'en rapproche.
            const float reste = loin_au_sol(sens > 0 ? q.points.back() : q.points.front(), joueur_);
            if (d < 14) choix.push_back({r, int(i), sens, d + 3 * tirer() + (reste > 45 ? reste * 0.15f : 0.f)});
        }
    });
    std::sort(choix.begin(), choix.end(), [](const Choix& a, const Choix& b) { return a.d < b.d; });
    for (const Choix& c : choix) {
        const Voie& q = c.r->trottoirs[size_t(c.voie)];
        const float s0 = c.sens > 0 ? 0 : q.longueur;
        V3 dir;
        const V3 debut = point(q, s0, dir);
        Impact i;
        const V3 milieu = (debut + p.pos) * 0.5f;                    // la rue nous sépare : inutile d'aller plus loin
        if (!t.collision.rayon({milieu.x, p.pos.y + 0.6f, milieu.z}, HAUT * -1.f, 0.75f, i)) continue;
        const uint8_t libre = couloirs(t, q, s0, borner(s0 + float(c.sens) * TRONCON, 0, q.longueur));
        for (int k : {3, 2, 4, 1, 5}) {
            if (!libre_en(libre, k)) continue;
            V3 but = debut + droite_de(dir) * ecart_couloir(k);
            but.y = p.pos.y;
            if (!passage(t, p.pos, but)) continue;
            p.coin = {p.pos, but};
            p.s_coin = 0;
            p.reseau_suivant = c.r;
            p.voie_suivante = c.voie;
            p.sens_suivant = c.sens;
            p.couloir_suivant = k;
            return;
        }
    }
    p.sens = -p.sens;
    regarder_devant(p, t);
}

void Foule::entrer(Passant& p, const Terrain& t) {
    p.coin.clear();
    p.reseau = std::move(p.reseau_suivant);
    p.reseau_suivant = nullptr;
    p.voie = p.voie_suivante;
    p.sens = p.sens_suivant;
    p.couloir = p.couloir_suivant;
    p.cote = ecart_couloir(p.couloir);
    const Voie& w = p.reseau->trottoirs[size_t(p.voie)];
    p.s = p.sens > 0 ? 0 : w.longueur;
    p.troncon = std::min(int(p.s / TRONCON), std::max(0, int(std::ceil(w.longueur / TRONCON)) - 1));
    p.libre = couloirs(t, w, float(p.troncon) * TRONCON, std::min(w.longueur, float(p.troncon + 1) * TRONCON));
    regarder_devant(p, t);
}

void Foule::avancer(Passant& p, int rang, const Terrain& t, float dt) {
    const ModelePassant& m = modeles_[size_t(p.modele)];
    p.reste -= dt;
    p.sourd = std::max(0.f, p.sourd - dt);
    p.curieux = std::max(0.f, p.curieux - dt);
    const float distance = loin_au_sol(p.pos, joueur_);
    if (p.conduite != MARCHE && p.reste <= 0) { p.conduite = MARCHE; p.curieux = 25; }
    if (p.conduite == MARCHE && p.curieux <= 0 && distance < 9 && std::fabs(joueur_.y - p.pos.y) < 12) {
        p.curieux = 25;
        if (tirer() < 0.35f && !m.saluts.empty()) {                  // il a reconnu Spider-Man
            p.conduite = SALUT;
            p.reste = 2.2f + 2.5f * tirer();
            jouer(p, m.saluts[joueur_.y - p.pos.y > 3 ? 0 : size_t(tirer(int(m.saluts.size())))].a, 1);
        }
    }
    float voulue = p.conduite == MARCHE ? p.marche.vitesse * p.allure : p.conduite == FUITE ? p.course.vitesse : 0;
    if (p.conduite == MARCHE) jouer(p, p.marche.a, p.allure);

    // Quelqu'un devant : changer de couloir, ralentir, attendre, et au pire passer quand même.
    if (voulue > 0 && p.sourd <= 0) {
        const V3 droite = droite_de(p.avant);
        bool gene = false;
        float ou = 0;
        auto regarder = [&](V3 q, float large) {
            const V3 e = q - p.pos;
            const float devant = scal(e, p.avant), cote = scal(e, droite);
            if (std::fabs(e.y) < 1.6f && devant > 0.05f && devant < 1.4f + large && std::fabs(cote) < 0.4f + large) { gene = true; ou = cote; }
        };
        for (size_t k = 0; k < gens_.size(); k++) if (int(k) != rang && gens_[k].actif) regarder(gens_[k].pos, 0.2f);
        regarder(joueur_, 0.35f);
        if (gene) {
            const bool en_place = std::fabs(p.cote - ecart_couloir(p.couloir)) < 0.15f;
            bool devie = !en_place;
            if (p.coin.empty() && en_place)
                for (int k : {ou > 0 ? -1 : 1, ou > 0 ? 1 : -1}) {
                    const int c = p.couloir + k * p.sens;
                    if (libre_en(p.libre & p.devant, c)) { p.couloir = c; devie = true; break; }
                }
            voulue *= devie ? 0.75f : 0.f;
            p.patience += dt;
            if (p.patience > 2) { p.sourd = 2; p.patience = 0; }
        } else p.patience = 0;
    }
    if (voulue < 0.05f && (p.conduite == MARCHE || p.conduite == FUITE) && !m.attentes.empty()) jouer(p, m.attentes[0].a, 1);
    p.vitesse += borner(voulue - p.vitesse, -8 * dt, 5 * dt);
    float pas = p.vitesse * dt;
    const V3 avant_pos = p.pos;
    V3 dir = p.avant;

    if (!p.coin.empty()) {
        const V3 d = plat(p.coin[1] - p.coin[0]);
        const float l = std::sqrt(scal(d, d));
        p.s_coin += pas;
        if (l > 1e-3f) dir = d * (1 / l);
        const V3 q = p.coin[0] + d * (l > 1e-3f ? std::min(1.f, p.s_coin / l) : 1.f);
        p.pos.x = q.x; p.pos.z = q.z;
        if (p.s_coin >= l) entrer(p, t);
    } else {
        const Voie& w = p.reseau->trottoirs[size_t(p.voie)];
        const float but = ecart_couloir(p.couloir);
        if (voulue > 0) p.cote += borner(but - p.cote, -0.9f * dt, 0.9f * dt);
        const float s2 = p.s + pas * float(p.sens);
        const int k = int(std::floor(s2 / TRONCON));
        if (s2 <= 0 || s2 >= w.longueur) {
            p.s = borner(s2, 0, w.longueur);
            tourner_au_coin(p, t);
        } else if (k != p.troncon) {
            if (!libre_en(p.devant, p.couloir)) {                    // bouché devant : le couloir ouvert le plus proche
                int choix = -1;
                for (int e = 1; e < COULOIRS && choix < 0; e++)
                    for (int c : {p.couloir - e, p.couloir + e}) {
                        bool atteint = libre_en(p.devant, c) && choix < 0;
                        for (int x = std::min(c, p.couloir); x <= std::max(c, p.couloir) && atteint; x++) atteint = libre_en(p.libre, x) || x == p.couloir;
                        if (atteint) choix = c;
                    }
                if (choix >= 0) p.couloir = choix;
                else { p.sens = -p.sens; regarder_devant(p, t); }
            } else if (std::fabs(but - p.cote) < 0.12f) {
                p.s = s2;
                p.troncon = k;
                p.libre = p.devant;
                regarder_devant(p, t);
            }                              // sinon : finir de se décaler avant d'avancer
        } else p.s = s2;
        if (p.coin.empty()) {
            V3 axe;
            const V3 c = point(w, p.s, axe);
            const V3 q = c + droite_de(axe) * p.cote;
            p.pos.x = q.x; p.pos.z = q.z;
            dir = axe * float(p.sens);
        }
    }
    const V3 fait = plat(p.pos - avant_pos);
    if (scal(fait, fait) > 1e-8f) dir = unite(fait);
    if (p.conduite == SALUT) { const V3 d = plat(joueur_ - p.pos); if (scal(d, d) > 0.01f) dir = unite(d); }
    const V3 vers = p.avant + (unite(plat(dir)) - p.avant) * (1 - std::exp(-dt * 7));
    p.avant = scal(plat(vers), plat(vers)) > 0.02f ? unite(plat(vers)) : droite_de(p.avant);   // demi-tour : passer par le côté
    // La hauteur suit le sol, relue de temps en temps : les trottoirs sont plats.
    if ((image_ + unsigned(rang)) % 4 == 0) {
        Impact i;
        if (t.collision.rayon(p.pos + V3{0, 0.7f, 0}, HAUT * -1.f, 1.4f, i)) p.pos.y = i.point.y;
    }
}

// Pose et habille un passant. Loin, une image sur deux ou trois ; hors de vue, jamais.
void Foule::poser(Passant& p, int rang, float dt) {
    const ModelePassant& m = modeles_[size_t(p.modele)];
    if (!p.anim) return;
    p.temps += dt * p.cadence;
    p.fondu = std::max(0.f, p.fondu - dt);
    if (p.anim->duree > 0) p.temps = std::fmod(p.temps, p.anim->duree);
    if (!voit(p.pos)) { p.attente_pose = 0; return; }
    const V3 e = p.pos - oeil_;
    const float d = std::sqrt(scal(e, e));
    if (cachee && d > 8) {
        Boite b;
        b.ajouter(p.pos - V3{1, 0, 1}); b.ajouter(p.pos + V3{1, 2.2f, 1});
        if (cachee(b)) { p.attente_pose = 0; return; }
    }
    if (--p.attente_pose > 0) return;
    p.attente_pose = d < 16 ? 1 : d < 40 ? 2 : d < 75 ? 3 : 4;
    if (d >= 16 && p.version % 5 == 0) p.attente_pose += rang % 2;   // répartir le travail entre les images
    p.anim->echantillon(m.p.squelette, p.temps, true, p.trame.data());
    if (p.fondu > 0) m.p.squelette.melanger(p.depart.data(), p.trame.data(), 1 - p.fondu / 0.25f, p.trame.data());
    // Sommets dans le repère du passant : la matrice de l'objet le fait avancer entre deux poses.
    Lumiere l = lumiere;
    l.soleil = {scal(lumiere.soleil, droite_de(p.avant)), lumiere.soleil.y, scal(lumiere.soleil, p.avant)};
    l.direct = l.direct * 0.85f;
    l.ambiant = l.ambiant * 0.85f;
    m.p.habiller(p.trame.data(), M4(), l, p.corps);
    p.version++;
    etat.animes++;
}

// ------------------------------------------------------------------ voitures

V3 Foule::sur_route(const Voiture& v, float s, V3* dir, float* limite) {
    const auto& r = v.route;
    size_t i = 0;
    while (i + 2 < r.size() && r[i + 1].s < s) i++;
    const V3 d = r[i + 1].p - r[i].p;
    const float l = std::max(1e-3f, r[i + 1].s - r[i].s);
    if (dir) *dir = d * (1 / l);
    if (limite) *limite = r[i + 1].limite;
    return r[i].p + d * ((s - r[i].s) / l);
}

// Pose la suite du trajet sur la chaussée. Un point tous les 6 m au plus.
void Foule::ajouter_a_la_route(Voiture& v, const std::vector<V3>& pts, float limite, const Terrain& t) {
    for (size_t i = 0; i + 1 < pts.size(); i++) {
        const V3 d = pts[i + 1] - pts[i];
        const float l = std::sqrt(scal(d, d));
        if (l < 0.05f) continue;
        const int n = std::max(1, int(std::ceil(l / 6)));
        for (int k = v.route.empty() ? 0 : 1; k <= n; k++) {
            V3 p = pts[i] + d * (float(k) / float(n));
            const float attendu = p.y - 1.2f;
            Impact im;
            p.y = t.collision.rayon(p + V3{0, 0.3f, 0}, HAUT * -1.f, 2.5f, im) && std::fabs(im.point.y - attendu) < 0.6f ? im.point.y : attendu;
            float s = 0;
            if (!v.route.empty()) {
                const V3 e = p - v.route.back().p;
                const float x = std::sqrt(scal(e, e));
                if (x < 0.05f) continue;
                s = v.route.back().s + x;
            }
            v.route.push_back({p, s, limite});
        }
    }
}

void Foule::prolonger(Voiture& v, const Terrain& t) {
    const Voie& w = v.reseau->routes[size_t(v.voie)];
    const V3 a = w.points.back(), da = unite(plat(a - w.points[w.points.size() - 2])), droite = droite_de(da);
    struct Choix { std::shared_ptr<const Voies> r; int voie; float poids; };
    std::vector<Choix> choix;
    float total = 0;
    autour(t, v.reseau, w.vers, [&](const std::shared_ptr<const Voies>& r, int c) {
        for (size_t i = 0; i < r->routes.size(); i++) {
            const Voie& q = r->routes[i];
            if (q.depuis != c) continue;
            const V3 e = plat(q.points[0] - a), db = unite(plat(q.points[1] - q.points[0]));
            const float tout_droit = scal(da, db), cote = std::fabs(scal(e, droite)), devant = scal(e, da), l = std::sqrt(scal(e, e));
            if (tout_droit < -0.3f || l > 60 || devant < -3) continue;
            float poids;
            if (tout_droit > 0.75f) poids = cote < 1.5f ? 6 : cote < 6 ? 0.6f : 0.05f;       // rester dans sa file
            else if (scal(db, droite) > 0) poids = l < 16 ? 2.f : 0.2f;                       // à droite : au plus court
            else poids = 0.8f;
            if (loin_au_sol(q.points.back(), joueur_) < 60) poids *= 3;                       // les voitures tournent autour du joueur
            choix.push_back({r, int(i), poids});
            total += poids;
        }
    });
    if (choix.empty()) { v.arret_suivant = IMPASSE; v.essai = 1; return; }
    float x = tirer() * total;
    size_t k = 0;
    while (k + 1 < choix.size() && (x -= choix[k].poids) > 0) k++;
    const Choix& c = choix[k];
    const Voie& q = c.r->routes[size_t(c.voie)];
    const V3 b = q.points[0], db = unite(plat(q.points[1] - b));
    const float l = loin_au_sol(a, b);
    const bool courbe = scal(da, db) < 0.95f || std::fabs(scal(plat(b - a), droite)) > 0.6f;
    std::vector<V3> pts = {a};
    if (courbe) {
        const V3 c1 = a + da * (l * 0.4f), c2 = b - db * (l * 0.4f);
        for (int i = 1; i < 8; i++) {
            const float u = float(i) / 8, n = 1 - u;
            pts.push_back(a * (n * n * n) + c1 * (3 * n * n * u) + c2 * (3 * n * u * u) + b * (u * u * u));
        }
    }
    pts.push_back(b);
    ajouter_a_la_route(v, pts, scal(da, db) < 0.75f ? 5.f : 9.f, t);
    ajouter_a_la_route(v, q.points, 99, t);
    v.arret_suivant = v.route.back().s;
    v.reseau_suivant = c.r;
    v.voie_suivante = c.voie;
}

// Feux : chaque axe passe huit secondes, avec deux secondes de dégagement. Un carrefour où une seule rue arrive reste vert.
bool Foule::feu_vert(const Voiture& v, const Terrain& t, float marge) const {
    bool axe[2] = {false, false};
    int mien = 0;
    unsigned cle = 0;
    autour(t, v.reseau, v.reseau->routes[size_t(v.voie)].vers, [&](const std::shared_ptr<const Voies>& r, int c) {
        const Carrefour& k = r->carrefours[size_t(c)];
        if (r == v.reseau) {
            cle = k.bord ? k.bord : unsigned(c) * 37u;
            if (!k.bord) for (char x : r->quartier) cle = cle * 31u + unsigned(x);
        }
        for (int s = 0; s < 4; s++)
            for (int n : k.cotes[s].arrivees) {
                if (n >= 0) continue;
                axe[s % 2] = true;
                if (r == v.reseau && -n - 1 == v.voie) mien = s % 2;
            }
    });
    if (!axe[0] || !axe[1]) return true;
    const float f = std::fmod(horloge_ + float(cle % 20u), 20.f), debut = mien ? 10.f : 0.f;
    return f >= debut && f < debut + 8 - marge;
}

void Foule::naitre(Voiture& v, const Terrain& t) {
    if (!voitures_pretes_.load(std::memory_order_acquire)) return;
    std::shared_ptr<const Voies> r;
    int voie = 0;
    float s = 0;
    for (int essai = peuplement_ > 0 ? 30 : 5; essai-- > 0;) {
        if (!choisir_voie(t, false, r, voie, s)) return;
        const Voie& w = r->routes[size_t(voie)];
        if (w.longueur < 14) continue;
        s = borner(s, 6, w.longueur - 5);
        V3 dir, c = point(w, s, dir);
        bool visible;
        if (!endroit_permis(c, visible)) continue;
        if (peuplement_ <= 0 && scal(dir, plat(joueur_ - c)) < 0 && tirer() < 0.75f) continue;   // plutôt vers le joueur
        bool pris = false;
        for (const Voiture& q : autos_vivantes_) pris = pris || (&q != &v && q.actif && loin_au_sol(q.av, c) < 14);
        if (pris) continue;
        const unsigned vu = v.modele_vu, version = v.version;
        v = Voiture();
        v.modele_vu = vu + 1;
        v.version = version;
        int total = 0;
        for (const ModeleVoiture& m : autos_) total += m.poids;
        int x = tirer(total);
        while (x >= autos_[size_t(v.modele)].poids) x -= autos_[size_t(v.modele)].poids, v.modele++;
        const ModeleVoiture& m = autos_[size_t(v.modele)];
        v.lots = m.lots;
        v.essieu = m.essieu;
        const float* teinte = COULEURS[tirer(NB_COULEURS)];
        for (int k = 0; k < 3; k++) v.couleur[k] = teinte[k];
        v.reseau = r;
        v.voie = voie;
        v.croisiere = 8 + 3.5f * tirer();
        ajouter_a_la_route(v, w.points, 99, t);
        if (v.route.size() < 2) continue;
        v.arret = v.route.back().s;
        v.s = std::min(s, v.arret - 1);
        v.v = v.croisiere * 0.8f;
        v.av = sur_route(v, v.s, &v.dir);
        v.ar = v.av - v.dir * (m.avant - m.arriere);
        peindre(v);
        v.actif = true;
        return;
    }
}

void Foule::avancer(Voiture& v, int rang, const Terrain& t, float dt) {
    const ModeleVoiture& m = autos_[size_t(v.modele)];
    const float reste = v.arret - v.s;
    v.passe = std::max(0.f, v.passe - dt);
    v.essai -= dt;
    if (reste < 35 && (v.arret_suivant < 0 || (v.arret_suivant == IMPASSE && v.essai <= 0))) prolonger(v, t);

    float permise = v.croisiere;
    auto s_arreter = [&](float d) { permise = std::min(permise, d <= 0 ? 0.f : std::sqrt(2 * FREIN * d)); };
    // Le feu, sauf s'il est trop tard pour freiner. Au bout du réseau chargé, on s'arrête.
    bool au_feu = false;
    if (v.arret_suivant == IMPASSE) s_arreter(reste - AVANCEE);
    else if (reste > 0.2f && reste < 45 && (reste - AVANCEE > v.v * v.v / 14 || v.v < 3) && !feu_vert(v, t, 0)) { s_arreter(reste - AVANCEE); au_feu = reste < 12; }

    // Ce qu'il y a sur le trajet : virages, autres voitures, Spider-Man.
    const float vue = 8 + v.v * v.v / (2 * FREIN);
    bool gene = false;
    for (float d = 0; d < vue; d += 1.4f) {
        float limite;
        const float s = std::min(v.s + AVANCEE + d, v.route.back().s);
        const V3 p = sur_route(v, s, nullptr, &limite);
        if (limite < permise) permise = std::min(permise, std::sqrt(limite * limite + 2 * FREIN * std::max(0.f, d - 2)));
        bool prise = false;
        for (size_t k = 0; k < autos_vivantes_.size() && !prise; k++) {
            const Voiture& q = autos_vivantes_[k];
            if (int(k) == rang || !q.actif || (v.passe > 0 && scal(q.dir, v.dir) < 0.7f)) continue;
            const ModeleVoiture& n = autos_[size_t(q.modele)];
            const V3 e = p - (q.av + q.ar) * 0.5f;
            const float le = scal(e, q.dir), la = scal(e, droite_de(q.dir));
            // Une voiture qui suit la nôtre, ou que l'on croise, ne gêne pas.
            prise = le > n.z0 - 0.4f && le < n.z1 + 0.4f && std::fabs(la) < n.demi_largeur + 1.1f && scal(q.av - v.av, v.dir) > 0 &&
                    !(scal(q.dir, v.dir) < -0.7f && std::fabs(la) > n.demi_largeur + 0.2f);
        }
        for (const Bloc& b : obstacles) {
            const V3 e = p - b.centre;
            prise = prise || (std::fabs(e.y) < 3 && std::fabs(scal(e, b.avant)) < b.demi_longueur + 0.4f && std::fabs(scal(e, droite_de(b.avant))) < b.demi_largeur + 1.1f && scal(b.centre - v.av, v.dir) > 0);
        }
        const float dy = joueur_.y - p.y;
        const bool heros = loin_au_sol(p, joueur_) < 1.9f && dy > -1 && dy < 0.9f;
        if (prise || heros) { s_arreter(d - (heros ? 1.6f : 0.8f)); gene = true; break; }
    }
    v.v = std::max(0.f, v.v + borner(permise - v.v, -(gene ? 11.f : 7.f) * dt, 2.8f * dt));
    v.bloque = v.v < 0.2f && !au_feu ? v.bloque + dt : 0;
    if (v.bloque > 9) { v.passe = 4; v.bloque = 0; }                 // deux voitures s'attendent : la première passe

    v.s = std::min(v.s + v.v * dt, v.route.back().s);
    v.av = sur_route(v, v.s);
    // L'essieu arrière est tiré par l'avant : la voiture coupe un peu les virages, comme une vraie.
    V3 d = v.av - v.ar;
    if (scal(d, d) < 1e-6f) d = v.dir;
    v.dir = unite(d);
    v.ar = v.av - v.dir * (m.avant - m.arriere);
    v.roue = std::fmod(v.roue + v.v * dt / m.rayon, 6.2831853f);
    if (v.s >= v.arret && v.arret_suivant > 0 && v.arret_suivant != IMPASSE) {
        v.reseau = std::move(v.reseau_suivant);
        v.reseau_suivant = nullptr;
        v.voie = v.voie_suivante;
        v.arret = v.arret_suivant;
        v.arret_suivant = -1;
        size_t k = 0;                      // oublier la route déjà faite, et repartir de zéro
        while (k + 2 < v.route.size() && v.route[k + 1].s < v.s) k++;
        v.route.erase(v.route.begin(), v.route.begin() + long(k));
        const float zero = v.route[0].s;
        for (Voiture::Point& q : v.route) q.s -= zero;
        v.s -= zero; v.arret -= zero;
    }
    if (scal(v.dir, v.dir_peinte) < 0.96f) peindre(v);
}

// Éclairage et couleur, calculés pour l'orientation du moment : à refaire seulement dans les virages.
void Foule::peindre(Voiture& v) {
    const ModeleVoiture& m = autos_[size_t(v.modele)];
    const M4 r = repere(unite(plat(v.dir)), HAUT, {});
    const V3 soleil = unite(lumiere.soleil);
    for (size_t k = 0; k < v.lots.size(); k++)
        for (size_t i = 0; i < v.lots[k].sommets.size(); i++) {
            const float d = std::max(0.f, scal(r.direction(m.normales[k][i]), soleil));
            const float e[3] = {lumiere.ambiant.x + lumiere.direct.x * d, lumiere.ambiant.y + lumiere.direct.y * d, lumiere.ambiant.z + lumiere.direct.z * d};
            for (int c = 0; c < 3; c++)
                v.lots[k].sommets[i].c[c] = uint8_t(std::min(255.f, float(m.lots[k].sommets[i].c[c]) * e[c] * (m.teinte[k][i] ? v.couleur[c] : 1.f)));
        }
    v.dir_peinte = v.dir;
    v.version++;
}

// ------------------------------------------------------------------ une image

void Foule::vider() {
    for (Passant& p : gens_) p.actif = false;
    for (Voiture& v : autos_vivantes_) v.actif = false;
    for (Objet& o : objets_) o.lots = nullptr;    // plus rien à montrer avant la prochaine image
    ombres_.clear();
    etat = Etat();
    premier_ = true;
}

void Foule::degager(V3 centre, float rayon, bool passants_aussi) {
    for (Voiture& v : autos_vivantes_) if (loin_au_sol(v.av, centre) < rayon) v.actif = false;
    if (passants_aussi) for (Passant& p : gens_) if (loin_au_sol(p.pos, centre) < rayon) p.actif = false;
}

void Foule::avancer(V3 joueur, V3 oeil, float cap, Terrain& t, float dt) {
    dt = borner(dt, 0, 0.1f);
    const V3 bond = joueur - joueur_;
    const bool saute = premier_ || scal(bond, bond) > 60 * 60;       // nouveau lieu : repeupler tout de suite
    if (saute) { vider(); premier_ = false; peuplement_ = 1.5f; chute_ = 0; }
    else if (dt > 0) {
        const float vy = bond.y / dt;
        if (chute_ < -13 && vy > -2) effrayer(joueur, 11, t);           // il vient de se poser lourdement
        chute_ = vy;
    }
    // Un script vient de poser une voiture là où passait la circulation : celle-ci s'en va, elles ne se traversent pas.
    for (Voiture& v : autos_vivantes_) if (v.actif) for (const Bloc& b : obstacles) {
        const V3 e = (v.av + v.ar) * 0.5f - b.centre;
        if (std::fabs(e.y) < 3 && std::fabs(scal(e, b.avant)) < b.demi_longueur + 1.2f && std::fabs(scal(e, droite_de(b.avant))) < b.demi_largeur + 0.7f) { v.actif = false; break; }
    }
    joueur_ = joueur;
    oeil_ = oeil;
    regard_ = {std::sin(cap), 0, std::cos(cap)};
    horloge_ = std::fmod(horloge_ + dt, 3600.f);
    image_++;
    etat.animes = 0;

    // Le délai de peuplement ne court que si une rue est chargée.
    bool rue = false;
    for (auto& q : t.voies) rue = rue || q.second;
    if (rue && passants_prets_.load(std::memory_order_acquire) && voitures_pretes_.load(std::memory_order_acquire)) peuplement_ = std::max(0.f, peuplement_ - dt);

    passants = std::min(std::max(passants, 0), PASSANTS_MAX);
    voitures = std::min(std::max(voitures, 0), VOITURES_MAX);
    if (gens_.size() < size_t(passants)) gens_.resize(size_t(passants));
    if (autos_vivantes_.size() < size_t(voitures)) autos_vivantes_.resize(size_t(voitures));
    auto a_oublier = [&](V3 p) { const float d = loin_au_sol(p, joueur_); return d > oubli || (d > pres + 25 && !voit(p)); };
    asseoir(t);
    int naissances = peuplement_ > 0 ? 4 : 1;                        // peu à la fois : chaque essai interroge le sol
    for (size_t i = 0; i < gens_.size(); i++) {
        Passant& p = gens_[i];
        if (p.actif && ((p.conduite != ASSIS && a_oublier(p.pos)) || i >= size_t(passants))) p.actif = false;
        if (!p.actif && i < size_t(passants) && rue && naissances > 0) { naissances--; naitre(p, t); }
        if (!p.actif) continue;
        if (p.conduite != ASSIS) avancer(p, int(i), t, dt);
        poser(p, int(i), dt);
    }
    naissances = peuplement_ > 0 ? 4 : 1;
    for (size_t i = 0; i < autos_vivantes_.size(); i++) {
        Voiture& v = autos_vivantes_[i];
        if (v.actif && (a_oublier(v.av) || i >= size_t(voitures) || (v.arret_suivant == IMPASSE && v.v < 0.2f && !voit(v.av)))) v.actif = false;
        if (!v.actif && i < size_t(voitures) && rue && naissances > 0) { naissances--; naitre(v, t); }
        if (v.actif) avancer(v, int(i), t, dt);
    }
    publier(t);
}

void Foule::publier(Terrain& t) {
    const size_t n = gens_.size() + autos_vivantes_.size() * 3;
    if (objets_.size() != n) {
        objets_.assign(n, Objet());
        size_t k = 0;
        for (size_t i = 0; i < gens_.size(); i++) objets_[k++].nom = "PASSANT" + std::to_string(i);
        for (size_t i = 0; i < autos_vivantes_.size(); i++)
            for (const char* s : {"", "A", "B"}) objets_[k++].nom = "VOITURE" + std::to_string(i) + s;
    }
    ombres_.clear();
    t.mobiles.liste.clear();
    etat.passants = etat.voitures = etat.en_fuite = 0;
    auto boite = [](V3 c, float r, float h) { Boite b; b.ajouter(c - V3{r, 0.3f, r}); b.ajouter(c + V3{r, h, r}); return b; };
    size_t k = 0;
    for (const Passant& p : gens_) {
        Objet& o = objets_[k++];
        o.lots = nullptr;
        if (!p.actif) continue;
        const ModelePassant& m = modeles_[size_t(p.modele)];
        float bassin = 1;                  // hauteur du bassin au-dessus du sol : dans la trame
        for (const Squelette::Groupe& g : m.p.squelette.groupes) if (g.codec == Squelette::REEL1 && g.nombre && size_t(g.decalage) < p.trame.size()) bassin = p.trame[size_t(g.decalage)];
        o.lots = &p.corps.lots;
        o.images = &m.p.images;
        o.place = repere(p.avant, HAUT, p.pos + V3{0, bassin, 0});
        o.boite = boite(p.pos, 1.2f, 2.3f);
        o.modele = p.modele_vu;
        o.version = p.version;
        etat.passants++;
        etat.en_fuite += p.conduite == FUITE;
        if (loin_au_sol(p.pos, oeil_) < 50) ombres_.push_back({p.pos + V3{0, 0.04f, 0}, 0.55f, 120, {}});
    }
    for (const Voiture& v : autos_vivantes_) {
        Objet* o = &objets_[k];
        k += 3;
        for (int i = 0; i < 3; i++) o[i].lots = nullptr;
        if (!v.actif) continue;
        const ModeleVoiture& m = autos_[size_t(v.modele)];
        const V3 c = (v.av + v.ar) * 0.5f;
        const M4 place = repere(v.dir, HAUT, c);
        o[0].lots = &v.lots;
        o[0].place = place;
        o[0].boite = boite(c, 4.6f, m.toit + 1);
        o[0].version = v.version;
        for (int i = 1; i < 3; i++) {
            M4 r;
            const float co = std::cos(v.roue), si = std::sin(v.roue);
            r.m[1][1] = co; r.m[1][2] = si; r.m[2][1] = -si; r.m[2][2] = co;
            r.m[3][1] = m.rayon; r.m[3][2] = i == 1 ? m.avant : m.arriere;
            o[i].lots = &v.essieu;
            o[i].place = r * place;
            o[i].boite = boite(c, 3.6f, 1);
            o[i].version = 1;
        }
        for (int i = 0; i < 3; i++) { o[i].images = &images_autos_; o[i].modele = v.modele_vu; }
        etat.voitures++;
        const float demi = (m.z1 - m.z0) / 2;
        if (loin_au_sol(c, oeil_) < 90)
            ombres_.push_back({c + v.dir * ((m.z0 + m.z1) / 2) + V3{0, 0.05f, 0}, m.demi_largeur + 0.4f, 135, v.dir * std::max(0.1f, demi - 1.1f)});
        if (loin_au_sol(c, joueur_) < 25) {
            Bloc b;
            b.avant = unite(plat(v.dir));
            b.vitesse = v.dir * v.v;
            b.demi_largeur = m.demi_largeur - 0.08f;                 // sans les rétroviseurs
            b.centre = c + v.dir * ((m.z0 + m.z1) / 2);
            b.demi_longueur = demi;
            b.hauteur = m.capot;
            t.mobiles.liste.push_back(b);
            b.centre = c + v.dir * ((m.cabine0 + m.cabine1) / 2);
            b.demi_longueur = (m.cabine1 - m.cabine0) / 2;
            b.hauteur = m.toit;
            if (m.toit > m.capot + 0.05f) t.mobiles.liste.push_back(b);
        }
    }
}

std::vector<Foule::Individu> Foule::liste_passants() const {
    std::vector<Individu> l;
    for (const Passant& p : gens_) if (p.actif) l.push_back({p.pos, p.avant, p.vitesse, p.conduite == FUITE, p.conduite == PAUSE || p.conduite == SALUT});
    return l;
}

std::vector<Foule::Individu> Foule::liste_voitures() const {
    std::vector<Individu> l;
    for (const Voiture& v : autos_vivantes_) if (v.actif) l.push_back({(v.av + v.ar) * 0.5f, v.dir, v.v, false, v.v < 0.2f});
    return l;
}

size_t Foule::octets() const {
    size_t n = 0;
    auto lots = [&](const std::vector<Lot>& l) { for (const Lot& x : l) n += x.sommets.capacity() * sizeof(SommetRendu) + x.indices.capacity() * 2; };
    for (const Passant& p : gens_) { lots(p.corps.lots); n += (p.trame.capacity() + p.depart.capacity()) * 4 + p.corps.os.capacity() * sizeof(M4); }
    for (const Voiture& v : autos_vivantes_) { lots(v.lots); lots(v.essieu); n += v.route.capacity() * sizeof(Voiture::Point); }
    return n;
}

}  // namespace sm2
