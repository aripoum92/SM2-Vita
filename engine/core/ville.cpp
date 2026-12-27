#include "refaites.hpp"
#include "masque.hpp"
#include "composes.hpp"
#include "facade.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>

namespace sm2 {

namespace {

constexpr float ETAGE = 5, CORNICHE = 2;
constexpr uint8_t AUCUNE = 0xFF;

// Cônes de lumière et halos des lampadaires : ils n'existent que la nuit.
bool de_nuit(const std::string& texture) { return texture.find("LAMPLITE") != std::string::npos || texture.rfind("FX_WHITEGLOW", 0) == 0; }

// Rassemble les triangles par texture : c'est ce qui rend l'affichage rapide sur console.
class Assembleur {
public:
    Assembleur(Quartier& q, const Lumiere& l) : q_(q), l_(l) { l_.soleil = unite(l_.soleil); }

    void ajouter(const Morceau& m, const std::string& texture, const M4& t, float y_bas = 0, float y_haut = 0,
                 float tuiles = 0) {
        // On passe à travers les salissures, les nuages et les feuillages.
        const bool dur = q_.solide && plein && m.programme != "smcloud" && (salle || (m.programme != "sm_grunge" && (vitres || m.programme != "smfxenv")));     // dans les intérieurs, murs et sols sont faits de ces matières
        if (m.sommets.empty() || m.sommets.size() > 65535) return;
        Melange g = Melange::OPAQUE;
        if (m.programme == "smsimple" || m.programme == "smsign") g = Melange::DECOUPE;
        if (m.programme == "smtranslucent" || m.programme == "smglass" || m.programme == "smcloud") g = Melange::TRANSPARENT;
        if (m.programme == "smlego") g = Melange::FENETRES;
        if (m.programme == "smlegosimple") g = Melange::DECOUPE;
        if (m.programme == "smtranslucent" && (m.fusion == 3 || de_nuit(texture))) g = Melange::ADDITIF;
        const uint8_t moment = de_nuit(texture) && !salle ? 2 : m.moment;
        Lot& lot = choisir(texture, g, moment, m.sommets.size());
        uint32_t base = uint32_t(lot.sommets.size());
        bool etirer = y_haut > y_bas;
        const bool change = !salle && l_.origine;         // repeint sur place quand l'heure change
        const Teinte::Nature nature = Lumiere::nature(m, q_.detail, g == Melange::ADDITIF || moment == 2);
        const uint64_t mien = uint64_t(&lot - q_.lots.data() + 1) << 40;
        uint64_t avant = ~uint64_t(0);
        uint16_t rang = 0;
        // Deux toitures posées au même niveau clignotaient l'une dans l'autre : quelques centimètres les départagent.
        const float monte = !texture.compare(0, 13, "S_BLG_ROFMID1") ? 0.03f : !texture.compare(0, 12, "S_BLG_ROFEDG") ? 0.05f : 0.f;
        for (const Sommet& s : m.sommets) {
            V3 p = s.p;
            float v = s.v;
            if (etirer) {                           // une pièce d'un étage, répétée sur toute la hauteur voulue
                float k = (p.y + ETAGE / 2) / ETAGE, n = tuiles > 0 ? tuiles : (y_haut - y_bas) / ETAGE;
                p.y = y_bas + k * (y_haut - y_bas);
                v = s.v * n;
            }
            p = t.point(p);
            p.y += monte;
            q_.boite.ajouter(p);
            SommetRendu r{p.x, p.y, p.z, s.u, v, {}};
            float e[3] = {1, 1, 1};
            const uint8_t alpha = g == Melange::TRANSPARENT || g == Melange::ADDITIF ? uint8_t(std::min(255, s.c[3] * 2)) : 255;
            if (change) {
                const Teinte w = Lumiere::teinte(m, nature, m.normales ? t.direction(s.n) : V3{0, 1, 0}, p.y);
                if (const uint64_t cle = w.cle(); cle != avant) {
                    avant = cle;
                    // Une petite table sans mémoire des collisions : au pire, une même façon d'être éclairé est notée deux fois.
                    Connue& deja = connues_[size_t(((cle | mien) * 0x9E3779B97F4A7C15ull) >> 52)];
                    if (deja.cle != (cle | mien)) { deja = {cle | mien, uint16_t(lot.teintes.size())}; lot.teintes.push_back(w); }
                    rang = deja.rang;
                }
                Brut b{{s.c[0], s.c[1], s.c[2], alpha}, rang};
                if (nature == Teinte::SOL_LOIN) for (int c = 0; c < 3; c++) b.c[c] = uint8_t(std::min(255.f, float(s.c[c]) * m.teinte[c] * 0.5f));      // moitié : la teinte peut dépasser 1
                lot.brut.push_back(b);
                lot.sommets.push_back(r);
                continue;
            }
            if (salle) {}                            // les intérieurs ont leur propre lumière, peinte dans les sommets
            else if (m.normales || m.programme == "smroof" || m.programme == "smstreet" || m.programme == "smgrass") {
                float k = std::max(0.f, scal(unite(t.direction(m.normales ? s.n : V3{0, 1, 0})), l_.soleil));
                e[0] = l_.ambiant.x + l_.direct.x * k;
                e[1] = l_.ambiant.y + l_.direct.y * k;
                e[2] = l_.ambiant.z + l_.direct.z * k;
            }
            if (!salle && !l_.origine && (m.programme == "smlowlodstreet" || m.programme == "smlowlodground"))
                for (int c = 0; c < 3; c++) e[c] = m.teinte[c] * 1.3f;
            if (g == Melange::ADDITIF) e[0] = e[1] = e[2] = 1;
            for (int c = 0; c < 3; c++) r.c[c] = uint8_t(std::min(255.f, s.c[c] * e[c]));
            r.c[3] = alpha;
            lot.sommets.push_back(r);
        }
        for (uint32_t i : m.indices) lot.indices.push_back(uint16_t(base + i));
        if (dur)
            for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
                auto pt = [&](size_t k) { const SommetRendu& r = lot.sommets[base + m.indices[k]]; return V3{r.x, r.y, r.z}; };
                (petit ? q_.mobilier : q_.solide)->ajouter(pt(i), pt(i + 1), pt(i + 2));
            }
    }
    // À la fin seulement : chaque façon d'être éclairé n'est calculée qu'une fois par lot.
    void peindre() { for (Lot& l : q_.lots) if (l.brut.size() == l.sommets.size() && !l.brut.empty()) l_.peindre(l.brut, l.teintes, l.sommets[0].c, sizeof(SommetRendu)); }
    bool salle = false;
    bool plein = true;           // faux : les pièces suivantes ne bloquent pas le passage
    bool vitres = false;         // vrai : les reflets sont de vraies vitres, qui bloquent (devantures)
    bool petit = false;          // vrai : ce sont des petits objets de rue

private:
    static constexpr size_t PLEIN = 16384;     // au-delà, un autre lot : un gros bloc d'un seul tenant finissait par ne plus trouver sa place
    Lot& choisir(const std::string& tex, Melange g, uint8_t moment, size_t n) {
        for (size_t i = q_.lots.size(); i-- > 0;) {
            Lot& l = q_.lots[i];
            if (l.texture == tex && l.melange == g && l.moment == moment && l.petit == petit) {
                if (l.sommets.size() + n <= PLEIN) return l;
                break;
            }
        }
        q_.lots.push_back({});
        q_.lots.back().texture = tex;
        q_.lots.back().melange = g;
        q_.lots.back().moment = moment;
        q_.lots.back().petit = petit;
        return q_.lots.back();
    }
    Quartier& q_;
    Lumiere l_;
    struct Connue { uint64_t cle = 0; uint16_t rang = 0; };
    std::vector<Connue> connues_ = std::vector<Connue>(4096);     // rang d'une façon d'être éclairé dans son lot
};

M4 pose(V3 p, float degres) {
    M4 m;
    float a = degres * 3.14159265f / 180, c = std::cos(a), s = std::sin(a);
    m.m[0][0] = c; m.m[0][2] = s;
    m.m[2][0] = -s; m.m[2][2] = c;
    m.m[3][0] = p.x; m.m[3][1] = p.y; m.m[3][2] = p.z;
    return m;
}

// Tables « maîtres » du quartier : identifiant d'un octet -> nom de texture.
using Table = std::map<uint8_t, std::string>;
Table lire_table(Vue v, const char* nom) {
    Table t;
    size_t l = std::strlen(nom);
    for (size_t p = 0; p + 0x2C < v.n; p += 4) {
        if (std::memcmp(v.d + p, nom, l) || v.d[p + l]) continue;
        uint32_t n = v.u32(p + 0x24);
        if (n > 255) continue;
        for (uint32_t i = 0; i < n; i++) {
            size_t q = p + 0x2C + i * 0x24;
            t[uint8_t(v.u16(q + 0x22))] = majuscules(v.texte(q, 0x1C));
        }
        break;
    }
    return t;
}

struct Pieces { std::vector<std::string> noms; size_t debut = 0; uint32_t nombre = 0; };

// La liste des pièces : nombre de sortes, marque C0DE, nombre de pièces, noms, puis 0x34 octets par pièce.
bool trouver_pieces(Vue v, Pieces& r) {
    for (size_t p = 0; v.contient(p, 16); p += 4) {
        uint16_t sortes = v.u16(p);
        if (v.u16(p + 2) != 0xC0DE || !sortes || sortes > 500) continue;
        uint32_t n = v.u32(p + 4);
        size_t debut = p + 12 + size_t(sortes) * 32;
        if (!n || n > 6000 || !v.contient(debut, size_t(n) * 0x34)) continue;
        std::vector<std::string> noms;
        bool bon = true;
        for (uint16_t i = 0; i < sortes && bon; i++) {
            noms.push_back(v.texte(p + 16 + i * 32, 28));
            bon = noms.back().size() > 1;
            for (char c : noms.back()) bon = bon && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_');
        }
        if (!bon) continue;
        r = {noms, debut, n};
        return true;
    }
    return false;
}

bool commence(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
// Les objets simples qu'un script de mission retrouve par leur nom pour les cacher, les déplacer ou les ouvrir (relevé sur tous les scripts,
// outils/simples.cpp) : à part, comme les objets composés. Les autres sont fondus dans le quartier.
bool manie_par_script(const std::string& n) {
    for (const char* p : {"F49_BILLBOARD_MJ", "XB02_FAKEFLOOR", "XB02_TRAPWALLBLOCK", "C24I01_BOOKSHELF", "C24I01_ELEVATOR", "XE_WIRELITE0", "XE02_TENTACLEPACK2",
                          "ENT_XA01_CLAWN_COL", "ENT_A04I01_HICHAIR", "D34I01_OFFICECHAIRA", "D34I02_OFFICECHAIRA26"}) if (commence(n, p)) return true;
    return false;
}

// BLG40X1, APT60X1A : étage d'immeuble à étirer. BLG30X10 existe aussi, mais c'est un modèle ordinaire.
bool est_etage(const std::string& p, std::string& cote) {
    if (!commence(p, "BLG") && !commence(p, "APT")) return false;
    size_t x = p.find("X1");
    if (x == std::string::npos) return false;
    std::string suite = p.substr(x + 2);
    if (suite != "" && suite != "A" && suite != "B") return false;
    cote = p.substr(3, x - 3) + suite;
    return true;
}

// Les sièges : la classe de l'objet dit où l'on s'y assoit (scripts GI_DINER_CHAIR, GI_BAR_CHAIR, PIZZARIA_CHAIR, GI_BANK_*, GI_GYM_BENCH, ITM_BENCH).
struct Assise { const char* classe; int axe; float sens, pas, haut, part; };
const Assise ASSISES[] = {{"GI_DINER_CHAIR", 2, -1, 0.7f, 0.6f, 0.5f}, {"GI_DINER_CHAIRA", 2, -1, 0.7f, 0.6f, 0.5f}, {"PIZZARIA_CHAIR", 0, -1, 0.6f, 0.6f, 0.5f}, {"GI_BAR_CHAIR", 2, 1, 0.6f, 0.3f, 0.5f},
                          {"GI_BANK_CHAIR", 2, -1, 0.7f, 1.3f, 0.5f}, {"GI_BANK_SOFA", 2, -1, 1, 0.5f, 0.5f}, {"GI_GYM_BENCH", 0, 1, 0.7f, 0.9f, 0.3f}, {"GI_GYM_GBENCH", 0, 1, 0.7f, 0.9f, 0.3f}, {"ITM_BENCH", 2, 1, 0, 0.9f, 1}};
constexpr float LACHE = 1.34f;             // les scripts font naître les gens à cette hauteur au-dessus du sol
void asseoir(Quartier& q, const std::string& classe, const M4& m) {
    for (const Assise& a : ASSISES) if (classe == a.classe) {
        const V3 d = unite(V3{m.m[a.axe][0], 0, m.m[a.axe][2]}) * a.sens;
        q.sieges.push_back({V3{m.m[3][0], m.m[3][1] + a.haut - LACHE, m.m[3][2]} + d * a.pas, d, a.part});
        return;
    }
}
}  // namespace

size_t Quartier::triangles() const {
    size_t n = 0;
    for (const Lot& l : lots) n += l.indices.size() / 3;
    return n;
}

bool Ville::ouvrir(const std::string& chemin) {
    if (!archive.ouvrir(chemin)) return false;
    return fond("CITY") != nullptr;
}

std::vector<std::string> Ville::quartiers() const {
    std::vector<std::string> r;
    for (const std::string& n : archive.noms()) {
        if (n.size() < 3 || n[0] < 'A' || n[0] > 'K') continue;
        bool chiffres = true;
        for (size_t i = 1; i < n.size(); i++) chiffres = chiffres && n[i] >= '0' && n[i] <= '9';
        if (chiffres) r.push_back(n);
    }
    return r;
}

Ville::Fond* Ville::fond(const std::string& nom) {
    auto i = fonds_.find(nom);
    if (i != fonds_.end()) return i->second.get();
    if (!archive.existe(nom)) return nullptr;
    auto p = archive.partage(nom);
    return p ? (fonds_[nom] = std::make_unique<Fond>(std::move(p))).get() : nullptr;
}

const Modele* Ville::modele(const std::string& nom) {
    for (Fond* f : ordre_) {
        auto i = f->modeles.find(nom);
        if (i != f->modeles.end()) return &i->second;
        if (const Ressource* r = f->p.trouver(nom, R_MODELE)) {
            Modele m;
            if (lire_modele(nom, f->p.vue(*r), m)) return &(f->modeles[nom] = std::move(m));
        }
    }
    return nullptr;
}

// Liste d'images (.ifl) : un nom de fichier par ligne.
std::string Ville::variante(const std::string& liste, uint8_t rang) {
    for (Fond* f : ordre_)
        if (const Ressource* r = f->p.trouver(liste, R_LISTE)) {
            Vue o = f->p.vue(*r);
            std::vector<std::string> noms(1);
            for (size_t i = 0; i < o.n; i++) {
                char c = char(o.d[i]);
                if (c == '\n') noms.push_back("");
                else if (c > ' ') noms.back() += c;
            }
            while (!noms.empty() && noms.back().empty()) noms.pop_back();
            if (noms.empty()) break;
            std::string n = majuscules(noms[rang < noms.size() ? rang : 0]);
            size_t p = n.find(".TGA");
            return p == std::string::npos ? n : n.substr(0, p);
        }
    return liste;
}

std::shared_ptr<const Image> Ville::texture(const std::string& nom) {
    if (nom.empty()) return nullptr;
    auto i = images_.find(nom);
    if (i != images_.end())
        if (auto im = i->second.lock()) return im;
    auto garder = [&](const std::string& n, Image&& im) {
        auto p = std::make_shared<const Image>(std::move(im));
        images_[n] = p;
        return p;
    };
    for (Fond* f : ordre_)
        if (const Ressource* r = f->p.trouver(nom, R_TEXTURE)) {
            Image im;
            const Lecture l = lire_texture(f->p.vue(*r), im);
            if (l == Lecture::OK || (l == Lecture::NON_GERE && refaire_texture(nom, im))) return garder(nom, std::move(im));
        }
    std::string bas = nom;                  // les noms de variantes sont en minuscules dans l'en-tête
    for (char& c : bas) if (c >= 'A' && c <= 'Z') c += 32;
    for (Fond* f : ordre_)
        for (const Ressource& r : f->p.ressources) {
            if (r.type != R_TEXTURE_MULTI) continue;
            Vue o = f->p.vue(r);
            bool present = false;
            for (size_t p = 0; p + bas.size() < o.n && p < 1024 && !present; p++)
                present = !std::memcmp(o.d + p, bas.data(), bas.size()) && !o.d[p + bas.size()];
            std::vector<std::pair<std::string, Image>> v;
            if (!present || lire_texture_multi(o, v) != Lecture::OK) continue;
            for (auto& x : v) if (x.first == nom) return garder(nom, std::move(x.second));
        }
    if (std::find(textures_absentes.begin(), textures_absentes.end(), nom) == textures_absentes.end()) textures_absentes.push_back(nom);
    return nullptr;
}

void Ville::rassembler_images(Quartier& q) {
    std::map<std::string, bool> vues;
    for (const Lot& l : q.lots) {
        if (l.texture.empty() || vues[l.texture]) continue;
        vues[l.texture] = true;
        if (presentes.count(l.texture)) continue;           // déjà dans la mémoire graphique : ni lue ni décodée
        if (auto im = texture(l.texture)) q.images.push_back({l.texture, im});
    }
}

// Déclencheurs nommés d'un quartier : un nom sur 32 octets, six plans, les deux coins de la boîte, la place. Rien d'autre ne les annonce
// de sûr : on les reconnaît à leurs six normales. Les boîtes tournées (palais des glaces) gardent leurs plans.
static void lire_zones(Vue v, std::vector<Quartier::Zone>& l) {
    // Nom sur 32 octets, six plans (normale vers le dehors, distance) dans un ordre quelconque, la boîte droite qui les contient, puis le centre.
    for (size_t o = 0; o + 164 <= v.n; o += 4) {
        if (v.d[o] < 'A' || v.d[o] > 'z' || v.d[o + 31]) continue;
        bool plans = true, droite = true;
        for (size_t k = 0; k < 6 && plans; k++) {
            const V3 n{v.f32(o + 32 + k * 16), v.f32(o + 36 + k * 16), v.f32(o + 40 + k * 16)};
            plans = std::fabs(scal(n, n) - 1) < 0.002f && std::fabs(v.f32(o + 44 + k * 16)) < 5000;
            droite = droite && std::max({std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)}) > 0.9999f;
        }
        if (!plans) continue;
        size_t n = 0;
        while (n < 32 && v.d[o + n] > 32 && v.d[o + n] < 127) n++;
        if (n < 3 || n == 32 || v.d[o + n]) continue;
        Quartier::Zone z;
        z.nom = v.texte(o, n);
        for (char& c : z.nom) if (c >= 'a' && c <= 'z') c = char(c - 32);
        z.boite.min = {v.f32(o + 128), v.f32(o + 132), v.f32(o + 136)};
        z.boite.max = {v.f32(o + 140), v.f32(o + 144), v.f32(o + 148)};
        z.place = {v.f32(o + 152), v.f32(o + 156), v.f32(o + 160)};
        const V3 t = z.boite.max - z.boite.min;
        if (!(t.x > 0 && t.y > 0 && t.z > 0) || !std::isfinite(t.x + t.y + t.z + z.place.x + z.place.y + z.place.z)) continue;
        if (!droite) {
            auto p = std::make_shared<std::array<float, 24>>();
            for (size_t k = 0; k < 24; k++) (*p)[k] = v.f32(o + 32 + k * 4);
            z.plans = p;
        }
        l.push_back(z);
        o += 160;
    }
}

