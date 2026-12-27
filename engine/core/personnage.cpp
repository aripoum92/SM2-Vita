#include "personnage.hpp"
#include "garde_robe.hpp"
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif
#include <algorithm>

namespace sm2 {

namespace {
// Quatre réels d'un coup : l'unité NEON de la Vita, ou une écriture ordinaire ailleurs.
#ifdef __ARM_NEON
using Quatre = float32x4_t;
inline Quatre quatre(float v) { return vdupq_n_f32(v); }
inline Quatre lire4(const float* p) { return vld1q_f32(p); }
inline void ecrire4(float* p, Quatre v) { vst1q_f32(p, v); }
inline Quatre plus_fois(Quatre a, Quatre b, float k) { return vmlaq_n_f32(a, b, k); }
#else
struct Quatre { float v[4]; };
inline Quatre quatre(float v) { return {{v, v, v, v}}; }
inline Quatre lire4(const float* p) { return {{p[0], p[1], p[2], p[3]}}; }
inline void ecrire4(float* p, const Quatre& q) { for (int i = 0; i < 4; i++) p[i] = q.v[i]; }
inline Quatre plus_fois(Quatre a, const Quatre& b, float k) { for (int i = 0; i < 4; i++) a.v[i] += b.v[i] * k; return a; }
#endif
}  // namespace

namespace {
std::string minuscules(std::string s) {
    for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32;
    return s;
}

// Cherche un squelette par son nom dans une suite de paquets.
bool trouver_squelette(Archive& a, const std::vector<std::string>& paquets, const std::string& nom, Squelette& s) {
    for (const std::string& n : paquets) {
        const auto tenu = a.existe(n) ? a.partage(n) : nullptr;
        if (!tenu) continue;
        const Paquet& p = *tenu;
        for (const Ressource& r : p.ressources)
            if (r.type == R_SQUELETTE && p.vue(r).texte(0xC, 32) == nom) return s.lire(p.vue(r));
    }
    return false;
}
}  // namespace

bool Personnage::charger(Archive& a, const std::string& paquet, const std::string& modele, const std::string& nom_squelette, const Squelette* donne) {
    const auto tenu = a.partage(paquet);
    if (!tenu) return false;
    const Paquet& p = *tenu;
    const Ressource* r = p.trouver(modele, R_MODELE);
    Modele m;
    if (!r || !lire_modele(modele, p.vue(*r), m) || m.liaison.empty()) return false;
    const std::string propre = minuscules(modele), voulu = nom_squelette.empty() ? propre : nom_squelette;
    if (donne) squelette = *donne;
    else if (!trouver_squelette(a, {paquet, "GAME", "CITY"}, voulu, squelette)) return false;
    Squelette s;
    // Les tenues du héros (Peter Parker, sans masque) n'ont pas de squelette à elles : elles sont faites pour le sien.
    if (voulu == propre || !trouver_squelette(a, {paquet, "CITY", "GAME"}, propre, s)) {
        suite_ = squelette.relier(m.liaison);
        if (suite_.empty()) return false;
        // Deux os du modèle pour un seul du squelette : le second suit rigidement le premier.
        for (int x : suite_) inverse_.push_back(inverse_rigide(m.liaison[size_t(std::find(suite_.begin(), suite_.end(), x) - suite_.begin())]));
    } else {
        // Les os du modèle se nomment d'après son propre squelette ; on les retrouve dans celui des animations.
        const std::vector<int> suite = s.relier(m.liaison);
        if (suite.empty()) return false;
        std::vector<int> modele_de(squelette.os.size(), -1);
        for (size_t i = 0; i < suite.size(); i++) {
            // Un os sans équivalent (doigt, bout du pied) suit rigidement son premier parent connu.
            int o = suite[i], cible = -1;
            while (o >= 0 && (cible = squelette.trouver(s.os[size_t(o)].nom)) < 0) o = s.os[size_t(o)].parent;
            if (cible < 0) return false;
            const size_t porteur = size_t(std::find(suite.begin(), suite.end(), o) - suite.begin());
            suite_.push_back(cible);
            inverse_.push_back(inverse_rigide(m.liaison[porteur]));
            modele_de[size_t(cible)] = int(porteur);
        }
        // Longueurs du modèle : ses membres ne s'étirent pas.
        for (size_t i = 0; i < squelette.os.size(); i++) {
            const int p = squelette.os[i].parent;
            if (p < 0 || modele_de[i] < 0 || modele_de[size_t(p)] < 0) continue;
            const M4 local = m.liaison[size_t(modele_de[i])] * inverse_rigide(m.liaison[size_t(modele_de[size_t(p)])]);
            squelette.os[i].decalage = {local.m[3][0], local.m[3][1], local.m[3][2]};
        }
    }

    // Un niveau de détail par sous-modèle ; un lot par maillage.
    std::vector<std::string> noms;
    for (Morceau& o : m.morceaux) {
        if (o.attaches.size() != o.sommets.size() || o.sommets.empty() || o.sommets.size() > 65535) continue;
        size_t k = size_t(std::find(noms.begin(), noms.end(), o.sous_modele) - noms.begin());
        if (k == noms.size()) { noms.push_back(o.sous_modele); niveaux_.push_back({}); }
        o.ranger_facons();
        niveaux_[k].morceaux.push_back(std::move(o));
    }
    if (niveaux_.empty()) return false;

    // Textures : celles du paquet, puis celles des paquets communs. Une liste « _ifl » donne sa première image.
    std::vector<std::shared_ptr<const Paquet>> communs(1, tenu);
    for (const char* n : {"GAME", "CITY"}) if (auto q = a.partage(n)) communs.push_back(std::move(q));
    auto prendre = [&](const std::string& nom, Image& im) {
        for (const auto& c : communs) {
            const Paquet& q = *c;
            const Ressource* t = q.trouver(nom, R_TEXTURE);
            if (t && lire_texture(q.vue(*t), im) == Lecture::OK) return true;
        }
        for (const auto& c : communs)
            for (const Ressource& t : c->ressources) {
                const Paquet& q = *c;
                if (t.type != R_TEXTURE_MULTI) continue;
                std::vector<std::pair<std::string, Image>> v;
                if (lire_texture_multi(q.vue(t), v) != Lecture::OK) continue;
                for (auto& x : v) if (x.first == nom) { im = std::move(x.second); return true; }
            }
        return false;
    };
    for (Niveau& n : niveaux_)
        for (Morceau& o : n.morceaux) {
            o.texture = majuscules(o.texture);
            if (!listes_.count(o.texture))          // une liste d'images porte le nom de la texture : ce sont les variantes
                for (const auto& c : communs)
                    if (const Ressource* t = c->trouver(o.texture, R_LISTE)) {
                        const std::string l = majuscules(c->vue(*t).texte(0, 1024));
                        for (size_t d = 0; d < l.size();) {
                            const size_t f = l.find(".TGA", d);
                            if (f == std::string::npos) break;
                            while (d < f && l[d] <= ' ') d++;
                            listes_[o.texture].push_back(l.substr(d, f - d));
                            d = f + 4;
                        }
                        variantes_ = std::max(variantes_, int(listes_[o.texture].size()));
                        break;
                    }
            for (const std::string& nom : listes_.count(o.texture) ? listes_[o.texture] : std::vector<std::string>{o.texture}) {
                bool deja = nom.empty();
                for (auto& i : images) deja |= i.first == nom;
                for (auto& i : textures_absentes) deja |= i == nom;
                if (deja) continue;
                auto im = std::make_shared<Image>();
                if (prendre(nom, *im)) images.push_back({nom, im}); else textures_absentes.push_back(nom);
            }
        }
    static_cast<Corps&>(*this) = nouveau_corps(0);
    return !lots.empty();
}

Corps Personnage::nouveau_corps(int niveau, int variante) const {
    Corps c;
    if (niveaux_.empty()) return c;
    c.niveau = std::min(std::max(niveau, 0), int(niveaux_.size()) - 1);
    c.variante = std::max(variante, 0);
    for (const Morceau& m : niveaux_[size_t(c.niveau)].morceaux) {
        Lot l;
        auto v = listes_.find(m.texture);
        l.texture = v == listes_.end() || v->second.empty() ? m.texture : v->second[size_t(c.variante) % v->second.size()];
        // Verres de lunettes, fourrure, haillons : les points invisibles de l'image sont des trous. Pour les matières qui brillent
        // (« smcharenv »), ce même canal dit la force du reflet, sauf sur les lunettes de Peter.
        if (!m.programme.compare(0, 9, "character") || l.texture == "PETER_GLASSES")
            for (const auto& i : images) if (i.first == l.texture && i.second->decoupee) l.melange = Melange::DECOUPE;
        for (const Sommet& s : m.sommets) l.sommets.push_back({s.p.x, s.p.y, s.p.z, s.u, s.v, {128, 128, 128, 255}});
        l.indices.assign(m.indices.begin(), m.indices.end());
        c.lots.push_back(std::move(l));
    }
    return c;
}

int Personnage::prendre_animations(Archive& a, const std::string& paquet, const std::vector<std::string>& noms) {
    const auto tenu = a.partage(paquet);
    if (!tenu) return 0;
    const Paquet& p = *tenu;
    int n = 0;
    for (const Ressource& r : p.ressources) {
        if (r.type != R_ANIMATION || animations_.count(r.nom)) continue;
        if (!noms.empty() && std::find(noms.begin(), noms.end(), r.nom) == noms.end()) continue;
        if (p.vue(r).texte(0x4C, 0x20) != squelette.nom) continue;
        Animation x;
        if (!x.lire(p.vue(r), squelette)) continue;
        animations_.emplace(r.nom, std::move(x));
        n++;
    }
    return n;
}

const Animation* Personnage::animation(const std::string& nom) const {
    auto i = animations_.find(nom);
    return i == animations_.end() ? nullptr : &i->second;
}

size_t Corps::triangles() const {
    size_t n = 0;
    for (const Lot& l : lots) n += l.indices.size() / 3;
    return n;
}

bool Personnage::vetir(int n) {
    if (n == tenue_ || images.empty() || niveaux_.empty()) return false;
    if (origine_.first.empty()) origine_ = images[0];
    const std::string avant = images[0].first;
    if (auto im = n >= NB_PEINTES ? reteindre(n, *origine_.second) : peindre_tenue(n, niveaux_[0].morceaux, origine_.second->l, origine_.second->h)) images[0] = {"TENUE_" + std::to_string(n), im};
    else images[0] = origine_;
    for (Niveau& v : niveaux_) for (Morceau& m : v.morceaux) if (m.texture == avant) m.texture = images[0].first;
    for (Lot& l : lots) if (l.texture == avant) l.texture = images[0].first;
    tenue_ = n;
    return true;
}

void Personnage::habiller(const float* trame, const M4& place, const Lumiere& lum, Corps& corps) const {
    if (niveaux_.empty()) return;
    const std::vector<Morceau>& morceaux = niveaux_[size_t(std::min(corps.niveau, int(niveaux_.size()) - 1))].morceaux;
    squelette.poser(trame, corps.os);
    std::vector<M4> mat(suite_.size());
    for (size_t i = 0; i < suite_.size(); i++) mat[i] = inverse_[i] * corps.os[size_t(suite_[i])] * place;
    const V3 soleil = unite(lum.soleil);
    const float ECLAT = 1.45f * 128;       // réglé à l'œil : il doit se détacher des façades
    const float fond[4] = {lum.ambiant.x * ECLAT, lum.ambiant.y * ECLAT, lum.ambiant.z * ECLAT, 0};
    const float plein[4] = {lum.direct.x * ECLAT, lum.direct.y * ECLAT, lum.direct.z * ECLAT, 0};
    // Les sommets tirés de la même façon partagent leur matrice : dix fois moins de mélanges que de sommets.
    // La lumière passe dans le repère de l'os : deux produits par normale, sans la tourner.
    struct Prise { float m[4][4], lum[3][2]; };                // `lum` : par axe, sa part vers le soleil et vers le haut
    std::vector<Prise> prises;
    const Quatre qf = lire4(fond), qp = lire4(plein), base = plus_fois(quatre(0), qf, 0.75f), hausse = plus_fois(quatre(0), qf, 0.25f);
    for (size_t k = 0; k < corps.lots.size() && k < morceaux.size(); k++) {
        const Morceau& m = morceaux[k];
        const std::vector<Attaches>& facons = m.facons;
        if (m.facon.size() != m.sommets.size()) continue;
        prises.resize(facons.size());
        for (size_t f = 0; f < facons.size(); f++) {
            const Attaches& t = facons[f];
            Quatre l[4] = {quatre(0), quatre(0), quatre(0), quatre(0)};
            float total = 0;
            for (int c = 0; c < 4; c++) total += t.poids[c];
            for (int c = 0; c < 4; c++) {
                if (!t.poids[c]) continue;
                const M4& y = mat[t.os[c]];
                const float w = t.poids[c] / total;
                for (int q = 0; q < 4; q++) l[q] = plus_fois(l[q], lire4(y.m[q]), w);
            }
            Prise& p = prises[f];
            for (int q = 0; q < 4; q++) ecrire4(p.m[q], l[q]);
            for (int q = 0; q < 3; q++) { p.lum[q][0] = p.m[q][0] * soleil.x + p.m[q][1] * soleil.y + p.m[q][2] * soleil.z; p.lum[q][1] = p.m[q][1]; }
        }
        SommetRendu* sortie = corps.lots[k].sommets.data();
        const Sommet* entree = m.sommets.data();
        const uint16_t* facon = m.facon.data();
        const size_t n = m.sommets.size();
        uint16_t avant = 0xFFFF;
        const Prise* x = nullptr;
        Quatre r0 = quatre(0), r1 = r0, r2 = r0, r3 = r0;
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
        static_assert(offsetof(Sommet, n) == 12, "place et normale se suivent");
        const float seuils[2] = {0, -1};
        const float32x2_t mini = vld1_f32(seuils);
        float32x2_t l0 = vdup_n_f32(0), l1 = l0, l2 = l0;
#endif
        for (size_t i = 0; i < n; i++) {
            if (facon[i] == 0xFFFF) continue;                    // tiré par aucun os
            const bool autre = facon[i] != avant;
            if (autre) {
                avant = facon[i];
                x = &prises[avant];
                r0 = lire4(x->m[0]); r1 = lire4(x->m[1]); r2 = lire4(x->m[2]); r3 = lire4(x->m[3]);
            }
            const Sommet& s = entree[i];
            SommetRendu& o = sortie[i];
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
            if (autre) { l0 = vld1_f32(x->lum[0]); l1 = vld1_f32(x->lum[1]); l2 = vld1_f32(x->lum[2]); }
            const float32x2_t pxy = vld1_f32(&s.p.x), pzn = vld1_f32(&s.p.z), nyz = vld1_f32(&s.n.y);
            const float32x4_t p = vmlaq_lane_f32(vmlaq_lane_f32(vmlaq_lane_f32(r3, r0, pxy, 0), r1, pxy, 1), r2, pzn, 0);
            const float32x2_t v = vmax_f32(vmla_lane_f32(vmla_lane_f32(vmul_lane_f32(l0, pzn, 1), l1, nyz, 0), l2, nyz, 1), mini);
            const uint16x4_t c = vqmovn_u32(vcvtq_u32_f32(vmlaq_lane_f32(vmlaq_lane_f32(base, qp, v, 0), hausse, v, 1)));
            const uint8x8_t b = vqmovn_u16(vcombine_u16(c, c));
            vst1_f32(&o.x, vget_low_f32(p));
            vst1q_lane_f32(&o.z, p, 2);
            vst1_lane_u8(&o.c[0], b, 0); vst1_lane_u8(&o.c[1], b, 1); vst1_lane_u8(&o.c[2], b, 2);
#else
            float p[4], c[4];
            ecrire4(p, plus_fois(plus_fois(plus_fois(r3, r0, s.p.x), r1, s.p.y), r2, s.p.z));
            const float d = s.n.x * x->lum[0][0] + s.n.y * x->lum[1][0] + s.n.z * x->lum[2][0], h = s.n.x * x->lum[0][1] + s.n.y * x->lum[1][1] + s.n.z * x->lum[2][1];
            ecrire4(c, plus_fois(plus_fois(base, qp, std::max(0.f, d)), hausse, std::max(-1.f, h)));
            o.x = p[0]; o.y = p[1]; o.z = p[2];
            for (int q = 0; q < 3; q++) o.c[q] = uint8_t(std::min(255.f, c[q]));
#endif
        }
    }
}

}  // namespace sm2
