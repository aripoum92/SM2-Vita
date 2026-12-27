#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#endif
#include "ciel.hpp"
#include <algorithm>

namespace sm2 {

namespace {

constexpr uint8_t R_LUMIERE = 0x1F, R_DEGRADE = 0x20;      // paquet GAME : « city.lit » et « city.grd » dans l'exécutable
constexpr uint32_t ENTITE = 0x7ACE5BAD;
constexpr int DEMI_HEURES = 48;
constexpr float LOIN_SOLEIL = 6500, LOIN_LUNE = 6756.86f;  // distances lues dans l'entité S_SUNMOON

V3 melanger(V3 a, V3 b, float k) { return a * (1 - k) + b * k; }
V3 positif(V3 a) { return {std::max(0.f, a.x), std::max(0.f, a.y), std::max(0.f, a.z)}; }
float moyenne(V3 a) { return (a.x + a.y + a.z) / 3; }

// Valeur d'une table à une heure donnée ; la table fait le tour du cadran.
V3 lire_heure(const std::vector<V3>& t, float heure) {
    if (t.empty()) return {};
    const float x = heure / 24 * float(t.size());
    const size_t i = size_t(x) % t.size();
    return melanger(t[i], t[(i + 1) % t.size()], x - std::floor(x));
}

// Monte de 0 à 1 entre a et b, redescend de c à d.
float palier(float x, float a, float b, float c, float d) {
    if (x <= a || x >= d) return 0;
    if (x < b) return (x - a) / (b - a);
    return x <= c ? 1 : (d - x) / (d - c);
}

// Place de l'étiquette d'un objet dans la liste des entités ; la taille de la liste s'il n'y est pas.
size_t trouver_entite(Vue v, const std::string& nom) {
    for (size_t p = 0; v.contient(p, 0x40); p += 4)
        if (v.u32(p) == ENTITE && v.texte(p + 0x10, 32) == nom) return p;
    return v.n;
}

V3 origine(Vue v, size_t matrice) { return {v.f32(matrice + 48), v.f32(matrice + 52), v.f32(matrice + 56)}; }

uint8_t octet(float x) { return uint8_t(std::min(255.f, std::max(0.f, x))); }
void teindre(SommetRendu& r, const Sommet& s, V3 e, float alpha) {
    r.c[0] = octet(s.c[0] * e.x); r.c[1] = octet(s.c[1] * e.y); r.c[2] = octet(s.c[2] * e.z);
    r.c[3] = octet(alpha);
}

}  // namespace

void Lumiere::eclairer(const Morceau& m, V3 normale, float hauteur, bool detail, float e[3]) const {
    const bool loin = m.programme == "smlowlodstreet" || m.programme == "smlowlodground";
    V3 k = eclat(m.normales ? unite(normale) : V3{0, 1, 0});
    if (m.normales) k = k + lueur(hauteur, !detail);
    else if (loin) k = k + sol_loin;
    else if (m.programme == "smstreet") k = k + sol * 0.75f + sol_loin * 0.25f;      // le jeu passe de l'un à l'autre selon la hauteur de la caméra
    else if (m.programme != "smroof" && m.programme != "smgrass") for (float* x : {&k.x, &k.y, &k.z}) *x = std::max(0.4f, *x * 0.55f);      // panneaux, arbres : leur vraie lumière n'est pas connue
    e[0] = std::min(2.f, std::max(0.f, k.x));
    e[1] = std::min(2.f, std::max(0.f, k.y));
    e[2] = std::min(2.f, std::max(0.f, k.z));
    if (loin) for (int c = 0; c < 3; c++) e[c] *= m.teinte[c];
}

Teinte::Nature Lumiere::nature(const Morceau& m, bool detail, bool fixe) {
    const bool loin = m.programme == "smlowlodstreet" || m.programme == "smlowlodground";
    return fixe ? Teinte::FIXE : m.normales ? (detail ? Teinte::MUR : Teinte::MUR_LOIN) : loin ? Teinte::SOL_LOIN : m.programme == "smstreet" ? Teinte::RUE :
           m.programme == "smroof" || m.programme == "smgrass" ? Teinte::TOIT : Teinte::PANNEAU;
}

Teinte Lumiere::teinte(const Morceau& m, Teinte::Nature nature, V3 normale, float hauteur) {
    Teinte t;
    t.nature = nature;
    const V3 n = m.normales ? unite(normale) : V3{0, 1, 0};
    for (int i = 0; i < 3; i++) t.n[i] = int8_t((&n.x)[i] * 16 + ((&n.x)[i] < 0 ? -0.5f : 0.5f));
    // La hauteur ne compte que pour les murs : ailleurs, une seule façon d'être éclairé.
    t.h = nature == Teinte::MUR || nature == Teinte::MUR_LOIN ? uint8_t(std::max(0.f, std::min(255.f, hauteur * 2))) : uint8_t(0);
    return t;
}

void Lumiere::eclats(const Teinte* t, size_t n, Eclat* e) const {
    V3 k;
    int normale = 1 << 30;
    for (size_t i = 0; i < n; i++) {
        const Teinte& q = t[i];
        const int cn = (q.n[0] & 255) << 16 | (q.n[1] & 255) << 8 | (q.n[2] & 255);
        if (cn != normale) { k = eclat(unite(V3{float(q.n[0]), float(q.n[1]), float(q.n[2])})); normale = cn; }
        V3 l = k;
        float fois = 256;
        switch (q.nature) {
        case Teinte::MUR: l = l + lueur(float(q.h) * 0.5f, false); break;
        case Teinte::MUR_LOIN: l = l + lueur(float(q.h) * 0.5f, true); break;
        case Teinte::SOL_LOIN: l = l + sol_loin; fois = 512; break;
        case Teinte::RUE: l = l + sol * 0.75f + sol_loin * 0.25f; break;       // le jeu passe de l'un à l'autre selon la hauteur de la caméra
        case Teinte::PANNEAU: for (float* x : {&l.x, &l.y, &l.z}) *x = std::max(0.4f, *x * 0.55f); break;
        case Teinte::FIXE: l = {soir, soir, soir}; break;                     // les lumières de la nuit, qui montent au crépuscule
        default: break;
        }
        for (int c = 0; c < 3; c++) e[i][c] = uint16_t(std::min(2.f, std::max(0.f, (&l.x)[c])) * fois);
        e[i][3] = 256;
    }
}

void Lumiere::peindre(const Brut* b, size_t n, const Eclat* e, uint8_t* p, size_t pas) {
    for (size_t i = 0; i < n; i++, p += pas) {
        const uint16_t* k = e[b[i].teinte];
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        uint32_t c;
        std::memcpy(&c, b[i].c, 4);
        const uint16x4_t v = vget_low_u16(vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(c))));
        const uint16x4_t r = vqshrn_n_u32(vmull_u16(v, vld1_u16(k)), 8);
        c = vget_lane_u32(vreinterpret_u32_u8(vqmovn_u16(vcombine_u16(r, r))), 0);
        std::memcpy(p, &c, 4);
#else
        for (int c = 0; c < 4; c++) { const uint32_t v = uint32_t(b[i].c[c]) * k[c] >> 8; p[c] = uint8_t(v > 255 ? 255 : v); }
#endif
    }
}