// Le paquet du quartier n'est plus utile une fois assemblé ; ceux de la ville et des bandes restent.
void Ville::ranger(const std::string& quartier) {
    ordre_.clear();
    fonds_.erase(quartier);
    for (auto i = images_.begin(); i != images_.end();) i = i->second.expired() ? images_.erase(i) : std::next(i);
}

std::vector<std::string> Ville::salles() const {
    std::vector<std::string> r;
    for (const std::string& n : archive.noms()) if (est_salle(n)) r.push_back(n);
    return r;
}

bool Ville::emprise(const std::string& nom, float& x0, float& z0, float& x1, float& z1) {
    Boite b;
    if (!etendue(nom, b)) return false;
    x0 = b.min.x; z0 = b.min.z; x1 = b.max.x; z1 = b.max.z;
    return true;
}

bool Ville::etendue(const std::string& nom, Boite& b) {
    b = Boite();
    Paquet p;
    if (!archive.charger(nom, p)) return false;
    const Ressource* r = p.trouver(nom, R_ENTITES);
    if (!r) return false;
    Vue v = p.vue(*r);
    Pieces pc;
    if (trouver_pieces(v, pc))
        for (uint32_t i = 0; i < pc.nombre; i++) b.ajouter({v.f32(pc.debut + i * 0x34 + 4), v.f32(pc.debut + i * 0x34 + 8), v.f32(pc.debut + i * 0x34 + 12)});
    // Un parc a peu de pièces : on ajoute la sphère de chaque morceau de rue.
    if (const Ressource* m = p.trouver(nom + "R", R_MODELE)) {
        Vue o = p.vue(*m);
        uint32_t n = std::min<uint32_t>(o.u32(8), 4096), table = o.u32(12);
        for (uint32_t i = 0; i < n; i++) {
            size_t e = table + size_t(i) * 12, s = o.u32(e + 4);
            if (o.u32(e) >> 24 != 2) continue;
            float cx = o.f32(s + 0x20), cy = o.f32(s + 0x24), cz = o.f32(s + 0x28), ra = std::min(o.f32(s + 0x30), 150.f) * 0.6f;
            b.ajouter({cx - ra, cy - ra, cz - ra});
            b.ajouter({cx + ra, cy + ra, cz + ra});
        }
    }
    return !b.vide();
}

