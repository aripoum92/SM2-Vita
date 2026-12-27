#include "modele.hpp"
#include <algorithm>

namespace sm2 {

namespace {

// Où chaque programme d'affichage range ses données dans la mémoire du VU1.
// Zone A : 3 cases par sommet, à partir de l'étiquette + 1. Zone B : `pas_b` cases, `decalage` plus loin.
struct Place { char zone; int8_t cas; };       // zone 0 = absent
struct Disposition {
    const char* nom;
    uint8_t pas_b;
    Place pos, uv, couleur, normale;
    bool plan;          // positions x, z seulement
    bool flottant;
    bool arret_pos;     // l'indicateur de nouvelle bande est dans la position elle-même
    uint8_t uv_par_tour;  // unités de texture pour un tour complet
    int echelle;          // unités de position par mètre ; 0 = à déterminer par maillage ; négatif = mètres par unité
    bool os = false;      // zone B, cases 0 et 1 : adresses des 4 matrices et poids
};
constexpr Place RIEN{0, 0};
const Disposition DISPOSITIONS[] = {
    {"smsimple", 1, {'B', 0}, {'A', 0}, {'A', 1}, RIEN, false, false, false, 100, 50},
    {"smlegosimple", 2, {'B', 0}, {'A', 0}, {'B', 1}, {'A', 1}, false, false, false, 20, 0},
    {"smlego", 5, {'B', 1}, {'B', 2}, {'B', 4}, {'B', 0}, false, false, true, 20, 0},
    {"sm_grunge", 2, {'B', 0}, {'A', 0}, {'A', 1}, RIEN, false, false, false, 100, 100},
    {"smtranslucent", 2, {'B', 0}, {'A', 0}, {'A', 1}, {'B', 1}, false, false, false, 100, 100},
    {"smstreet", 2, {'B', 0}, {'B', 1}, RIEN, RIEN, false, false, false, 200, 50},   // bordure dessinée à 0,75 tour : 150 unités
    {"smfxenv", 2, {'B', 0}, {'A', 0}, {'A', 1}, {'B', 1}, false, false, false, 100, 50},
    {"smroof", 1, {'B', 0}, {'A', 0}, RIEN, RIEN, false, false, false, 20, 100},
    {"smglass", 2, {'B', 0}, {'A', 0}, {'A', 1}, {'B', 1}, false, false, false, 100, 100},
    {"smgrass", 2, {'B', 0}, {'A', 0}, {'B', 1}, RIEN, false, false, false, 100, 20},
    {"smshiny", 3, {'B', 0}, {'A', 0}, {'A', 1}, {'B', 1}, false, true, false, 100, 1},
    {"smsign", 2, {'B', 0}, {'A', 0}, {'A', 1}, RIEN, false, true, false, 100, 1},
    {"character", 2, {'A', 2}, {'A', 0}, RIEN, {'A', 1}, false, false, true, 100, 1000, true},
    {"charactermorph", 2, {'A', 2}, {'A', 0}, RIEN, {'A', 1}, false, false, true, 100, 1000, true},
    {"smspidey", 2, {'A', 2}, {'A', 0}, RIEN, {'A', 1}, false, false, true, 100, 1000, true},
    {"smspideymorph", 2, {'A', 2}, {'A', 0}, RIEN, {'A', 1}, false, false, true, 100, 1000, true},
    {"smcharenv", 4, {'B', 2}, {'A', 0}, RIEN, {'B', 3}, false, false, false, 100, 1000, true},
    {"smcharenvmorph", 4, {'B', 2}, {'A', 0}, RIEN, {'B', 3}, false, false, false, 100, 1000, true},
    {"smlowlodsimple", 2, {'B', 0}, {'A', 0}, {'B', 1}, {'A', 1}, false, false, false, 20, 2},
    {"smlowlodstreet", 1, {'B', 0}, {'A', 0}, RIEN, RIEN, true, false, false, 100, 2},
    {"smlowlodground", 1, {'B', 0}, RIEN, RIEN, RIEN, true, false, false, 100, 2},
    {"smcloud", 1, {'B', 0}, {'A', 0}, {'A', 1}, RIEN, false, false, false, 100, -10},
    {"smsky", 1, {'A', 2}, RIEN, {'A', 0}, RIEN, false, true, true, 100, 1},          // la case A1 redonne la même couleur
    {"smstar", 2, {'B', 0}, RIEN, {'A', 1}, RIEN, false, false, false, 100, -20},
    {"smocean", 5, {'B', 0}, {'B', 2}, RIEN, {'B', 1}, false, false, false, 100, 1},
    {"smlowlodtraffic", 1, {'A', 2}, {'A', 0}, RIEN, RIEN, true, false, false, 100, 10},
};

const Disposition* chercher(const std::string& programme) {
    for (const Disposition& d : DISPOSITIONS) if (programme == d.nom) return &d;
    return nullptr;
}

// Le strict nécessaire de l'unité VIF : elle décompresse les lots de sommets dans la mémoire du VU1.
struct Vif {
    int32_t mem[1024][4] = {};
    int32_t ligne[4] = {};
    uint32_t masque = 0;
    int cl = 1, mode = 0;