void Lumiere::peindre(const std::vector<Brut>& b, const std::vector<Teinte>& t, uint8_t* p, size_t pas) const {
    static thread_local std::vector<uint16_t> e;
    e.resize(t.size() * 4);
    Eclat* k = reinterpret_cast<Eclat*>(e.data());
    eclats(t.data(), t.size(), k);
    peindre(b.data(), b.size(), k, p, pas);
}

// L'entité S_SKYDOMEA porte, après le nom de son sous-modèle, une couleur (bleu, vert, rouge, 255) par point et par
// demi-heure, puis la place des points.
bool Ciel::lire_dome(Vue v, Dome& d) {
    d = Dome();
    const size_t e = trouver_entite(v, "S_SKYDOMEA");
    if (!v.contient(e, 0x200)) return false;
    const uint32_t heures = v.u32(e + 0xD0), taille = v.u32(e + 0xE4);
    if (!heures || heures > 96 || taille % (heures * 4) || taille > 1 << 20) return false;
    size_t t = 0;
    for (size_t p = e + 0x100; p < e + 0x280 && !t; p += 4) if (v.texte(p, 28) == "s_skydomea000") t = p + 28;
    const uint32_t points = taille / (heures * 4);
    if (!t || !v.contient(t, size_t(taille) + size_t(points) * 12)) return false;
    d.heures = int(heures);
    d.points = int(points);
    d.couleurs.resize(size_t(heures) * points * 3);
    for (size_t i = 0; i < size_t(heures) * points; i++) {
        if (v.u8(t + i * 4 + 3) != 255) return false;
        for (size_t c = 0; c < 3; c++) d.couleurs[i * 3 + c] = v.u8(t + i * 4 + 2 - c);
    }
    for (size_t i = 0; i < points; i++) {
        const size_t p = t + taille + i * 12;
        d.places.push_back({v.f32(p), v.f32(p + 4), v.f32(p + 8)});
    }
    return true;
}