bool Ville::charger_horizon(Quartier& q) {
    q = Quartier();
    q.nom = "HORIZON";
    ordre_.assign(1, fond("CITY"));
    if (!ordre_[0]) return false;
    q.solide = std::make_shared<Solide>();      // sol de secours sous les rues, et là où un grand bâtiment manque
    Assembleur a(q, lumiere);
    M4 t;
    t.m[3][1] = -0.6f;                       // juste sous les rues détaillées
    if (const Modele* m = modele("CITY_GROUND"))
        for (const Morceau& o : m->morceaux) {
            M4 u = t;
            if (o.texture.empty()) u.m[3][1] = o.matiere.find("grass") != std::string::npos ? -0.8f : -0.9f;
            a.ajouter(o, majuscules(o.texture), u);
        }
    // Eau : grands carreaux, pour que la brume calculée par sommet reste juste.
    Morceau eau;
    eau.programme = "eau";
    const float PAS = 400;
    for (int z = -8; z <= 8; z++)
        for (int x = -14; x <= 18; x++) {
            uint32_t b = uint32_t(eau.sommets.size());
            for (int k = 0; k < 4; k++) {
                Sommet s;
                s.p = {(x + (k & 1)) * PAS, -3, (z + (k >> 1)) * PAS};
                s.c[0] = 34; s.c[1] = 52; s.c[2] = 62;
                eau.sommets.push_back(s);
            }
            eau.indices.insert(eau.indices.end(), {b, b + 1, b + 2, b + 2, b + 1, b + 3});
        }
    a.plein = false;                         // on tombe dans l'eau
    if (this->eau) a.ajouter(eau, "", M4());
    q.solide->ranger();
    rassembler_images(q);
    ranger("");
    a.peindre();
    return true;
}