    void decompresser(uint8_t cmd, int n, uint16_t imm, Vue d) {
        int nc = ((cmd >> 2) & 3) + 1, vl = cmd & 3, taille = vl == 3 ? 2 : (4 >> vl) * nc;
        bool masque_actif = cmd & 16, sans_signe = imm & 0x4000;
        for (int k = 0; k < n; k++) {
            int32_t v[4] = {};
            size_t p = size_t(k) * taille;
            if (vl == 3) {
                uint16_t c = d.u16(p);
                v[0] = (c & 31) << 3; v[1] = ((c >> 5) & 31) << 3; v[2] = ((c >> 10) & 31) << 3; v[3] = (c >> 15) << 7;
            } else {
                for (int c = 0; c < nc; c++) {
                    if (vl == 0) v[c] = d.lire<int32_t>(p + c * 4);
                    else if (vl == 1) v[c] = sans_signe ? d.u16(p + c * 2) : d.lire<int16_t>(p + c * 2);
                    else v[c] = sans_signe ? d.u8(p + c) : int8_t(d.u8(p + c));
                }
                if (nc == 1) v[1] = v[2] = v[3] = v[0];
            }
            int32_t* q = mem[((imm & 0x3FF) + k * cl) & 1023];
            int m = vl == 3 || nc == 1 ? 4 : nc;
            for (int c = 0; c < m; c++) {
                if (masque_actif && (masque >> (2 * c)) & 3) continue;
                if (mode == 1) q[c] = v[c] + ligne[c];
                else if (mode == 2) q[c] = ligne[c] = int32_t(uint32_t(v[c]) + uint32_t(ligne[c]));
                else q[c] = v[c];
            }
        }
    }
};

float reel(int32_t v) { float f; std::memcpy(&f, &v, 4); return std::isfinite(f) && std::fabs(f) < 1e6f ? f : 0; }

// Positions brutes d'abord ; l'échelle est choisie à la fin, d'après la sphère englobante du fichier.
void lire_flux(Vue v, const Disposition& di, Morceau& m) {
    Vif vif;
    int etiquette = -1, nb = 0, decalage = 0;
    for (size_t p = 0; v.contient(p, 4);) {
        uint16_t imm = v.u16(p);
        int n = v.u8(p + 2);
        uint8_t cmd = v.u8(p + 3) & 0x7F;
        p += 4;
        if ((cmd & 0x60) == 0x60) {
            if (!n) n = 256;
            int vn = (cmd >> 2) & 3, vl = cmd & 3;
            if (vl == 3 && vn != 3) break;
            size_t t = size_t(vl == 3 ? 2 : (4 >> vl) * (vn + 1)) * n;
            Vue d = v.sous(p, t);
            if (!d.n) break;
            vif.decompresser(cmd, n, imm, d);
            if ((imm & 0x3FF) == 1 && vn == 1) decalage = d.lire<int32_t>(4);
            if (vn == 0 && vl == 0 && n == 1) { etiquette = imm & 0x3FF; nb = d.u32(0) & 0x7FFF; }
            p += (t + 3) & ~size_t(3);
        } else if (cmd == 0x01) vif.cl = imm & 0xFF;
        else if (cmd == 0x05) vif.mode = imm & 3;
        else if (cmd == 0x20) { vif.masque = v.u32(p); p += 4; }
        else if (cmd == 0x30) { for (int c = 0; c < 4; c++) vif.ligne[c] = v.lire<int32_t>(p + c * 4); p += 16; }
        else if (cmd == 0x31) p += 16;
        else if (cmd == 0x14 || cmd == 0x15 || cmd == 0x17) {
            if (etiquette < 0 || nb > 256) { etiquette = -1; continue; }
            auto lieu = [&](Place q, int i) -> const int32_t* {
                int a = q.zone == 'A' ? etiquette + 1 + q.cas + i * 3 : etiquette + 1 + decalage + q.cas + i * di.pas_b;
                return vif.mem[a & 1023];
            };
            uint32_t base = uint32_t(m.sommets.size());
            int debut = 0;
            bool avant = false;
            for (int i = 0; i < nb; i++) {
                Sommet s;
                const int32_t* q = lieu(di.pos, i);
                bool arret = (di.arret_pos ? q[3] : lieu({'A', 2}, i)[3]) & 0x80;
                if (di.flottant) s.p = {reel(q[0]), reel(q[1]), reel(q[2])};
                else if (di.plan) s.p = {float(q[0]), 0, float(q[1])};
                else s.p = {float(q[0]), float(q[1]), float(q[2])};
                if (di.uv.zone) {
                    q = lieu(di.uv, i);
                    // smshiny : positions en réels, mais textures en entiers. Un réel non nul, relu comme entier, est énorme.
                    auto tour = [&](int32_t x) { return di.flottant && std::abs(x) > 0xFFFF ? reel(x) : float(x) / di.uv_par_tour; };
                    s.u = tour(q[0]);
                    s.v = tour(q[1]);
                }
                if (di.couleur.zone) {
                    q = lieu(di.couleur, i);
                    for (int c = 0; c < 4; c++) s.c[c] = uint8_t(std::min(255, std::max(0, q[c])));
                }
                if (di.normale.zone) {
                    q = lieu(di.normale, i);
                    s.n = unite({(q[0] - 128) / 128.f, (q[1] - 128) / 128.f, (q[2] - 128) / 128.f});
                }
                m.sommets.push_back(s);
                if (di.os) {
                    // Les matrices de la palette finissent à l'adresse 919, quatre cases chacune, à rebours.
                    const int32_t *ad = lieu({'B', 0}, i), *po = lieu({'B', 1}, i);
                    Attaches t;
                    for (int c = 0; c < 4; c++) {
                        int k = int(m.palette.size()) - 1 - (919 - ad[c]) / 4;
                        if (po[c] <= 0 || ad[c] > 919 || k < 0 || k >= int(m.palette.size())) continue;
                        t.os[c] = m.palette[size_t(k)];
                        t.poids[c] = uint8_t(std::min(po[c], 255));
                    }
                    m.attaches.push_back(t);
                }
                if (arret && !avant) debut = i;                       // deux sommets marqués ouvrent une bande
                avant = arret;
                if (i >= 2 && !arret) {
                    uint32_t a = base + i - 2, b = base + i - 1, c = base + i;
                    if ((i - debut) % 2) std::swap(a, b);
                    m.indices.insert(m.indices.end(), {a, b, c});
                }
            }
            etiquette = -1;
        } else if (cmd != 0x00 && cmd != 0x02 && cmd != 0x03 && cmd != 0x04 && cmd != 0x06 && cmd != 0x07 &&
                   cmd != 0x10 && cmd != 0x11 && cmd != 0x13) break;
    }
}

// Chaque programme a son échelle. Seuls les deux programmes « lego » en ont plusieurs (1000 : statue de la Liberté) :
// on garde celle qui remplit le mieux la sphère englobante donnée par le fichier.
void mettre_a_l_echelle(Morceau& m, const Disposition& d) {
    if (d.flottant || m.sommets.empty()) return;
    std::vector<int> choix = {d.echelle};
    if (!d.echelle) choix = {10, 20, 50, 1000};
    auto metres = [](int e) { return e < 0 ? float(-e) : 1.f / float(e); };
    float mieux = 1e30f;
    for (int e : choix) {
        float r = 0;
        for (const Sommet& s : m.sommets) {
            V3 d = s.p * metres(e) - m.centre;
            r = std::max(r, scal(d, d));
        }
        float ecart = std::fabs(std::sqrt(r) / std::max(m.rayon, 1e-4f) - 1);
        if (ecart < mieux) { mieux = ecart; m.echelle = e; }
    }
    for (Sommet& s : m.sommets) s.p = s.p * metres(m.echelle);
}

void normales_des_faces(Morceau& m) {
    for (Sommet& s : m.sommets) s.n = {0, 0, 0};
    for (size_t i = 0; i + 2 < m.indices.size(); i += 3) {
        Sommet &a = m.sommets[m.indices[i]], &b = m.sommets[m.indices[i + 1]], &c = m.sommets[m.indices[i + 2]];
        V3 n = vect(b.p - a.p, c.p - a.p);
        a.n = a.n + n; b.n = b.n + n; c.n = c.n + n;
    }
    for (Sommet& s : m.sommets) s.n = unite(s.n);
}

}  // namespace

bool lire_modele(const std::string& nom, Vue v, Modele& mo) {
    if (v.u32(0) != 0x4D325350) return false;           // « PS2M »
    mo = Modele();
    mo.nom = nom;
    auto texte = [&](uint32_t p) { return p ? v.texte(size_t(p) + 4, 28) : std::string(); };
    struct Matiere { uint32_t nom, genre; std::string programme, texture; int liste; float teinte[3]; uint8_t fusion, moment; };
    int listes = 0;
    std::vector<Matiere> matieres;
    uint32_t n = std::min<uint32_t>(v.u32(8), 4096), table = v.u32(12);
    for (int passe = 0; passe < 2; passe++)
        for (uint32_t i = 0; i < n; i++) {
            size_t e = table + size_t(i) * 12;
            uint32_t sorte = v.u32(e) >> 24, p = v.u32(e + 4), nm = v.u32(e + 8);
            if (sorte == 1 && passe == 0) {
                uint32_t tex = v.u32(p + 0x18);
                std::string t = tex > 1 ? texte(tex) : "";
                bool ifl = t.size() > 4 && majuscules(t.substr(t.size() - 4)) == "_IFL";
                matieres.push_back({nm, v.u32(p + 0x10), texte(v.u32(p + 4)), t, ifl ? listes++ : -1, {1, 1, 1}, 2, 0});
                if (matieres.back().programme == "smtranslucent" && v.contient(p, 0x3C)) {
                    if (const uint32_t f = v.u32(p + 0x28); f >= 2 && f <= 4) matieres.back().fusion = uint8_t(f);
                    if (const uint32_t q = v.u32(p + 0x38); q <= 2) matieres.back().moment = uint8_t(q);
                }
                if (tex == 1)
                    for (int c = 0; c < 3; c++) matieres.back().teinte[c] = std::min(1.f, std::max(0.f, v.f32(p + 0x20 + c * 4)));
            } else if (sorte == 2 && passe == 1) {
                uint32_t nb = std::min<uint32_t>(v.u32(p + 8), 1024), liste = v.u32(p + 12);
                const uint32_t n_os = v.u32(p + 16), o_os = v.u32(p + 20);
                if (mo.liaison.empty() && n_os <= 256 && v.contient(o_os, size_t(n_os) * 64))
                    for (uint32_t k = 0; k < n_os; k++) mo.liaison.push_back(v.lire<M4>(o_os + size_t(k) * 64));
                for (uint32_t k = 0; k < nb; k++) {
                    size_t r = v.u32(liste + size_t(k) * 8 + 4);
                    Morceau m;
                    m.sous_modele = texte(nm);
                    m.matiere = texte(v.u32(r + 0x34));
                    for (const Matiere& a : matieres)
                        if (a.nom == v.u32(r + 0x34)) { m.programme = a.programme; m.texture = a.texture; m.genre = a.genre; m.liste = a.liste; m.fusion = a.fusion; m.moment = a.moment; std::memcpy(m.teinte, a.teinte, sizeof m.teinte); }
                    m.centre = {v.f32(r + 0x20), v.f32(r + 0x24), v.f32(r + 0x28)};
                    m.rayon = v.f32(r + 0x30);
                    const uint32_t n_pal = v.u32(r + 8), o_pal = v.u32(r + 12);
                    if (n_pal <= 256 && v.contient(o_pal, n_pal))
                        for (uint32_t c = 0; c < n_pal; c++) m.palette.push_back(uint8_t(std::min<uint32_t>(v.u8(o_pal + c), n_os ? n_os - 1 : 0)));
                    const Disposition* d = chercher(m.programme);
                    if (!d) { mo.programmes_inconnus++; continue; }
                    lire_flux(v.sous(v.u32(r), size_t(v.u32(r + 4)) * 16), *d, m);
                    mettre_a_l_echelle(m, *d);
                    m.normales = d->normale.zone != 0;
                    if (!m.normales) normales_des_faces(m);
                    if (!m.indices.empty()) mo.morceaux.push_back(std::move(m));
                }
            }
        }
    return true;
}

}  // namespace sm2