// Quatre lumières sans ombre, par demi-heure : directions, puis couleurs. Les réglages d'en-tête : gain, puissance, échelle, décalage.
bool Ciel::lire_lumieres(Vue v, Lumieres& l) {
    l = Lumieres();
    if (!v.contient(0x40, DEMI_HEURES * 16 * 8)) return false;
    const float gain = v.f32(0x1C), decalage = v.f32(0x20), echelle = v.f32(0x24), puissance = v.f32(0x28);
    if (!(gain > 0 && gain < 10 && puissance > 0 && puissance < 10)) return false;
    auto regle = [&](float x) { return std::pow(std::max(0.f, x) * gain, puissance) * echelle + decalage; };
    for (int k = 0; k < 4; k++)
        for (int h = 0; h < DEMI_HEURES; h++) {
            const size_t s = 0x40 + size_t(k * DEMI_HEURES + h) * 16, c = s + DEMI_HEURES * 4 * 16;
            const V3 sens{v.f32(s), v.f32(s + 4), v.f32(s + 8)};
            if (std::fabs(scal(sens, sens) - 1) > 0.05f) return false;
            l.sens[k].push_back(sens);
            l.couleur[k].push_back({regle(v.f32(c)), regle(v.f32(c + 4)), regle(v.f32(c + 8))});
        }
    return true;
}

// Treize couleurs par heure : lueur des murs près du sol (trois hauteurs, vue de la rue puis vue de haut), rues proches et
// lointaines, deux non comprises, reflet du soleil sur l'eau, eau, ciel reflété dans l'eau.
bool Ciel::lire_degrade(Vue v, Degrade& d) {
    d = Degrade();
    const uint32_t heures = v.u32(0x18);
    if (heures != 24 || !v.contient(0x30, size_t(heures) * 13 * 16)) return false;
    for (uint32_t h = 0; h < heures; h++)
        for (uint32_t k = 0; k < 13; k++) {
            const size_t p = 0x30 + size_t(h * 13 + k) * 16;
            d.couleur[k].push_back({v.f32(p), v.f32(p + 4), v.f32(p + 8)});
        }
    return true;
}

const std::vector<Ciel::Reglage>& Ciel::reglages() {
    static const std::vector<Reglage> r = {{"JOUR", 13}, {"SOIR", 16.5f}, {"COUCHER DE SOLEIL", 17.6f}, {"NUIT", 22}, {"LEVER DU SOLEIL", 6.75f}, {"MATIN", 9}};
    return r;
}