bool Ville::charger(const std::string& nom, bool detail, Quartier& q) {
    q = Quartier();
    q.nom = nom;
    q.lumiere = lumiere.version; q.heure = lumiere.heure;
    q.detail = detail;
    q.sommaire = !detail;
    ordre_.clear();
    std::string lettre(1, nom[0]);
    for (const std::string& n : {nom, "CITY_STRIP_" + lettre, std::string("CITY"), "CITY_EXTRA_" + lettre, est_souterrain(nom) ? "CITY_EXTRA_" + nom.substr(1, 1) : std::string()})
        if (Fond* f = n.empty() ? nullptr : fond(n)) ordre_.push_back(f);
    if (ordre_.empty()) return false;
    Fond& ici = *ordre_[0];
    const Ressource* re = ici.p.trouver(nom, R_ENTITES);
    if (re && detail) lire_zones(ici.p.vue(*re), q.zones);
    if (!re) return false;
    Vue v = ici.p.vue(*re);
    q.solide = std::make_shared<Solide>();
    q.mobilier = std::make_shared<Solide>();
    Assembleur a(q, lumiere);
    a.salle = est_salle(nom);
    // `choix` : rangs des variantes propres à une pièce, dans l'ordre des matières concernées.
    auto tex = [this](const Morceau& m, const uint8_t* choix = nullptr) {
        std::string t = majuscules(m.texture);
        if (m.liste >= 0) return variante(t, choix && m.liste < 6 && choix[m.liste] != AUCUNE ? choix[m.liste] : 0);
        size_t p = t.find(".TGA");
        return p == std::string::npos ? t : t.substr(0, p);
    };
    // Un objet montre un seul sous-modèle : les suivants sont ses pièces mobiles (portes, feux) ou ses versions
    // simplifiées, qu'un autre enregistrement place. `rang` négatif : tout montrer (rues).
    Assembleur* cible = &a;
    auto poser = [&](const std::string& n, const M4& t, const uint8_t* choix = nullptr, int rang = 0, bool exact = false) {
        Assembleur& ici_a = *cible;
        const Modele* m = modele(n);
        if (!m) { q.modeles_absents++; return; }
        if (!exact && rang == 0 && commence(n, "S_TRFFLITE")) rang = n.back() == 'A' || n.back() == 'D' ? 2 : n.back() == 'C' ? 1 : 3;   // le poteau
        std::string sous;
        if (rang >= 0 && !m->morceaux.empty()) {
            char num[16];
            std::snprintf(num, sizeof num, "%03d", rang);
            for (const Morceau& o : m->morceaux)
                if (sous.empty() && o.sous_modele.size() > 3 && o.sous_modele.compare(o.sous_modele.size() - 3, 3, num) == 0) sous = o.sous_modele;
            if (sous.empty()) sous = m->morceaux[0].sous_modele;
        }
        ici_a.plein = true;
        for (const char* mou : {"TREE", "BUSH", "PLANT", "FLAG", "LEAF", "IVY", "SHRUB", "FLOWER"}) if (n.find(mou) != std::string::npos && n.find("POWERPLANT") == std::string::npos) ici_a.plein = false;
        ici_a.vitres = exact;
        ici_a.petit = false;
        for (const char* objet : {"LAMP", "TRFFLITE", "CPLIGHT", "BENCH", "WASTE", "TRASH", "SIGNTEXT", "MANHOLE", "ROOFLIGHT", "POLE", "HYDRANT", "MAILBOX", "PHONE", "NEWS", "SPOTLIGHT"})
            if (n.find(objet) != std::string::npos) ici_a.petit = true;
        for (const Morceau& o : m->morceaux) {
            if (!sous.empty() && o.sous_modele != sous) continue;
            if (!lumiere.origine && !lumiere.nuit && de_nuit(majuscules(o.texture))) continue;      // sinon chargés aussi le jour, montrés la nuit
            // De loin : seulement les gros volumes opaques.
            // La pointe d'une tour en fait partie : petite, mais elle se découpe sur le ciel.
            const bool pointe = o.rayon > 3 && !o.sommets.empty() && t.point(o.sommets[0].p).y > 170;
            if (!detail && ((o.rayon < 12 && !pointe) || o.programme == "smtranslucent" || o.programme == "sm_grunge" || o.programme == "smglass")) continue;
            std::string image = tex(o, choix);
            // Feu, panneau « ouvert » : une liste d'états sans marque « _ifl ». On montre le premier.
            if (exact && std::none_of(ordre_.begin(), ordre_.end(), [&](Fond* f) { return f->p.trouver(image, R_TEXTURE); })) image = variante(image, 0);
            ici_a.ajouter(o, image, t);
            // Une devanture se plaque sur une façade : la vitre de sa porte tombe 5 cm derrière. On la répète 7 cm devant.
            if (exact && o.programme == "smfxenv" && commence(o.matiere, "glass") && o.matiere.find("int") == std::string::npos && o.indices.size() > 2) {
                const V3 p = o.sommets[o.indices[0]].p;
                const V3 d = t.direction(unite(vect(o.sommets[o.indices[1]].p - p, o.sommets[o.indices[2]].p - p)) * -0.07f);
                M4 u = t;
                u.m[3][0] += d.x; u.m[3][1] += d.y; u.m[3][2] += d.z;
                ici_a.ajouter(o, image, u);
            }
        }
    };

    if (detail) poser(nom + "R", M4(), nullptr, -1);                       // rues et trottoirs, en coordonnées de la ville
    if (const Ressource* r = ici.p.trouver(nom, R_SCRIPT)) {
        const Vue w = ici.p.vue(*r);
        q.script = std::make_shared<Octets>(w.d, w.d + w.n);
    }
    if (const Ressource* r = ici.p.trouver("MINIMAP_" + nom, R_MODELE)) {
        Modele m;
        auto w = std::make_shared<TuileCarte>();
        if (lire_modele(r->nom, ici.p.vue(*r), m) && fabriquer_tuile(nom, m, *w)) q.plan = w;
    }
    if (const Ressource* r = ici.p.trouver(nom, R_MISSIONS)) {
        auto w = std::make_shared<std::vector<CasMission>>();
        if (lire_missions(ici.p.vue(*r), *w)) q.missions = w;
    }
    if (const Ressource* r = detail ? ici.p.trouver(nom, R_VOIES) : nullptr) {
        auto w = std::make_shared<Voies>();
        w->quartier = nom;
        if (w->lire(ici.p.vue(*r)) && !w->carrefours.empty()) q.voies = w;
    }

    Table murs = lire_table(v, "S_BLG_BLGMASTER"), bas = lire_table(v, "S_BLG_PEDMASTER"), corniches = lire_table(v, "S_BLG_TRM");
    // Ce qui habille chaque immeuble : de quoi montrer les pans qu'on doit lui ajouter en bas.
    struct Habit { const Morceau* mur = nullptr; std::string texture; };
    std::vector<Habit> habits;
    Pieces pc;
    if (trouver_pieces(v, pc)) {
        for (uint32_t i = 0; i < pc.nombre; i++) {
            Vue w = v.sous(pc.debut + size_t(i) * 0x34, 0x34);
            uint16_t sorte = w.u16(0x12);
            if (sorte >= pc.noms.size()) continue;
            std::string piece = majuscules(pc.noms[sorte]);
            int rang = 0;                                              // « 000 » : premier sous-modèle
            if (piece.size() > 3) { rang = std::atoi(piece.c_str() + piece.size() - 3); piece.resize(piece.size() - 3); }
            V3 p{w.f32(4), w.f32(8), w.f32(12)};
            float angle = w.u16(2);
            q.pieces++;
            std::string cote;
            if (!est_etage(piece, cote)) { poser(piece, pose(p, angle), w.d + 44, rang); continue; }
            a.plein = true;
            a.petit = false;

            // Un immeuble. La position donne le début des étages courants, étirés sur la hauteur h.
            // Dessous, en descendant jusqu'au sol : deuxième étage (rare), premier étage, rez-de-chaussée, plinthe.
            bool appart = piece[0] == 'A';
            const Modele* etage = modele(piece);
            if (!etage) { q.modeles_absents++; continue; }
            float h = w.u16(32);
            uint8_t face = w.u8(44), angle_mur = w.u8(45), corn = w.u8(46), rdc = w.u8(47), premier = w.u8(48), second = w.u8(49), options = w.u8(50);
            M4 t = pose({p.x, 0, p.z}, angle);
            q.immeubles.push_back({p, float(w.u16(28)), float(w.u16(30)), h, angle});
            // Deux corps de bâtiment ont souvent une façade dans le même plan : un ou deux centimètres d'écart, et elles ne clignotent plus.
            const float jeu = 0.012f * float(q.immeubles.size() % 5), kx = 1 + 2 * jeu / std::max(5.f, q.immeubles.back().cote), kz = 1 + 2 * jeu / std::max(5.f, q.immeubles.back().profondeur);
            for (int k = 0; k < 3; k++) { t.m[0][k] *= kx; t.m[2][k] *= kz; }
            auto nom_de = [](const Table& tb, uint8_t id, const std::string& defaut) {
                auto k = tb.find(id);
                return k == tb.end() ? defaut : k->second;
            };
            // `tuiles` : nombre de répétitions de la texture en hauteur ; 0 = une par étage de 5 m.
            auto tranche = [&](float y0, float y1, uint8_t bas_id, float tuiles = 0) {
                for (const Morceau& o : etage->morceaux) {
                    bool retour = o.matiere.find("edge") != std::string::npos;
                    std::string n = bas_id != AUCUNE ? nom_de(bas, bas_id, "") : "";
                    if (n.empty()) n = nom_de(murs, retour ? angle_mur : face, nom_de(murs, face, ""));
                    a.ajouter(o, n, t, y0, y1, tuiles);
                }
            };
            // Les appartements numérotent leurs corniches à partir de 0x15 ou 0x2C, dans le même ordre (hypothèse).
            if (appart && corn != AUCUNE) corn = uint8_t(corn >= 0x2C ? corn - 0x2C : corn >= 0x15 ? corn - 0x15 : corn);
            std::string n_corniche = corn == AUCUNE ? "S_BLG_TRM1" : nom_de(corniches, corn, "S_BLG_TRM" + std::to_string(corn % 6 + 1));
            // Les corniches reprennent le contour de l'étage, avec leur propre texture sur 2 m de haut.
            auto poser_corniche = [&](float milieu) {
                for (const Morceau& o : etage->morceaux) a.ajouter(o, n_corniche, t, milieu - CORNICHE / 2, milieu + CORNICHE / 2, 1);
            };
            float haut = p.y + h, y = p.y;
            if (appart) {
                if (rdc != AUCUNE) tranche(p.y - CORNICHE, p.y, rdc, 1);        // soubassement de 2 m
            } else {
                if (second != AUCUNE) { tranche(y - ETAGE, y, second); y -= ETAGE; }
                if (premier != AUCUNE) { tranche(y - ETAGE, y, premier); y -= ETAGE; }
                if (rdc != AUCUNE) { tranche(y - ETAGE, y, rdc); y -= ETAGE; }
                if (options & 0x40) { poser_corniche(y - CORNICHE / 2); y -= CORNICHE; }
                if (y > 0.5f && y < 16) q.immeubles.back().ouvert = y;        // voir boucher_bas, plus bas
                habits.resize(q.immeubles.size());
                if (!etage->morceaux.empty()) habits.back() = {&etage->morceaux[0], nom_de(murs, face, "")};
            }
            y = p.y;
            // Une corniche intermédiaire occupe les 2 m qui dépassent d'un nombre entier d'étages.
            uint8_t coupe = w.u8(36);
            float reste = h - ETAGE * std::floor(h / ETAGE), yc = y + coupe * ETAGE;
            if (coupe < 0x80 && reste > 1.5f && coupe && yc + CORNICHE < haut) {
                tranche(y, yc, AUCUNE);
                poser_corniche(yc + CORNICHE / 2);
                y = yc + CORNICHE;
            }
            if (y < haut) tranche(y, haut, AUCUNE);
            float toit = haut;
            if (options & 0x80) { poser_corniche(haut + CORNICHE / 2); toit += CORNICHE; }
            if (const Modele* r = modele((appart ? "ARF" : "ROOF") + cote)) {
                M4 m = t;
                m.m[3][1] = toit;
                for (const Morceau& o : r->morceaux) a.ajouter(o, tex(o), m);
            } else q.modeles_absents++;
        }
    }

    // Objets isolés. Chacun a un nom, une matrice, et souvent un bloc « SIMPLE » qui nomme le sous-modèle à afficher.
    // Les copies suivantes n'ont pas ce bloc : elles reprennent le modèle vu sous le même nom sans numéro.
    // Un objet composé (devanture, accès au toit, grand bâtiment) est suivi de ses parties : voir composes.hpp.
    const std::vector<Etiquette> etiquettes = lire_etiquettes(v);
    std::map<std::string, std::string> connus;
    Compose compose, original;
    // Les parties qui bougent sont assemblées à part, dans un quartier d'essai.
    auto animer = [&](const Compose& c, auto mobile) {
        auto d = std::make_shared<Decor>();
        d->objet = c;
        for (const Partie& x : c.parties) {
            Decor::Piece piece;
            if (!x.modele.empty() && x.sorte != 0x17 && x.visible && mobile(x)) {
                Quartier essai;
                essai.nom = nom; essai.detail = detail;
                essai.solide = std::make_shared<Solide>(); essai.mobilier = std::make_shared<Solide>();
                Assembleur b(essai, lumiere);
                b.salle = a.salle;
                cible = &b;
                poser(x.modele.substr(0, x.modele.size() - 3), x.pose, nullptr, std::atoi(x.modele.c_str() + x.modele.size() - 3), true);
                cible = &a;
                b.peindre();
                // Des faisceaux et des marques au sol : de la lumière, on passe au travers (les fosses de l'arène s'ouvrent dessous).
                const bool lueur = c.nom.find("SHAFT_OF_LIGHT") != std::string::npos || c.nom.find("PIT_INDICATOR") != std::string::npos;
                if (!lueur) piece.murs = essai.solide->avant_rangement();
                for (const Lot& l : essai.lots)
                    if (!l.texture.empty() && std::none_of(d->images.begin(), d->images.end(), [&](const auto& i) { return i.first == l.texture; }))
                        if (auto im = texture(l.texture)) d->images.push_back({l.texture, im});
                piece.lots = std::move(essai.lots);
            }
            d->pieces.push_back(std::move(piece));
        }
        q.decors.push_back(d);
    };
    // Ce même bâtiment repose sur quatre piliers : on voyait au travers, et l'on tombait dans la salle qui est dessous. Des murs pleins
    // relient les piliers, avec la matière de ceux-ci, sauf devant l'entrée.
    auto fermer_bas = [&](const Partie& cadre) {
        const Modele* m = modele(cadre.modele.substr(0, cadre.modele.size() - 3));
        if (!m) return;
        const Morceau* beton = nullptr;
        Boite b;
        for (const Morceau& o : m->morceaux) {
            if (majuscules(o.sous_modele) != cadre.modele) continue;
            for (const Sommet& x : o.sommets) b.ajouter(x.p);
            if (majuscules(o.texture).find("_CONC") != std::string::npos) beton = &o;
        }
        if (!beton) return;
        const float y0 = b.min.y, y1 = y0 + ETAGE + 0.05f, x0 = b.min.x + 0.4f, x1 = b.max.x - 0.4f, z0 = b.min.z + 0.4f, z1 = b.max.z - 1.4f;
        const float milieu = (b.min.x + b.max.x) / 2 - 0.2f, demi = 3.2f;
        Morceau w;
        w.sous_modele = beton->sous_modele; w.matiere = beton->matiere; w.programme = beton->programme; w.texture = beton->texture; w.normales = true;
        auto pan = [&](V3 p, V3 q) {                       // vu de dehors, de p à q ; doublé, pour ne pas voir au travers depuis la salle
            const V3 d = unite(q - p), n{d.z, 0, -d.x};
            const float l = std::sqrt(scal(q - p, q - p));
            for (int face = 0; face < 2; face++) {
                const uint32_t k = uint32_t(w.sommets.size());
                for (int c = 0; c < 4; c++) {
                    Sommet x = beton->sommets[0];
                    x.p = c & 1 ? q : p;
                    x.p.y = c & 2 ? y1 : y0;
                    if (face) x.p = x.p + n * -0.25f;
                    x.n = face ? n * -1.f : n;
                    x.u = (c & 1 ? l : 0) / 4; x.v = c & 2 ? 0 : 1.25f;
                    w.sommets.push_back(x);
                }
                for (uint32_t i : face ? std::array<uint32_t, 6>{0, 2, 1, 1, 2, 3} : std::array<uint32_t, 6>{0, 1, 2, 1, 3, 2}) w.indices.push_back(k + i);
            }
        };
        pan({x0, 0, z0}, {x1, 0, z0}); pan({x1, 0, z0}, {x1, 0, z1}); pan({x0, 0, z1}, {x0, 0, z0});
        pan({x1, 0, z1}, {milieu + demi, 0, z1}); pan({milieu - demi, 0, z1}, {x0, 0, z1});
        a.plein = true; a.petit = false; a.vitres = false;
        a.ajouter(w, tex(*beton), cadre.pose);
    };
    std::map<std::string, std::string> sieges;
    for (size_t e = 0; e < etiquettes.size(); e++) {
        if (lire_compose(v, etiquettes, e, &original, compose)) {
            original = compose;
            e += compose.parties.size();
            if (compose.nom.find("RFACCESS") != std::string::npos) {
                Quartier::Acces x{compose.nom, {compose.pose.m[3][0], compose.pose.m[3][1], compose.pose.m[3][2]}, {}};
                int trouves = 0;
                for (const Partie& y : compose.parties) if (!y.nom.compare(0, 12, "SPAWNPOINT_0") && y.nom[12] >= '1' && y.nom[12] <= '4') { x.points[y.nom[12] - '1'] = {y.pose.m[3][0], y.pose.m[3][1], y.pose.m[3][2]}; trouves++; }
                if (trouves == 4) q.acces.push_back(x);
            }
            if (detail) asseoir(q, compose.classe, compose.pose);
            // Les parties sont posées par rapport au cadre. Un seul bâtiment a un cadre décalé (H76) : sans cela, sa porte était enterrée.
            bool condamnee = false;                       // sa porte ne mène nulle part : elle reste fermée
            for (const Partie& x : compose.parties) if (x.nom == "FRAME") {
                const V3 o{x.pose.m[3][0] - compose.pose.m[3][0], x.pose.m[3][1] - compose.pose.m[3][1], x.pose.m[3][2] - compose.pose.m[3][2]};
                if (scal(o, o) < 1) break;
                fermer_bas(x);
                condamnee = true;
                for (Partie& y : compose.parties) if (y.nom != "FRAME") for (int k = 0; k < 3; k++) y.pose.m[3][k] += k == 0 ? o.x : k == 1 ? o.y : o.z;
                break;
            }
            // Une porte : son script est « DOOR_MEGA », même quand le fichier ne le redit pas.
            auto a_partie = [&](const char* n) { return std::any_of(compose.parties.begin(), compose.parties.end(), [&](const Partie& x) { return x.nom == n; }); };
            if (compose.classe.empty() && a_partie("TRIG_ENTER") && a_partie("TRIG_EXIT") && (a_partie("DOOR") || a_partie("DOOR01"))) compose.classe = original.classe = "DOOR_MEGA";
            if (condamnee) compose.classe.clear();
            const bool porte = compose.classe == "DOOR_MEGA", tout = !porte && (!compose.classe.empty() || est_souterrain(nom));
            auto bouge = [&](const Partie& x) { return tout || (porte && !x.nom.compare(0, 4, "DOOR")); };
            const bool vivant = detail && (porte || tout) && compose.parties.size() <= 32;
            if (vivant) animer(compose, bouge);
            if (vivant && !porte && !compose.classe.empty() && !q.scripts_objets.count(compose.classe))
                for (Fond* f : ordre_) if (const Ressource* r = f->p.trouver(compose.classe, R_SCRIPT)) { const Vue w = f->p.vue(*r); q.scripts_objets[compose.classe].assign(w.d, w.d + w.n); break; }
            for (const Partie& x : compose.parties) {
                if (vivant && bouge(x)) continue;
                if (!compose.visible || !x.visible || x.modele.empty() || x.nom == "NIGHTLIGHT") continue;
                if (x.sorte == 0x17) { if (detail) q.effets.push_back({x.modele, x.pose}); continue; }
                // Le jeu ne dessine pas l'envers des faces : un panneau « ouvert » tourné vers l'intérieur ne se voit pas de la rue.
                auto dedans = [&](float k) {
                    const V3 p = x.pose.point({0, 0, k});
                    return std::any_of(q.immeubles.begin(), q.immeubles.end(), [&](const Immeuble& b) { return dans_emprise(b, p); });
                };
                if (x.nom == "SIGN" && dedans(1) && !dedans(-1)) continue;
                poser(x.modele.substr(0, x.modele.size() - 3), x.pose, nullptr, std::atoi(x.modele.c_str() + x.modele.size() - 3), true);
                q.entites++;
            }
            continue;
        }
        if (etiquettes[e].partie()) continue;
        const size_t p = etiquettes[e].p, fin = std::min(e + 1 < etiquettes.size() ? etiquettes[e + 1].p : v.n, p + 0x800);
        const std::string& n = etiquettes[e].nom;
        // La matrice suit un en-tête de longueur variable : de 0xD0 (réservoirs) à 0xE0 (lampadaires, feux) et plus.
        M4 m;
        size_t place = 0;
        // Un simple repère (« SPAWNPOINT ») a un en-tête plus court : 0x90.
        for (size_t essai : {0xD0, 0xE0, 0xF0, 0x100, 0x110, 0x120, 0x90, 0xA0, 0xB0, 0xC0}) {
            if (place || p + essai + 64 > fin) continue;
            bool bon = true;
            for (int i = 0; i < 4; i++)
                for (int k = 0; k < 4; k++) {
                    m.m[i][k] = v.f32(p + essai + size_t(i * 4 + k) * 4);
                    bon = bon && std::isfinite(m.m[i][k]) && std::fabs(m.m[i][k]) < 20000;
                }
            for (int i = 0; i < 3; i++) {
                V3 l{m.m[i][0], m.m[i][1], m.m[i][2]};
                bon = bon && std::fabs(scal(l, l) - 1) < 0.05f && std::fabs(m.m[i][3]) < 0.01f;
            }
            if (bon && std::fabs(m.m[3][3] - 1) < 0.01f) place = essai;
        }
        std::string souche = n, cherche;
        while (!souche.empty() && souche.back() >= '0' && souche.back() <= '9') souche.pop_back();
        if (place) q.reperes.push_back({n, m});
        if (v.texte(p + 0x90, 3) == "PS_") { if (place && detail) q.effets.push_back({v.texte(p + 0x90, 28), m}); continue; }
        if (place && detail) {
            std::string& c = sieges[souche];                 // la classe n'est écrite que sur le premier d'une série
            for (size_t s = p + 0x40; s + 24 <= fin && c.empty(); s += 4) for (const Assise& a : ASSISES) if (v.texte(s, 24) == a.classe) c = a.classe;
            asseoir(q, c, m);
        }
        const bool manie = detail && manie_par_script(n);
        if (!place || (!etiquettes[e].visible() && !manie)) continue;
        int rang = 0;
        // Le nom du sous-modèle : en capitales 0x20 après « SIMPLE », ou en minuscules après son empreinte.
        for (size_t s = p + 0x100; s + 0x60 <= fin && cherche.empty(); s += 4) {
            if (v.u32(s) != 0x504D4953 || v.texte(s, 8) != "SIMPLE") continue;
            for (size_t d : {0x20, 0x24, 0x44}) {
                std::string t = majuscules(v.texte(s + d, 28));
                if (cherche.empty() && t.size() > 4 && modele(t.substr(0, t.size() - 3))) cherche = connus[souche] = t;
            }
        }
        if (cherche.empty() && connus.count(souche)) cherche = connus[souche];
        if (!cherche.empty()) { rang = std::atoi(cherche.c_str() + cherche.size() - 3); cherche.resize(cherche.size() - 3); }
        else if (modele(n)) cherche = n;
        else {
            // F50_S_TRFFLITEA17, LIBERTY : on retire ou on ajoute le nom du quartier
            std::string s = souche;
            if (commence(s, "ENT_")) s = s.substr(4);
            if (commence(s, (nom + "_").c_str())) s = s.substr(nom.size() + 1);
            while (!s.empty() && s.back() == '_') s.pop_back();
            const size_t lampe = s.find("TLAMP"), feu = s.find("TRFFLITE");
            const std::string eclairage = lampe != std::string::npos ? "S_STR" + s.substr(lampe) : feu != std::string::npos ? "S_TRFFLITEA" : "";
            // Dernier recours, d'après les noms employés ailleurs : réservoirs d'eau et piles du pont de Queensboro.
            const size_t r = s.find("RF_TANK"), pont = s.find("QBSUPPORT"), bande = s.find("S" + lettre + "_");
            const std::string cuve = r != std::string::npos ? "S" + lettre + "_RFW" + s.substr(r + 3) : "";
            const std::string pile = pont != std::string::npos ? nom + "_QBBRIDGE" + s.substr(pont + 2) : "";
            const std::string partage = bande != std::string::npos ? s.substr(bande) : "";
            for (const std::string& essai : {s, nom + "_" + s, "S" + s, "S_" + s, "S" + lettre + "_" + s, cuve, pile, partage, eclairage})
                if (cherche.empty() && !essai.empty() && modele(essai)) cherche = essai;
        }
        if (cherche.empty()) { q.objets_absents++; continue; }
        if (manie) {
            Compose c;
            char num[16];
            std::snprintf(num, sizeof num, "%03d", rang);
            c.nom = n; c.pose = m; c.visible = etiquettes[e].visible();
            Partie x;
            x.nom = n; x.modele = cherche + num; x.pose = m; x.visible = true; x.sorte = 3;
            c.parties.push_back(x);
            animer(c, [](const Partie&) { return true; });
        } else poser(cherche, m, nullptr, rang);
        q.entites++;
    }
    for (size_t i = 0; i < q.immeubles.size(); i++) {
        if (q.immeubles[i].ouvert <= 0) continue;
        const bool entree = std::any_of(q.decors.begin(), q.decors.end(), [&](const auto& d) {
            if (d->objet.classe != "DOOR_MEGA") return false;
            for (const Partie& x : d->objet.parties) if (!x.nom.compare(0, 4, "DOOR")) for (float k : {-1.2f, 0.f, 1.2f}) if (dans_emprise(q.immeubles[i], x.pose.point({0, 0, k}))) return true;
            return false;
        });
        Solide porte;
        std::vector<V3> pans;
        const bool mure = boucher_bas(*q.solide, q.immeubles, i, entree ? &porte : nullptr, &pans) > 0;
        if (mure && !entree && i < habits.size() && habits[i].mur && !habits[i].texture.empty()) {
            // Une image par étage de 5 m ; en largeur, la même échelle que sur le reste de la façade.
            const Morceau& o = *habits[i].mur;
            float echelle = 0.2f;
            for (size_t k = 0; k + 1 < o.sommets.size(); k++) {
                const V3 d = o.sommets[k + 1].p - o.sommets[k].p;
                const float l = std::hypot(d.x, d.z), du = std::fabs(o.sommets[k + 1].u - o.sommets[k].u);
                if (l > 2 && du > 0.01f) { echelle = du / l; break; }
            }
            Morceau w;
            w.sous_modele = o.sous_modele; w.matiere = o.matiere; w.programme = o.programme; w.normales = true;
            for (size_t k = 0; k + 3 < pans.size(); k += 4) {
                const V3 d = unite(pans[k + 1] - pans[k]);
                V3 n{-d.z, 0, d.x};
                const V3 c = (pans[k] + pans[k + 1]) * 0.5f - V3{q.immeubles[i].base.x, 0, q.immeubles[i].base.z};
                if (n.x * c.x + n.z * c.z < 0) n = n * -1.f;
                const uint32_t debut = uint32_t(w.sommets.size());
                for (int j = 0; j < 4; j++) {
                    Sommet x = o.sommets[0];
                    x.p = pans[k + size_t(j)] - n * 0.05f;                 // derrière les faces du jeu, s'il en reste
                    x.n = n;
                    x.u = scal(x.p, d) * echelle; x.v = 1 - x.p.y / ETAGE;
                    w.sommets.push_back(x);
                }
                const V3 r = vect(w.sommets[debut + 1].p - w.sommets[debut].p, w.sommets[debut + 2].p - w.sommets[debut].p);
                for (uint32_t j : scal(r, n) > 0 ? std::array<uint32_t, 6>{0, 1, 2, 1, 3, 2} : std::array<uint32_t, 6>{0, 2, 1, 1, 2, 3}) w.indices.push_back(debut + j);
            }
            a.plein = false;                              // les chocs sont déjà posés
            a.petit = false;
            a.ajouter(w, habits[i].texture, M4());
        }
        if (mure) q.murs_sans_image++;
        if (entree) q.bouchons.push_back({q.immeubles[i], porte.avant_rangement()});
    }
    q.solide->ranger();
    q.mobilier->ranger();
    a.peindre();
    for (Lot& l : q.lots) trancher(l);
    rassembler_images(q);
    ranger(nom);
    return true;
}