bool Ciel::charger(Ville& v) {
    lots.clear(); images.clear(); point_.clear(); tour_.clear();
    v.ordre_.assign(1, v.fond("CITY"));
    if (!v.ordre_[0]) return false;
    const Paquet& p = v.ordre_[0]->p;
    const Ressource* re = p.trouver("CITY", R_ENTITES);
    Vue ent = re ? p.vue(*re) : Vue();
    if (!lire_dome(ent, dome_)) return false;
    {
        Paquet jeu;                      // 0,8 Mo, rendu aussitôt
        if (!v.archive.charger("GAME", jeu)) return false;
        const Ressource *l = jeu.trouver("CITY", R_LUMIERE), *d = jeu.trouver("CITY", R_DEGRADE);
        if (!l || !d || !lire_lumieres(jeu.vue(*l), lumieres_) || !lire_degrade(jeu.vue(*d), degrade_)) return false;
    }

    // Les morceaux de même nature et de même texture sont réunis.
    auto ajouter = [&](LotCiel::Nature nature, const Morceau& m, const M4& place, const std::string& texture) {
        size_t i = 0;
        while (i < lots.size() && (lots[i].nature != nature || lots[i].lot.texture != texture || lots[i].lot.sommets.size() + m.sommets.size() > 65535 || nature == LotCiel::CIRCULATION)) i++;
        if (i == lots.size()) {
            lots.push_back({});
            lots[i].nature = nature;
            lots[i].lot.texture = texture;
        }
        LotCiel& l = lots[i];
        const size_t base = l.lot.sommets.size();
        for (Sommet s : m.sommets) {
            s.p = place.point(s.p);
            s.n = unite(place.direction(s.n));
            l.boite.ajouter(s.p);
            l.lot.sommets.push_back({s.p.x, s.p.y, s.p.z, s.u, s.v, {}});
            if (nature != LotCiel::CIRCULATION) l.source.push_back(s);
        }
        for (uint32_t k : m.indices) l.lot.indices.push_back(uint16_t(base + k));
        return i;
    };
    auto lire = [&](const char* nom) {
        Modele m;
        if (const Ressource* r = p.trouver(nom, R_MODELE)) lire_modele(nom, p.vue(*r), m);
        return m;
    };
    auto deplacer = [](V3 o) { M4 m; m.m[3][0] = o.x; m.m[3][1] = o.y; m.m[3][2] = o.z; return m; };

    for (const Morceau& m : lire("S_SKYDOMEA").morceaux) ajouter(LotCiel::DOME, m, M4(), "");
    if (lots.empty()) return false;
    for (const Sommet& s : lots[0].source) {                    // chaque sommet retrouve son point dans la table
        int mieux = 0;
        float ecart = 1e30f;
        for (int k = 0; k < dome_.points; k++) {
            const V3 e = dome_.places[size_t(k)] - s.p;
            if (scal(e, e) < ecart) { ecart = scal(e, e); mieux = k; }
        }
        if (ecart > 25) return false;
        point_.push_back(mieux);
    }
    for (int k = 0; k < dome_.points; k++) {
        const V3 q = dome_.places[size_t(k)];
        if (std::fabs(q.y) < 1) tour_.push_back({std::atan2(q.x, q.z), k});
    }
    std::sort(tour_.begin(), tour_.end());
    if (tour_.empty()) return false;

    // Étoiles : le fichier donne des places sur la voûte. Un petit triangle chacune, tourné vers la caméra.
    Morceau etoiles;
    std::map<std::pair<int, int>, bool> vues;
    for (const Morceau& m : lire("S_STAR").morceaux)
        for (const Sommet& s : m.sommets) {
            if (s.p.y < 200 || !vues.insert({{int(s.p.x), int(s.p.z)}, true}).second) continue;
            const V3 d = unite(s.p), c = unite(vect(d, V3{0.1f, 1, 0.3f})), h = vect(d, c);
            const int eclat = std::min(128, 30 + (s.c[0] + s.c[1] + s.c[2]) / 3);      // hypothèse : ces trois nombres ne sont pas compris
            const float r = eclat > 95 ? 30.f : 19.f;
            const uint32_t b = uint32_t(etoiles.sommets.size());
            for (int k = 0; k < 3; k++) {
                Sommet t;
                t.p = s.p + c * (r * std::cos(float(k) * 2.0944f)) + h * (r * std::sin(float(k) * 2.0944f));
                t.c[0] = t.c[1] = t.c[2] = uint8_t(eclat);
                etoiles.sommets.push_back(t);
                etoiles.indices.push_back(b + uint32_t(k));
            }
        }
    if (!etoiles.sommets.empty()) ajouter(LotCiel::ETOILES, etoiles, M4(), "");

    // Soleil (000), ses rayons (001 et 002), halo de la lune (003), lune (004). Placés plus tard, selon l'heure.
    for (const Morceau& m : lire("S_SUNMOON").morceaux) {
        const char rang = m.sous_modele.empty() ? ' ' : m.sous_modele.back();
        if (rang == '0') ajouter(LotCiel::ASTRE, m, M4(), "FX_WHITEGLOWB");
        if (rang == '1') ajouter(LotCiel::RAYONS, m, M4(), "FX_WHITERAYA");
        if (rang == '2') { M4 t; t.m[0][0] = t.m[2][2] = -1; ajouter(LotCiel::RAYONS, m, t, "FX_WHITERAYA"); }
        if (rang == '3' || rang == '4') ajouter(LotCiel::ASTRE, m, M4(), "");      // texture de la lune : type 8, non lue
    }

    const size_t nuages = trouver_entite(ent, "S_ANIMCLOUDS");
    for (const Morceau& m : lire("S_ANIMCLOUDS").morceaux) {
        LotCiel& l = lots[ajouter(LotCiel::NUAGES, m, deplacer({0, ent.contient(nuages, 0x110) ? ent.f32(nuages + 0xD0 + 52) : 1000, 0}), "S_CLOUDA_DIFFUSE")];
        l.defile_u = 0.0016f; l.defile_v = 0.0009f;
    }

    const Modele ocean = lire("S_OCEANA");
    for (const Morceau& m : ocean.morceaux) {
        LotCiel& l = lots[ajouter(LotCiel::OCEAN, m, deplacer({0, -5, 0}), "S_OCEAN_WATER")];
        l.defile_u = 0.02f; l.defile_v = 0.03f;
    }
    v.eau = ocean.morceaux.empty();
    if (!v.eau) {                       // le même océan un peu plus bas : il bouche les joints entre l'eau et les quais
        Morceau fond;
        const float PAS = 2600;
        for (int z = -4; z < 3; z++)
            for (int x = -3; x < 4; x++) {
                const uint32_t b = uint32_t(fond.sommets.size());
                for (int k = 0; k < 4; k++) {
                    Sommet s;
                    s.p = {float(x + (k & 1)) * PAS, 0, float(z + (k >> 1)) * PAS};
                    s.u = float(k & 1) * 16; s.v = float(k >> 1) * 16;
                    fond.sommets.push_back(s);
                }
                fond.indices.insert(fond.indices.end(), {b, b + 1, b + 2, b + 2, b + 1, b + 3});
            }
        ajouter(LotCiel::OCEAN, fond, deplacer({0, -5.6f, 0}), "S_OCEAN_WATER");
    }

    // Rives et pont de Queensboro : une matrice par partie, après une matrice neutre pour l'objet et pour chaque partie.
    const size_t rives = trouver_entite(ent, "S_CITYSHORE");
    if (ent.contient(rives, 0x130 + 64 * 19)) {
        const size_t pont = trouver_entite(ent, "SHORE08");
        const V3 monde = ent.contient(pont, 0x120) ? origine(ent, pont + 0xF0) : V3{};
        for (const Morceau& m : lire("S_CITYSHORE").morceaux) {
            const int rang = m.sous_modele.empty() ? 9 : m.sous_modele.back() - '0';
            if (rang < 0 || rang > 8) continue;
            const M4 t = deplacer(monde + origine(ent, rives + 0x130 + 64 * size_t(10 + rang)));
            const std::string tex = majuscules(m.texture);
            ajouter(tex == "S_CITYLIGHTS" ? LotCiel::FEUX : LotCiel::RIVE, m, t, tex);
        }
    }

    // Circulation lointaine : juste sous les vraies rues, elle disparaît donc là où le quartier détaillé est chargé.
    Modele trafic = lire("CITY_TRAFFIC");
    std::map<std::string, Morceau> zones;
    for (const Morceau& m : trafic.morceaux) {
        Morceau& z = zones[m.sous_modele];
        const uint32_t b = uint32_t(z.sommets.size());
        z.sommets.insert(z.sommets.end(), m.sommets.begin(), m.sommets.end());
        for (uint32_t k : m.indices) z.indices.push_back(b + k);
    }
    for (const auto& z : zones) lots[ajouter(LotCiel::CIRCULATION, z.second, deplacer({0, -0.4f, 0}), "S_TRAFFICA_DAY")].defile_u = -0.07f;

    std::stable_sort(lots.begin(), lots.end(), [](const LotCiel& a, const LotCiel& b) { return a.nature < b.nature; });
    for (const LotCiel& l : lots) {
        bool deja = l.lot.texture.empty();
        for (auto& i : images) deja = deja || i.first == l.lot.texture;
        if (!deja) if (auto im = v.texture(l.lot.texture)) images.push_back({l.lot.texture, im});
    }
    v.ordre_.clear();
    regler(reglages()[0].heure);
    return true;
}