// Une feuille (un journal, une affiche) est faite de deux faces dos à dos, exactement au même endroit. Le jeu ne tirait que
// celle qui regarde la caméra ; nous tirons les deux : on les écarte donc de trois millimètres, chacune de son côté.
void decoller_les_faces(std::vector<Lot>& lots) {
    constexpr float SENS_FACE = -0.003f;                    // sur la PS2, une face se voit du côté opposé à son produit vectoriel
    struct Face { size_t lot, i; V3 n; };
    std::map<std::array<int, 9>, std::vector<Face>> ici;
    size_t total = 0;
    for (const Lot& l : lots) total += l.indices.size();
    if (total > 1200) return;
    for (size_t k = 0; k < lots.size(); k++) {
        const Lot& l = lots[k];
        for (size_t i = 0; i + 2 < l.indices.size(); i += 3) {
            std::array<V3, 3> p;
            std::array<std::array<int, 3>, 3> c;
            for (size_t j = 0; j < 3; j++) {
                const SommetRendu& v = l.sommets[l.indices[i + j]];
                p[j] = {v.x, v.y, v.z};
                c[j] = {int(std::lround(v.x * 1000)), int(std::lround(v.y * 1000)), int(std::lround(v.z * 1000))};
            }
            std::sort(c.begin(), c.end());
            const V3 a = p[1] - p[0], b = p[2] - p[0], n{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
            ici[{c[0][0], c[0][1], c[0][2], c[1][0], c[1][1], c[1][2], c[2][0], c[2][1], c[2][2]}].push_back({k, i, n});
        }
    }
    std::map<std::pair<size_t, uint16_t>, V3> ecart;
    for (const auto& x : ici) for (size_t i = 0; i < x.second.size(); i++) for (size_t j = 0; j < i; j++) {
        const Face &f = x.second[i], &g = x.second[j];
        if (scal(f.n, g.n) >= 0) continue;
        for (const Face* q : {&f, &g}) for (size_t e = 0; e < 3; e++) { V3& v = ecart[{q->lot, lots[q->lot].indices[q->i + e]}]; v = v + q->n; }
    }
    for (const auto& x : ecart) {
        const float d = std::sqrt(scal(x.second, x.second));
        if (d < 1e-6f) continue;
        SommetRendu& v = lots[x.first.first].sommets[x.first.second];
        v.x += x.second.x * SENS_FACE / d; v.y += x.second.y * SENS_FACE / d; v.z += x.second.z * SENS_FACE / d;
    }
}

}  // namespace sm2