void Ciel::colorer_dome(LotCiel& l) {
    const float x = heure_ / 24 * float(dome_.heures), k = x - std::floor(x);
    const size_t a = size_t(x) % size_t(dome_.heures), b = (a + 1) % size_t(dome_.heures), n = size_t(dome_.points);
    for (size_t i = 0; i < l.source.size(); i++) {
        const uint8_t *p = &dome_.couleurs[(a * n + size_t(point_[i])) * 3], *q = &dome_.couleurs[(b * n + size_t(point_[i])) * 3];
        for (int c = 0; c < 3; c++) l.lot.sommets[i].c[c] = octet(float(p[c]) * (1 - k) + float(q[c]) * k + 0.5f);      // sans texture : couleur telle quelle
        l.lot.sommets[i].c[3] = 255;
    }
}

V3 Ciel::brume(float cap) const {
    if (tour_.empty() || dome_.couleurs.empty()) return {0.62f, 0.72f, 0.84f};
    const float x = heure_ / 24 * float(dome_.heures), k = x - std::floor(x);
    const size_t a = size_t(x) % size_t(dome_.heures), b = (a + 1) % size_t(dome_.heures), n = size_t(dome_.points);
    V3 somme{};
    float total = 0;
    for (const auto& t : tour_) {                             // moyenne de l'horizon, surtout devant nous
        const float d = std::cos(t.first - cap), w = d > 0.4f ? (d - 0.4f) * (d - 0.4f) : 0;
        if (w <= 0) continue;
        const uint8_t *p = &dome_.couleurs[(a * n + size_t(t.second)) * 3], *q = &dome_.couleurs[(b * n + size_t(t.second)) * 3];
        somme = somme + melanger({float(p[0]), float(p[1]), float(p[2])}, {float(q[0]), float(q[1]), float(q[2])}, k) * w;
        total += w;
    }
    return total > 0 ? somme * (1 / (total * 255)) : V3{0.62f, 0.72f, 0.84f};
}

float Ciel::ecart(float heure) const {
    const float h = heure - 24 * std::floor(heure / 24);
    float d = 0;
    auto voir = [&](V3 a, V3 b, float k) { d = std::max({d, std::fabs(a.x - b.x) * k, std::fabs(a.y - b.y) * k, std::fabs(a.z - b.z) * k}); };
    for (int k = 0; k < 4; k++) voir(lire_heure(lumieres_.couleur[k], h), couleur_[k], 1);
    for (int k = 0; k < 13; k++) voir(lire_heure(degrade_.couleur[k], h), lueur_[k], 1.7f);
    return d;
}

void Ciel::regler(float heure) {
    heure_ = heure - 24 * std::floor(heure / 24);
    version++;
    const float h = heure_;
    V3 sens[4], couleur[4], g[13];
    for (int k = 0; k < 4; k++) { sens[k] = unite(lire_heure(lumieres_.sens[k], h)); couleur[k] = lire_heure(lumieres_.couleur[k], h); }
    for (int k = 0; k < 13; k++) g[k] = lire_heure(degrade_.couleur[k], h);
    soleil_ = sens[1];
    std::copy(couleur, couleur + 4, couleur_); std::copy(g, g + 13, lueur_);
    // Horaires lus dans l'exécutable : le soleil se montre de 6 h à 18 h 30, la lune et les étoiles de 18 h 30 à 6 h.
    const float jour = palier(h, 6, 6.5f, 18, 18.5f), nuit = h < 12 ? palier(h, -1, -0.5f, 5.5f, 6) : palier(h, 18.5f, 19, 25, 26);

    // Lumière de la ville, avec le gain 1,7 du fichier.
    const float GAIN = 1.7f;
    Lumiere& l = lumiere;
    l.origine = true;
    l.heure = h; l.version = version;
    l.soir = std::min(1.f, std::max(0.f, g[3].x * GAIN - 0.05f));         // comme la lueur des rues du fichier : de 18 h à 19 h, de 5 h à 6 h
    l.nuit = l.soir > 0;
    l.astre = sens[1]; l.face = couleur[1]; l.dos = couleur[0];
    l.appoint = sens[2]; l.appoint_face = couleur[2]; l.appoint_dos = couleur[3];
    for (int k = 0; k < 3; k++) { l.rue[k] = g[k] * GAIN; l.rue_loin[k] = g[3 + k] * GAIN; }
    l.sol = g[6] * GAIN; l.sol_loin = g[7] * GAIN;
    const V3 haut = l.eclat({0, 1, 0});
    // Les personnages n'ont que deux lumières : l'astre le plus fort, et la moyenne du reste.
    const bool lune = moyenne(l.dos) > moyenne(l.face);
    // Quand l'un prend le pas sur l'autre, sa part directe s'efface d'abord : la lumière ne change jamais de côté d'un coup.
    const float mf = moyenne(l.face), md = moyenne(l.dos), net = std::min(1.f, 5 * std::fabs(mf - md) / std::max(0.01f, mf + md));
    l.soleil = lune ? sens[0] : sens[1];
    l.direct = (lune ? l.dos : l.face) * (0.62f * net);
    l.ambiant = (l.appoint_face + l.appoint_dos) * 0.42f + (lune ? l.face : l.dos) * 0.2f + (lune ? l.dos : l.face) * (0.25f * (1 - net));
    l.ambiant = {std::max(0.5f, l.ambiant.x), std::max(0.5f, l.ambiant.y), std::max(0.55f, l.ambiant.z)};      // le héros reste lisible la nuit

    for (LotCiel& c : lots) {
        std::vector<SommetRendu>& s = c.lot.sommets;
        c.visible = true;
        if (c.nature == LotCiel::DOME) colorer_dome(c);
        if (c.nature == LotCiel::ETOILES) {
            c.visible = nuit > 0;
            for (size_t i = 0; i < s.size(); i++) teindre(s[i], c.source[i], V3{0.9f, 0.95f, 1} * nuit, 255);
        }
        if (c.nature == LotCiel::ASTRE || c.nature == LotCiel::RAYONS) {
            const bool est_soleil = !c.lot.texture.empty();
            const float force = est_soleil ? jour : nuit;
            c.visible = force > 0;
            // Les modèles sont couchés à l'origine : leur axe y vient face à la caméra.
            const V3 vers = est_soleil ? sens[1] : sens[0], y = vers * -1.f, x = unite(vect(V3{0, 1, 0.01f}, vers)), z = vect(x, y);
            const V3 centre = vers * (est_soleil ? LOIN_SOLEIL : LOIN_LUNE);
            const float fort = std::max({couleur[1].x, couleur[1].y, couleur[1].z, 0.01f});
            const V3 teinte = est_soleil ? melanger({1, 1, 1}, couleur[1] * (1 / fort), 0.8f) * (c.nature == LotCiel::RAYONS ? 0.45f : 0.75f) : V3{0.9f, 0.92f, 1};
            for (size_t i = 0; i < s.size(); i++) {
                const V3 p = c.source[i].p, q = centre + x * p.x + y * p.y + z * p.z;
                s[i].x = q.x; s[i].y = q.y; s[i].z = q.z;
                teindre(s[i], c.source[i], teinte * force, 255);
            }
        }
        if (c.nature == LotCiel::NUAGES) {
            // Choisi à l'œil : le jeu change la palette de l'image, rangée dans l'exécutable et non lue.
            const V3 e = (couleur[1] * 0.45f + couleur[2] * 0.45f + couleur[0] * 0.12f) * 0.78f;
            for (size_t i = 0; i < s.size(); i++) teindre(s[i], c.source[i], {std::min(e.x, 1.f), std::min(e.y, 1.f), std::min(e.z, 1.f)}, c.source[i].c[3] * 2.f);
        }
        if (c.nature == LotCiel::OCEAN) {
            const V3 e = (positif(g[11]) * 0.55f + positif(g[12]) * 0.6f);      // proportions choisies à l'œil
            for (size_t i = 0; i < s.size(); i++) teindre(s[i], c.source[i], e, 255);
        }
        if (c.nature == LotCiel::RIVE)
            for (size_t i = 0; i < s.size(); i++) teindre(s[i], c.source[i], l.eclat(c.source[i].n), 255);
        if (c.nature == LotCiel::FEUX) {
            const V3 e = positif(g[3]);
            c.visible = e.x > 0.02f;
            for (size_t i = 0; i < s.size(); i++) teindre(s[i], c.source[i], e * (float(c.source[i].c[3]) / 128), 255);
        }
        if (c.nature == LotCiel::CIRCULATION)
            for (SommetRendu& x : s) teindre(x, Sommet(), positif(haut) * 0.6f + V3{0.15f, 0.15f, 0.15f}, 255);
    }
}

}  // namespace sm2
