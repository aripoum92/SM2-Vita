#include "rendu.hpp"
#include "gl.hpp"
#include <algorithm>
#include <cstddef>

namespace sm2 {

namespace {

// Boîte entièrement derrière un des plans de la vue ?
bool hors_vue(const Boite& b, const PlanVue* pl, int n) {
    for (int i = 0; i < n; i++) {
        const PlanVue& p = pl[i];
        float x = p.a >= 0 ? b.max.x : b.min.x, y = p.b >= 0 ? b.max.y : b.min.y, z = p.c >= 0 ? b.max.z : b.min.z;
        if (p.a * x + p.b * y + p.c * z + p.d < 0) return true;
    }
    return false;
}

#if defined(__vita__) && !defined(SM2_ESSAI)
// vitaGL range d'abord l'image seule, puis agrandit son bloc pour ses réductions : il relit alors toute la mémoire vidéo, à 18 Mo par seconde.
// Une image de 512 points de côté arrêtait le jeu 57 ms. Ici le bloc a tout de suite sa taille finale : l'agrandir ne coûte plus rien.
bool deposer(int l, int h, const uint8_t* px) {
    if (l < 8 || h < 8 || l > 1024 || h > 1024 || (l & (l - 1)) || (h & (h - 1))) return false;
    uint32_t total = 0;
    int a = l, b = h;
    for (; a > 1 && b > 1; a /= 2, b /= 2) total += uint32_t(std::max(a, 8)) * uint32_t(b) * 4;
    total += uint32_t(std::max(a, 8)) * uint32_t(b) * 4;
    void* bloc = vglAlloc(total, VGL_MEM_VRAM);
    if (!bloc) bloc = vglAlloc(total, VGL_MEM_RAM);
    if (!bloc) return false;
    static const uint8_t rien[8 * 8 * 4] = {};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, rien);
    void* petit = vglGetTexDataPointer(GL_TEXTURE_2D);
    SceGxmTexture* t = vglGetGxmTexture(GL_TEXTURE_2D);
    if (!petit || !t) { vglFree(bloc); return false; }
    std::memcpy(bloc, px, size_t(l) * size_t(h) * 4);
    const SceGxmTextureFormat f = sceGxmTextureGetFormat(t);
    if (sceGxmTextureInitLinear(t, bloc, f, unsigned(l), unsigned(h), 1) < 0) { vglFree(bloc); return false; }
    vglOverloadTexDataPointer(GL_TEXTURE_2D, bloc);
    vglFree(petit);
    return true;
}
#else
[[maybe_unused]] bool deposer(int, int, const uint8_t*) { return false; }
#endif

#ifndef __vita__
void reduire(Octets& im, int& l, int& h) {
    int l2 = std::max(1, l / 2), h2 = std::max(1, h / 2);
    Octets s(size_t(l2) * h2 * 4);
    for (int y = 0; y < h2; y++)
        for (int x = 0; x < l2; x++) {
            int x1 = std::min(l - 1, x * 2 + 1), y1 = std::min(h - 1, y * 2 + 1);
            for (int c = 0; c < 4; c++) {
                int t = im[(size_t(y * 2) * l + x * 2) * 4 + c] + im[(size_t(y * 2) * l + x1) * 4 + c] +
                        im[(size_t(y1) * l + x * 2) * 4 + c] + im[(size_t(y1) * l + x1) * 4 + c];
                s[(size_t(y) * l2 + x) * 4 + c] = uint8_t((t + 2) / 4);
            }
        }
    im.swap(s);
    l = l2;
    h = h2;
}
#endif

const float CIEL[4] = {0.62f, 0.72f, 0.84f, 1};      // sans les données du ciel
const float EAU_BRUME = 4500, RIVES_BRUME = 7500;     // fin de la brume sur l'eau et le plan lointain, et sur les rives d'en face, à 3 ou 5 km

}  // namespace

namespace { struct PlaceGl { float x, y, z, u, v; }; }      // le début d'un SommetRendu, sans sa couleur

void Rendu::preparer() {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    // Sur PS2, une couleur de 128 laisse la texture inchangée et 255 la double : d'où l'échelle de 2.
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_PRIMARY_COLOR);
    glTexEnvf(GL_TEXTURE_ENV, GL_RGB_SCALE, 2);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glAlphaFunc(GL_GREATER, 0.4f);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    glFogfv(GL_FOG_COLOR, CIEL);
    glClearColor(CIEL[0], CIEL[1], CIEL[2], 1);
}

unsigned Rendu::prendre_texture(const Images& images, const std::string& nom, bool& transparente, bool vitres) {
    auto i = textures_.find(nom);
    if (i == textures_.end()) {
        TextureGl t;
        const Image* im = nullptr;
        for (auto& x : images) if (x.first == nom) im = x.second.get();
        if (im) {
            t.transparente = im->decoupee || im->transparente;
            glGenTextures(1, &t.id);
            glBindTexture(GL_TEXTURE_2D, t.id);
            // La copie ne sert qu'aux quelques images retouchées ici.
            Octets px;
            const bool retouche = (vitres && t.transparente) || nom == "S_NAT_TREESHADOW" || nom == "S_DCL_CRACKS_S";
#ifdef __vita__
            if (retouche) px = im->rgba;
            const uint8_t* source = retouche ? px.data() : im->rgba.data();
#else
            px = im->rgba;
            (void)retouche;
#endif
            if (vitres && t.transparente)                      // vitres noires dans le fichier : un reflet de ciel, choisi à l'œil
                for (size_t i = 0; i < px.size(); i += 4) {
                    const int f = 255 - px[i + 3];
                    px[i] = uint8_t(std::min(255, px[i] + f * 40 / 255));
                    px[i + 1] = uint8_t(std::min(255, px[i + 1] + f * 50 / 255));
                    px[i + 2] = uint8_t(std::min(255, px[i + 2] + f * 64 / 255));
                }
            if (nom == "S_NAT_TREESHADOW" || nom == "S_DCL_CRACKS_S")       // leur alpha dit ce qui reste du sol, pas ce qui le couvre
                for (size_t i = 3; i < px.size(); i += 4) px[i] = uint8_t(255 - px[i]);
            int l = im->l, h = im->h, niveau = 0;
#ifdef __vita__
            const bool pose = deposer(l, h, source);
            const void* bloc = nullptr;
#ifndef SM2_ESSAI
            if (pose) bloc = vglGetTexDataPointer(GL_TEXTURE_2D);
#endif
            if (!pose) glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, l, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, source);
            glGenerateMipmap(GL_TEXTURE_2D);          // vitaGL confie la réduction à la puce graphique
            images_posees[pose ? 0 : 1]++;
#ifndef SM2_ESSAI
            if (pose && vglGetTexDataPointer(GL_TEXTURE_2D) != bloc) images_posees[2]++;
#else
            (void)bloc;
#endif
            t.octets += size_t(l) * h * 16 / 3;
            niveau = 1;
#else
            while (true) {
                glTexImage2D(GL_TEXTURE_2D, niveau, GL_RGBA, l, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                t.octets += size_t(l) * h * 4;
                if (l <= 8 || h <= 8) break;          // au-delà, plus rien à gagner
                reduire(px, l, h);
                niveau++;
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, niveau);
#endif
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, niveau ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            octets_textures += t.octets;
        }
        i = textures_.insert({nom, t}).first;
    }
    i->second.usages++;
    transparente = i->second.transparente;
    return i->second.id;
}

void Rendu::commencer(Quartier q) {
    if (envoi_) verser(size_t(-1));
    envoi_.reset(new Envoi);
    envoi_->q = std::move(q);
    QuartierGl& g = envoi_->g;
    g.boite = envoi_->q.boite;
    for (const Immeuble& b : envoi_->q.immeubles) {
        const float r = 0.5f * std::hypot(b.cote, b.profondeur);
        Boite x;
        x.ajouter({b.base.x - r, 0, b.base.z - r}); x.ajouter({b.base.x + r, b.base.y + b.hauteur, b.base.z + r});
        g.blocs.push_back({b, x});
    }
    g.lots.reserve(envoi_->q.lots.size());
    std::map<uint32_t, uint16_t> rangs;
    for (Lot& l : envoi_->q.lots)
        for (Tranche& t : l.tranches) {
            auto i = rangs.insert({t.cle, uint16_t(g.groupes.size())});
            if (i.second) g.groupes.push_back({});
            t.groupe = i.first->second;
            Boite& b = g.groupes[t.groupe].boite;
            b.ajouter(t.boite.min); b.ajouter(t.boite.max);
        }
}

bool Rendu::verser(size_t budget) {
    if (!envoi_) return true;
    Quartier& q = envoi_->q;
    QuartierGl& g = envoi_->g;
    size_t verse = 0;
    for (; envoi_->lot < q.lots.size() && verse < budget; envoi_->lot++) {
        Lot& l = q.lots[envoi_->lot];
        if (l.indices.empty()) continue;
        LotGl o;
        bool transparente = false;
        const size_t avant = octets_textures;
        o.texture = prendre_texture(q.images, l.texture, transparente, l.melange == Melange::FENETRES);
        verse += octets_textures - avant;
        g.textures.push_back(l.texture);
        o.melange = (l.melange == Melange::DECOUPE || l.melange == Melange::FENETRES) && !transparente ? Melange::OPAQUE : l.melange;
        o.n = int(l.indices.size());
        for (const SommetRendu& s : l.sommets) o.boite.ajouter({s.x, s.y, s.z});
        o.tranches = std::move(l.tranches);
        o.petit = l.petit;
        o.moment = l.moment;
        o.colle = l.melange == Melange::TRANSPARENT && (l.texture == "S_NAT_TREESHADOW" || l.texture.compare(0, 6, "S_DCL_") == 0);
        glGenBuffers(1, &o.sommets);
        glBindBuffer(GL_ARRAY_BUFFER, o.sommets);
        if (l.brut.size() == l.sommets.size()) {           // places et couleurs à part : seules les couleurs changent avec l'heure
            const size_t n = l.sommets.size();
            std::vector<PlaceGl> places(n);
            couleurs_.resize(n * 4);
            for (size_t i = 0; i < n; i++) { const SommetRendu& s = l.sommets[i]; places[i] = {s.x, s.y, s.z, s.u, s.v}; std::memcpy(&couleurs_[i * 4], s.c, 4); }
            glBufferData(GL_ARRAY_BUFFER, n * sizeof(PlaceGl), places.data(), GL_STATIC_DRAW);
            glGenBuffers(1, &o.couleurs);
            glBindBuffer(GL_ARRAY_BUFFER, o.couleurs);
            glBufferData(GL_ARRAY_BUFFER, n * 4, couleurs_.data(), GL_DYNAMIC_DRAW);
            o.version = q.lumiere; o.heure = q.heure;
            o.brut = std::move(l.brut);
            o.teintes = std::move(l.teintes);
        } else glBufferData(GL_ARRAY_BUFFER, l.sommets.size() * sizeof(SommetRendu), l.sommets.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &o.indices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, o.indices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, l.indices.size() * 2, l.indices.data(), GL_STATIC_DRAW);
        o.octets = l.sommets.size() * sizeof(SommetRendu) + l.indices.size() * 2;
        octets_sommets += o.octets;
        verse += o.octets;
        g.lots.push_back(std::move(o));
        l.sommets = {}; l.indices = {};
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    if (envoi_->lot < q.lots.size()) return false;
    const std::string nom = q.nom;
    auto i = quartiers_.find(nom);
    if (i != quartiers_.end()) lacher(i->second);        // après avoir repris les textures communes à l'ancienne version
    quartiers_[nom] = std::move(g);
    envoi_.reset();
    return true;
}

void Rendu::lacher(QuartierGl& g) {
    for (LotGl& l : g.lots) {
        if (l.couleurs) glDeleteBuffers(1, &l.couleurs);
        if (l.neuves) glDeleteBuffers(1, &l.neuves);
        glDeleteBuffers(1, &l.sommets);
        glDeleteBuffers(1, &l.indices);
        octets_sommets -= l.octets;
    }
    for (const std::string& t : g.textures) {
        auto k = textures_.find(t);
        if (k != textures_.end()) k->second.usages--;
    }
    g = QuartierGl();
    a_vider_ = true;
}

// Les couleurs d'un lot sous cette lumière ; `a_part` : dans un second tampon, montré plus tard. Rend le travail fait, en sommets.
size_t Rendu::peindre(LotGl& l, const Lumiere& avec, bool a_part) {
    const size_t n = l.brut.size();
    couleurs_.resize(n * 4);
    eclats_.resize(l.teintes.size() * 4);
    avec.eclats(l.teintes.data(), l.teintes.size(), reinterpret_cast<Eclat*>(eclats_.data()));
    Lumiere::peindre(l.brut.data(), n, reinterpret_cast<const Eclat*>(eclats_.data()), couleurs_.data(), 4);
    if (a_part && !l.neuves) glGenBuffers(1, &l.neuves);
    glBindBuffer(GL_ARRAY_BUFFER, a_part ? l.neuves : l.couleurs);
    glBufferData(GL_ARRAY_BUFFER, n * 4, couleurs_.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    if (a_part) l.version_neuve = avec.version;
    else { l.version = avec.version; l.heure = avec.heure; }
    compte.repeints += int(n);
    return n + l.teintes.size() * 8;                       // une façon d'être éclairé coûte comme huit sommets
}

// Un lot entre dans le champ avec les couleurs d'une autre heure.
void Rendu::a_jour(LotGl& l) {
    if (!l.couleurs || !lumiere_.version || l.version == lumiere_.version) return;
    const bool loin = !l.version || std::fabs(std::remainder(l.heure - lumiere_.heure, 24.f)) > 0.12f;
    if (!loin && !urgence_) return;                        // l'écart ne se voit pas : une prochaine image
    urgence_ -= std::min(urgence_, peindre(l, lumiere_, false));
}

void Rendu::eclairer(const Lumiere& l, bool net) {
    suivante_ = l;
    vague_ = !net;
    if (net) lumiere_ = l;
}

void Rendu::repeindre(size_t reste) {
    const Lumiere& avec = vague_ ? suivante_ : lumiere_;
    if (!avec.version) return;
    for (auto& q : quartiers_)
        for (LotGl& l : q.second.lots) {
            if (!l.couleurs) continue;
            const bool se_voit = l.vu + 1 >= images_;
            if (vague_ ? !se_voit || l.version_neuve == avec.version : l.version == avec.version) continue;
            const size_t fait = peindre(l, avec, vague_);
            if (fait >= reste) return;
            reste -= fait;
        }
    if (vague_) finir_vague();
}

void Rendu::finir_vague() {
    const Lumiere& avec = suivante_;
    for (auto& q : quartiers_)
        for (LotGl& l : q.second.lots) {
            if (l.neuves && l.version_neuve == avec.version) { std::swap(l.couleurs, l.neuves); l.version = avec.version; l.heure = avec.heure; }
            if (l.neuves) { glDeleteBuffers(1, &l.neuves); l.neuves = 0; }
        }
    lumiere_ = suivante_;
    vague_ = false;
}

bool Rendu::prevoir_peinture(size_t reste) {
    fournee_.clear();
    const Lumiere& avec = vague_ ? suivante_ : lumiere_;
    if (!avec.version) return false;
    size_t debut = 0;
    bool plein = false;
    for (auto q = quartiers_.begin(); q != quartiers_.end() && !plein; ++q)
        for (LotGl& l : q->second.lots) {
            if (!l.couleurs || (vague_ ? l.vu + 1 < images_ || l.version_neuve == avec.version : l.version == avec.version)) continue;
            fournee_.push_back({&l, debut});
            debut += l.brut.size() * 4;
            const size_t fait = l.brut.size() + l.teintes.size() * 8;
            if (fait >= reste) { plein = true; break; }
            reste -= fait;
        }
    if (fournee_.empty()) { if (vague_) finir_vague(); return false; }
    lumiere_fournee_ = avec;
    fournee_a_part_ = vague_;
    peintes_.resize(debut);
    return true;
}

void Rendu::calculer_peinture() {
    for (const Fournee& f : fournee_) {
        const LotGl& l = *f.lot;
        eclats_peints_.resize(l.teintes.size() * 4);
        lumiere_fournee_.eclats(l.teintes.data(), l.teintes.size(), reinterpret_cast<Eclat*>(eclats_peints_.data()));
        Lumiere::peindre(l.brut.data(), l.brut.size(), reinterpret_cast<const Eclat*>(eclats_peints_.data()), &peintes_[f.debut], 4);
    }
}

void Rendu::poser_peinture() {
    for (const Fournee& f : fournee_) {
        LotGl& l = *f.lot;
        if (fournee_a_part_ && !l.neuves) glGenBuffers(1, &l.neuves);
        glBindBuffer(GL_ARRAY_BUFFER, fournee_a_part_ ? l.neuves : l.couleurs);
        glBufferData(GL_ARRAY_BUFFER, l.brut.size() * 4, &peintes_[f.debut], GL_DYNAMIC_DRAW);
        if (fournee_a_part_) l.version_neuve = lumiere_fournee_.version;
        else { l.version = lumiere_fournee_.version; l.heure = lumiere_fournee_.heure; }
        compte.repeints += int(l.brut.size());
    }
    if (!fournee_.empty()) glBindBuffer(GL_ARRAY_BUFFER, 0);
    fournee_.clear();
}

void Rendu::retirer(const std::string& nom) {
    if (envoi_ && envoi_->q.nom == nom) { lacher(envoi_->g); envoi_.reset(); }
    auto i = quartiers_.find(nom);
    if (i == quartiers_.end()) return;
    lacher(i->second);
    quartiers_.erase(i);
}

void Rendu::vider_textures_inutiles() {
    if (!a_vider_ || envoi_) return;
    a_vider_ = false;
    for (auto i = textures_.begin(); i != textures_.end();) {
        if (i->second.usages > 0) { ++i; continue; }
        if (i->second.id) glDeleteTextures(1, &i->second.id);
        octets_textures -= i->second.octets;
        i = textures_.erase(i);
    }
}

void Rendu::mobile(const std::string& nom, const std::vector<Lot>& lots, const Images& images, const Boite& boite) {
    QuartierGl& g = mobiles_[nom];
    const bool nouveau = g.lots.empty();
    g.boite = boite;
    if (nouveau) g.lots.resize(lots.size());
    for (size_t i = 0; i < lots.size() && i < g.lots.size(); i++) {
        const Lot& l = lots[i];
        LotGl& o = g.lots[i];
        if (nouveau) {
            bool transparente = false;
            o.texture = prendre_texture(images, l.texture, transparente);
            g.textures.push_back(l.texture);
            o.n = int(l.indices.size());
            o.melange = l.melange;
            glGenBuffers(1, &o.sommets);
            glGenBuffers(1, &o.indices);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, o.indices);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, l.indices.size() * 2, l.indices.data(), GL_STATIC_DRAW);
        }
        glBindBuffer(GL_ARRAY_BUFFER, o.sommets);
        glBufferData(GL_ARRAY_BUFFER, l.sommets.size() * sizeof(SommetRendu), l.sommets.data(), GL_DYNAMIC_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void Rendu::oublier_tout(const std::string& debut) {
    for (auto i = mobiles_.lower_bound(debut); i != mobiles_.end() && !i->first.compare(0, debut.size(), debut);) {
        for (LotGl& l : i->second.lots) { glDeleteBuffers(1, &l.sommets); glDeleteBuffers(1, &l.indices); }
        for (const std::string& t : i->second.textures) { auto k = textures_.find(t); if (k != textures_.end()) k->second.usages--; }
        i = mobiles_.erase(i);
    }
    a_vider_ = true;
}

void Rendu::objet(const Objet& o) {
    if (!o.lots) { oublier(o.nom); return; }
    QuartierGl& g = mobiles_[o.nom];
    if (g.modele != o.modele) {            // l'emplacement change d'occupant ; ses textures restent, elles resserviront
        for (LotGl& l : g.lots) { glDeleteBuffers(1, &l.sommets); glDeleteBuffers(1, &l.indices); }
        g.lots.clear();
    }
    if (g.lots.empty() || g.version != o.version) mobile(o.nom, *o.lots, *o.images, o.boite);
    g.boite = o.boite;
    g.place = o.place;
    g.deplace = true;
    g.modele = o.modele;
    g.version = o.version;
}

void Rendu::foule(const Foule& f) {
    for (const Objet& o : f.objets()) objet(o);
    for (const Ombre& o : f.ombres()) disque(o.centre, {0, 1, 0}, o.rayon, o.noir, o.allonge);
}

void Rendu::effets(const Joueur& j, const Personnage& p, const M4& place, const Terrain& t) {
    if (j.etat == Joueur::FIL) {
        V3 m{};
        int n = 0;
        for (const char* nom : {"bip01 l finger1", "bip01 r finger1"}) {
            const int i = p.squelette.trouver(nom);
            if (i < 0 || size_t(i) >= p.os.size()) continue;
            m = m + V3{p.os[size_t(i)].m[3][0], p.os[size_t(i)].m[3][1], p.os[size_t(i)].m[3][2]};
            n++;
        }
        if (n) {
            const V3 main = place.point(m * (1.f / float(n)));
            const float k = std::min(1.f, j.depuis / 0.12f);      // le fil part de la main
            const uint8_t blanc[4] = {126, 126, 128, 235};
            toile(main, main + (j.attache - main) * k, 0.24f);
        }
    }
    Impact i;
    const V3 sens = j.etat == Joueur::MUR ? j.haut : V3{0, 1, 0};
    const bool la = j.etat == Joueur::MUR ? t.collision.rayon(j.pieds + sens * 0.5f, sens * -1.f, 1.5f, i) : t.sol(j.pieds + V3{0, 0.8f, 0}, 40, i);
    if (la) {
        const float h = std::max(0.f, i.distance - 0.8f);
        disque(i.point + i.normale * 0.04f, i.normale, 0.55f + h * 0.02f, uint8_t(std::max(30.f, 130 - h * 4)));
    }
}

void Rendu::lier(const LotGl& l) {
    if (l.texture) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, l.texture); }
    else glDisable(GL_TEXTURE_2D);
    glBindBuffer(GL_ARRAY_BUFFER, l.sommets);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, l.indices);
    const int pas = int(l.couleurs ? sizeof(PlaceGl) : sizeof(SommetRendu));
    glVertexPointer(3, GL_FLOAT, pas, reinterpret_cast<const void*>(offsetof(SommetRendu, x)));
    glTexCoordPointer(2, GL_FLOAT, pas, reinterpret_cast<const void*>(offsetof(SommetRendu, u)));
    if (l.couleurs) {
        glBindBuffer(GL_ARRAY_BUFFER, l.couleurs);
        glColorPointer(4, GL_UNSIGNED_BYTE, 4, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, l.sommets);
    } else glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SommetRendu), reinterpret_cast<const void*>(offsetof(SommetRendu, c)));
    if (l.melange == Melange::FENETRES && ciel_ && ciel_->lumiere.nuit) {
        glClientActiveTexture(GL_TEXTURE1);
        glTexCoordPointer(2, GL_FLOAT, pas, reinterpret_cast<const void*>(offsetof(SommetRendu, u)));
        glClientActiveTexture(GL_TEXTURE0);
    }
}

void Rendu::tirer(uint32_t debut, uint32_t n) {
    glDrawElements(GL_TRIANGLES, int(n), GL_UNSIGNED_SHORT, reinterpret_cast<const void*>(size_t(debut) * 2));
    compte.lots++;
    compte.triangles += int(n / 3);
}

// Les immeubles les plus proches cachent l'essentiel : deux cents suffisent. Chaque groupe est ensuite jugé une fois pour tous ses lots.
void Rendu::regarder(V3 o) {
    caches_ = 0;
    proches_.clear();
    dessous_ = o.y < SOUS_LA_VILLE;
    masque_utile_ = masquer && !dessous_;
    for (auto& i : quartiers_) if (est_salle(i.first) && i.second.boite.dedans(o, 1)) masque_utile_ = false;      // dedans, les murs de l'immeuble nous entourent
    for (auto& i : quartiers_) {
        QuartierGl& q = i.second;
        q.vu = !hors_vue(q.boite, plans_, 5) && est_souterrain(i.first) == dessous_;
        q.salle = est_salle(i.first);
        if (q.vu && q.salle && !dessous_ && !q.boite.dedans(o, 60)) q.vu = false;
        if (!q.vu || !masque_utile_) continue;
        for (const Bloc& b : q.blocs) {
            const float x = b.b.base.x - o.x, z = b.b.base.z - o.z, d = x * x + z * z;
            if (d < 600 * 600 && !hors_vue(b.boite, plans_, 5)) proches_.push_back({d, &b});
        }
    }
    constexpr size_t ASSEZ = 200;
    if (proches_.size() > ASSEZ) {
        std::nth_element(proches_.begin(), proches_.begin() + ASSEZ, proches_.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        proches_.resize(ASSEZ);
    }
    if (masque_utile_) {
        masque_.preparer(o);
        for (const auto& p : proches_) masque_.poser(p.second->b);
        masque_.fermer();
    }
    for (auto& i : quartiers_) {
        if (!i.second.vu) continue;
        for (Groupe& g : i.second.groupes) {
            g.vu = !hors_vue(g.boite, plans_, 5);
            if (!g.vu || !masque_utile_ || i.second.salle) continue;
            g.regard = masque_.sonder(g.boite);
            if (masque_.cache(g.regard, g.boite.max.y)) { g.vu = false; caches_++; }
        }
    }
}

void Rendu::dessiner_cases(LotGl& l, const std::vector<Groupe>& groupes, V3 o, bool salle) {
    if (l.tranches.empty()) { a_jour(l); l.vu = images_; dessiner(l); return; }
    constexpr uint32_t TROU = 120;                        // mieux vaut quelques triangles de trop qu'un appel de plus
    uint32_t debut = 0, fin = 0;
    bool lie = false;
    auto vider = [&] {
        if (fin == debut) return;
        if (!lie) { a_jour(l); l.vu = images_; lier(l); lie = true; }
        tirer(debut, fin - debut);
    };
    for (const Tranche& t : l.tranches) {
        const Groupe& g = groupes[t.groupe];
        if (!g.vu) continue;
        if (masque_utile_ && !salle && masque_.cache(g.regard, t.boite.max.y)) { compte.caches++; continue; }
        const Boite& b = t.boite;
        if (l.petit) {
            const float x = std::max({b.min.x - o.x, o.x - b.max.x, 0.f}), z = std::max({b.min.z - o.z, o.z - b.max.z, 0.f});
            if (x * x + z * z > portee_petits * portee_petits) continue;
        }
        if (hors_vue(b, plans_, 5)) continue;
        if (fin != debut && t.debut <= fin + TROU) fin = t.debut + t.nombre;
        else { vider(); debut = t.debut; fin = t.debut + t.nombre; }
    }
    vider();
}

void Rendu::ruban(const std::vector<V3>& points, float largeur, const uint8_t k[4]) {
    if (points.size() > 1 && points.size() < 400) rubans_.push_back({points, largeur, {k[0], k[1], k[2], k[3]}});
}

// Fils de toile tournés vers la caméra et ombres rondes, réunis en un seul appel.
void Rendu::ephemeres(const Camera& c) {
    Lot l;
    auto poser = [&](V3 p, const uint8_t* k) { l.sommets.push_back({p.x, p.y, p.z, 0, 0, {k[0], k[1], k[2], k[3]}}); };
    auto quad = [&] {
        uint16_t b = uint16_t(l.sommets.size() - 4);
        for (int i : {0, 1, 2, 2, 1, 3}) l.indices.push_back(uint16_t(b + i));
    };
    for (const Disque& d : disques_) {
        V3 u = unite(vect(d.normale, std::fabs(d.normale.y) > 0.9f ? V3{1, 0, 0} : V3{0, 1, 0})), v = vect(d.normale, u);
        const uint8_t centre[4] = {0, 0, 0, d.noir}, bord[4] = {0, 0, 0, 0};
        uint16_t b = uint16_t(l.sommets.size());
        poser(d.centre, centre);
        if (scal(d.allonge, d.allonge) > 0) {      // tache longue : cœur sombre, bord fondu
            const V3 w = unite(d.allonge), c1 = vect(d.normale, w);
            for (int i = 0; i < 24; i++) {
                const float a = (float(i % 12) + 0.5f) * 0.5235988f, r = d.rayon * (i < 12 ? 0.68f : 1.f);
                poser(d.centre + d.allonge * (std::sin(a) > 0 ? 1.f : -1.f) + c1 * (std::cos(a) * r) + w * (std::sin(a) * r), i < 12 ? centre : bord);
            }
            for (int i = 0; i < 12; i++) {
                const uint16_t p = uint16_t(b + 1 + i), q = uint16_t(b + 1 + (i + 1) % 12);
                l.indices.insert(l.indices.end(), {b, p, q, p, uint16_t(p + 12), q, q, uint16_t(p + 12), uint16_t(q + 12)});
            }
            continue;
        }
        for (int i = 0; i < 12; i++) {
            float a = float(i) * 0.5235988f;
            poser(d.centre + u * (std::cos(a) * d.rayon) + v * (std::sin(a) * d.rayon), bord);
            l.indices.insert(l.indices.end(), {b, uint16_t(b + 1 + i), uint16_t(b + 1 + (i + 1) % 12)});
        }
    }
    for (const Trait& t : traits_) {
        V3 cote = unite(vect(t.b - t.a, t.a - c.oeil)) * (t.largeur * 0.5f);
        poser(t.a - cote, t.c); poser(t.a + cote, t.c); poser(t.b - cote, t.c); poser(t.b + cote, t.c);
        quad();
    }
    for (const Ruban& r : rubans_) {
        const uint8_t bord[4] = {r.c[0], r.c[1], r.c[2], 0};
        const size_t n = r.points.size();
        for (size_t i = 0; i < n; i++) {
            const V3 p = r.points[i], d = r.points[std::min(n - 1, i + 1)] - r.points[i ? i - 1 : 0], cote = unite(vect(d, p - c.oeil)) * (r.largeur * 0.5f);
            const uint16_t b = uint16_t(l.sommets.size());
            poser(p - cote, bord); poser(p, r.c); poser(p + cote, bord);
            if (i + 1 < n) for (int k : {0, 1, 3, 3, 1, 4, 1, 2, 4, 4, 2, 5}) l.indices.push_back(uint16_t(b + k));
        }
    }
    disques_.clear(); traits_.clear(); rubans_.clear();
    if (l.indices.empty()) { vues(c); return; }
    envoyer(l, ephemeres_);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    dessiner(ephemeres_);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    vues(c);
}

const char* const* Rendu::noms_des_effets() {
    static const char* const N[E_NB] = {"SPIDEYWEBSTRING", "FX_WEBSPLATB", "FX_WEBTILEB", "FX_WHTSPLASH_FLASH_01", "FX_WHTSPLASH_RING02", "FX_HITSPARKA", "FX_HITSPARKB"};
    return N;
}

void Rendu::image_effet(int k, const Image& im) {
    if (k < 0 || k >= E_NB || lots_vues_[k].texture || im.rgba.empty()) return;
    glGenTextures(1, &lots_vues_[k].texture);
    glBindTexture(GL_TEXTURE_2D, lots_vues_[k].texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, im.l, im.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, im.rgba.data());
    for (unsigned q : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, q, GL_LINEAR);
    for (unsigned q : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, q, GL_REPEAT);
}

// Un appel par image présente ; rien quand il ne se passe rien.
void Rendu::vues(const Camera& c) {
    if (vues_.empty()) return;
    const V3 avant = c.avant(), droite = c.droite(), haut = vect(avant, droite);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    for (int k = 0; k < E_NB; k++) {
        Lot l;
        for (const Effet& e : vues_) {
            if (e.image != k || !lots_vues_[k].texture || l.sommets.size() > 60000) continue;
            auto poser = [&](V3 p, float u, float v) { l.sommets.push_back({p.x, p.y, p.z, u, v, {e.c[0], e.c[1], e.c[2], e.c[3]}}); };
            auto carre = [&](uint16_t b, uint16_t pas) { for (int i : {0, 1, 2, 2, 1, 3}) l.indices.push_back(uint16_t(b + (i & 1) + (i >> 1) * pas)); };
            const uint16_t b = uint16_t(l.sommets.size());
            if (e.genre == 0) {                        // un ruban tourné vers la caméra ; l'image se répète tous les 0,6 m
                const V3 t = e.b - e.a, cote = unite(vect(t, e.a - c.oeil)) * (e.large * 0.5f);
                const float n = std::sqrt(scal(t, t)) / 0.6f;
                poser(e.a - cote, 0, 0); poser(e.a + cote, 1, 0); poser(e.b - cote, 0, n); poser(e.b + cote, 1, n);
                carre(b, 2);
            } else if (e.genre == 1) {
                const float ca = std::cos(e.tour) * e.large * 0.5f, sa = std::sin(e.tour) * e.large * 0.5f;
                const V3 x = droite * ca + haut * sa, y = haut * ca - droite * sa;
                poser(e.a - x + y, 0, 0); poser(e.a + x + y, 1, 0); poser(e.a - x - y, 0, 1); poser(e.a + x - y, 1, 1);
                carre(b, 2);
            } else if (e.genre == 3) {
                const V3 x{std::cos(e.tour) * e.large * 0.5f, 0, std::sin(e.tour) * e.large * 0.5f}, y{-x.z, 0, x.x};
                poser(e.a - x + y, 0, 0); poser(e.a + x + y, 1, 0); poser(e.a - x - y, 0, 1); poser(e.a + x - y, 1, 1);
                carre(b, 2);
            } else {                                   // un manchon autour du corps
                constexpr int N = 10;
                for (int i = 0; i <= N; i++) {
                    const float w = float(i) * 6.2831853f / N;
                    const V3 r{std::sin(w) * e.large, 0, std::cos(w) * e.large};
                    poser(e.a + r * 0.92f, float(i) * 0.3f, 1); poser(e.b + r, float(i) * 0.3f, 0);
                }
                for (int i = 0; i < N; i++) for (int q : {0, 1, 2, 2, 1, 3}) l.indices.push_back(uint16_t(b + i * 2 + q));
            }
        }
        if (l.indices.empty()) continue;
        if (k >= E_ECLAT) { glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDisable(GL_FOG); }
        envoyer(l, lots_vues_[k]);
        dessiner(lots_vues_[k]);
    }
    vues_.clear();
    glEnable(GL_FOG);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Rendu::envoyer(const Lot& l, LotGl& g) {
    if (!g.sommets) { glGenBuffers(1, &g.sommets); glGenBuffers(1, &g.indices); }
    g.n = int(l.indices.size());
    glBindBuffer(GL_ARRAY_BUFFER, g.sommets);
    glBufferData(GL_ARRAY_BUFFER, l.sommets.size() * sizeof(SommetRendu), l.sommets.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.indices);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, l.indices.size() * 2, l.indices.data(), GL_DYNAMIC_DRAW);
}

void Rendu::planche(const Lot& lot, const Images& images, bool additif) {
    auto i = images_effets_.find(lot.texture);
    if (i == images_effets_.end()) { bool t = false; i = images_effets_.emplace(lot.texture, prendre_texture(images, lot.texture, t)).first; }       // gardée : elles sont petites et reviennent sans cesse
    if (i->second && !lot.indices.empty()) planches_.push_back({&lot, i->second, additif});
}

void Rendu::planches() {
    if (planches_.empty()) return;
    if (lots_planches_.size() < planches_.size()) lots_planches_.resize(planches_.size());
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    for (size_t k = 0; k < planches_.size(); k++) {
        const PlancheVue& p = planches_[k];
        LotGl& l = lots_planches_[k];
        l.texture = p.texture;
        envoyer(*p.lot, l);
        glBlendFunc(GL_SRC_ALPHA, p.additif ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        if (p.additif) glDisable(GL_FOG); else glEnable(GL_FOG);
        dessiner(l);
    }
    planches_.clear();
    glEnable(GL_FOG);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Rendu::halos(const Camera& c) {
    Lot l;
    const V3 avant = c.avant(), droite = c.droite(), haut = vect(avant, droite);
    for (const Halo& h : halos_) {
        const uint16_t b = uint16_t(l.sommets.size());
        if (b > 60000) break;
        auto poser = [&](V3 p, float force) { l.sommets.push_back({p.x, p.y, p.z, 0, 0, {h.c[0], h.c[1], h.c[2], uint8_t(float(h.c[3]) * force)}}); };
        poser(h.centre, 1);
        for (int i = 0; i < 24; i++) {                    // cœur vif, bord éteint
            const float a = float(i % 12) * 0.5235988f, r = h.rayon * (i < 12 ? 0.35f : 1.f);
            poser(h.centre + droite * (std::cos(a) * r) + haut * (std::sin(a) * r), i < 12 ? 0.35f : 0);
        }
        for (int i = 0; i < 12; i++) {
            const uint16_t p = uint16_t(b + 1 + i), q = uint16_t(b + 1 + (i + 1) % 12);
            l.indices.insert(l.indices.end(), {b, p, q, p, uint16_t(p + 12), q, q, uint16_t(p + 12), uint16_t(q + 12)});
        }
    }
    halos_.clear();
    const bool taches = !l.indices.empty();
    if (taches) envoyer(l, lueurs_);
    auto lumineux = [&](const QuartierGl& q) { return !hors_vue(q.boite, plans_, 5) && std::any_of(q.lots.begin(), q.lots.end(), [](const LotGl& x) { return x.melange == Melange::ADDITIF; }); };
    if (!taches && std::none_of(mobiles_.begin(), mobiles_.end(), [&](const auto& q) { return lumineux(q.second); })) return;
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_FOG);                                    // sinon la brume s'ajouterait à la lueur
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    if (taches) dessiner(lueurs_);
    for (auto& q : mobiles_) {
        if (!lumineux(q.second)) continue;
        if (q.second.deplace) { glPushMatrix(); glMultMatrixf(&q.second.place.m[0][0]); }
        for (const LotGl& x : q.second.lots) if (x.melange == Melange::ADDITIF) dessiner(x);
        if (q.second.deplace) glPopMatrix();
    }
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
    glEnable(GL_FOG);
}

// La nuit, les vitres (alpha nul de la texture du mur) montrent une seconde image : une case par fenêtre, prise au hasard.
void Rendu::vitres(bool oui) {
    glClientActiveTexture(GL_TEXTURE1);
    glActiveTexture(GL_TEXTURE1);
    if (oui) {
        const float soir = ciel_ ? ciel_->lumiere.soir : 1;
        const bool neuve = !fenetres_;
        if (neuve || std::fabs(soir - fenetres_soir_) > 0.02f || (soir != fenetres_soir_ && soir == 1)) {
            fenetres_soir_ = soir;
            const int N = 64;
            Octets px(size_t(N) * N * 4, 255);
            uint32_t alea = 12345;
            for (size_t i = 0; i < px.size(); i += 4) {
                alea = alea * 1664525 + 1013904223;
                const uint32_t a = alea >> 16;
                // Chacune s'allume à son heure, en une minute ou deux.
                const float f = a % 100 < 34 ? (0.45f + float(a % 7) * 0.09f) * std::min(1.f, std::max(0.f, soir * 1.12f - float(a / 100 % 64) / 64.f) * 8) : 0;
                px[i] = uint8_t(10 + 235 * f); px[i + 1] = uint8_t(13 + (a % 5 ? 185 : 215) * f); px[i + 2] = uint8_t(20 + (a % 5 ? 105 : 190) * f);
            }
            if (neuve) glGenTextures(1, &fenetres_);
            glBindTexture(GL_TEXTURE_2D, fenetres_);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
            glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_INTERPOLATE);
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_PREVIOUS);
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_TEXTURE);
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_PREVIOUS);
            glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);
            glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_REPLACE);
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_PREVIOUS);
        }
        glBindTexture(GL_TEXTURE_2D, fenetres_);
        glEnable(GL_TEXTURE_2D);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glMatrixMode(GL_TEXTURE);
        glLoadIdentity();
        glScalef(4 / 64.f, 1 / 64.f, 1);                  // quatre cases par largeur d'image, une par étage
        glMatrixMode(GL_MODELVIEW);
        // Au crépuscule, le reflet du jour laisse place peu à peu à la pièce : l'opacité de la vitre part de 1 et rejoint celle
        // de la texture.
        glActiveTexture(GL_TEXTURE0);
        float reste[4] = {0, 0, 0, std::max(0.f, 1 - soir * 2.5f)};
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, GL_MODULATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_PRIMARY_COLOR);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_INTERPOLATE);      // et non GL_ADD : vitaGL ne borne pas la somme à 1
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_PRIMARY_COLOR);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_TEXTURE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_ALPHA, GL_CONSTANT);
        for (GLenum o : {GL_OPERAND0_RGB, GL_OPERAND1_RGB}) glTexEnvi(GL_TEXTURE_ENV, o, GL_SRC_COLOR);
        for (GLenum o : {GL_OPERAND0_ALPHA, GL_OPERAND1_ALPHA, GL_OPERAND2_ALPHA}) glTexEnvi(GL_TEXTURE_ENV, o, GL_SRC_ALPHA);
        glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, reste);
    } else {
        glDisable(GL_TEXTURE_2D);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glActiveTexture(GL_TEXTURE0);
        // Le réglage de la ville, en entier : l'opacité laissée aux vitres rendait opaque, au crépuscule, tout ce qui est transparent.
        glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
        glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, GL_MODULATE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, GL_TEXTURE);
        glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_PRIMARY_COLOR);
    }
    glActiveTexture(GL_TEXTURE0);
    glClientActiveTexture(GL_TEXTURE0);
}

void Rendu::ciel(const Ciel& c) {
    const bool nouveau = lots_ciel_.empty();
    ciel_ = &c;
    lots_ciel_.resize(c.lots.size());
    for (size_t i = 0; i < c.lots.size(); i++) {
        const LotCiel& l = c.lots[i];
        CielGl& g = lots_ciel_[i];
        if (nouveau) {
            bool transparente = false;
            g = CielGl();
            g.nature = l.nature; g.u = l.defile_u; g.v = l.defile_v; g.suit = l.suit(); g.additif = l.additif();
            g.lot.texture = prendre_texture(c.images, l.lot.texture, transparente);
            g.lot.melange = transparente ? Melange::DECOUPE : Melange::OPAQUE;
            g.lot.n = int(l.lot.indices.size());
            g.lot.boite = l.boite;
            g.lot.octets = l.lot.sommets.size() * sizeof(SommetRendu) + l.lot.indices.size() * 2;
            octets_sommets += g.lot.octets;
            glGenBuffers(1, &g.lot.sommets);
            glGenBuffers(1, &g.lot.indices);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.lot.indices);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, l.lot.indices.size() * 2, l.lot.indices.data(), GL_STATIC_DRAW);
        }
        g.visible = l.visible;
        glBindBuffer(GL_ARRAY_BUFFER, g.lot.sommets);
        glBufferData(GL_ARRAY_BUFFER, l.lot.sommets.size() * sizeof(SommetRendu), l.lot.sommets.data(), GL_STATIC_DRAW);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

// Une tranche du ciel. Dôme, astres et nuages suivent la caméra, sans profondeur ni brume ; océan, rives et circulation
// sont des objets de la ville, avec leur propre brume, plus légère.
void Rendu::passe_ciel(const Camera& c, LotCiel::Nature de, LotCiel::Nature a, const float* vue, float debut, float fin) {
    if (!ciel_) return;
    const float noir[4] = {0, 0, 0, 1};
    const int lots = compte.lots, triangles = compte.triangles;
    for (const CielGl& g : lots_ciel_) {
        if (g.nature < de || g.nature > a || !g.visible) continue;
        if (g.nature == LotCiel::CIRCULATION) {
            // Voitures de 4 m : seulement vues de haut et de près, dans la limite de 6 000 triangles pour tout le ciel.
            const Boite& b = g.lot.boite;
            const float dx = std::max({b.min.x - c.oeil.x, c.oeil.x - b.max.x, 0.f}), dz = std::max({b.min.z - c.oeil.z, c.oeil.z - b.max.z, 0.f});
            if (c.oeil.y < 25 || dx * dx + dz * dz > 350 * 350 || hors_vue(b, plans_, 5)) continue;
            if (compte.triangles_ciel + compte.triangles - triangles + g.lot.n / 3 > 6000) continue;
        }
        const bool fondu = g.additif || g.nature == LotCiel::NUAGES || g.nature == LotCiel::CIRCULATION;
        if (g.suit) { glDisable(GL_DEPTH_TEST); glDisable(GL_FOG); }
        else { glFogf(GL_FOG_START, debut); glFogf(GL_FOG_END, fin); }
        if (g.suit || fondu) glDepthMask(GL_FALSE);
        if (fondu) { glEnable(GL_BLEND); glBlendFunc(g.additif ? GL_ONE : GL_SRC_ALPHA, g.additif ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); }
        else if (g.lot.melange == Melange::DECOUPE && g.nature == LotCiel::RIVE) glEnable(GL_ALPHA_TEST);
        if (g.additif && !g.suit) glFogfv(GL_FOG_COLOR, noir);
        if (g.suit) {
            glPushMatrix();
            glTranslatef(c.oeil.x, g.nature == LotCiel::DOME || g.nature == LotCiel::NUAGES ? 0 : c.oeil.y, c.oeil.z);
        }
        const bool defile = g.u != 0 || g.v != 0;
        if (defile) {
            const float u = g.u * temps, v = g.v * temps;
            glMatrixMode(GL_TEXTURE);
            glLoadIdentity();
            glTranslatef(u - std::floor(u), v - std::floor(v), 0);
        }
        dessiner(g.lot);
        if (defile) { glLoadIdentity(); glMatrixMode(GL_MODELVIEW); }
        if (g.suit) { glPopMatrix(); glEnable(GL_DEPTH_TEST); glEnable(GL_FOG); }
        if (g.additif && !g.suit) glFogfv(GL_FOG_COLOR, vue);
        if (fondu) { glDisable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
        else glDisable(GL_ALPHA_TEST);
        glDepthMask(GL_TRUE);
    }
    compte.lots_ciel += compte.lots - lots;
    compte.triangles_ciel += compte.triangles - triangles;
}

// Ce que cette caméra verra. Ne touche à rien de ce que la puce graphique lit : peut se faire sur un autre cœur, tant qu'aucun quartier ne change.
void Rendu::prevoir(const Camera& c, int largeur, int hauteur) {
    const V3 av = c.avant(), droite = c.droite(), haut = vect(av, droite);
    const float f = 1 / std::tan(c.champ * 3.14159265f / 360), ra = float(largeur) / hauteur;
    PlanVue* plans = plans_;
    auto plan = [&](V3 n, float d) { return PlanVue{n.x, n.y, n.z, d - scal(n, c.oeil)}; };
    float ty = 1 / f, tx = ra / f;
    plans[0] = plan(av * tx + droite, 0);
    plans[1] = plan(av * tx - droite, 0);
    plans[2] = plan(av * ty + haut, 0);
    plans[3] = plan(av * ty - haut, 0);
    plans[4] = plan(av * -1.f, c.loin);

    regarder(c.oeil);
    prevu_ = true;
}

void Rendu::image(const Camera& c, int largeur, int hauteur) {
    compte = {};
    images_++;
    urgence_ = 20000;
    glViewport(0, 0, largeur, hauteur);
    glDepthMask(GL_TRUE);
    float brume[4] = {CIEL[0], CIEL[1], CIEL[2], 1};
    if (ciel_) { const V3 b = ciel_->brume(c.cap); brume[0] = b.x; brume[1] = b.y; brume[2] = b.z; }
    glClearColor(brume[0], brume[1], brume[2], 1);
    glFogfv(GL_FOG_COLOR, brume);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // Avec le vrai ciel, la ville lointaine reste devinable ; sans lui, la brume doit cacher le bord du monde.
    const float brume_debut = c.loin * (ciel_ ? 0.4f : 0.35f), brume_fin = c.loin * (ciel_ ? 1.25f : 0.98f);
    glFogf(GL_FOG_START, brume_debut);
    glFogf(GL_FOG_END, brume_fin);

    // Le jeu utilise un repère gauche (x à droite, y en haut, z vers l'avant).
    V3 av = c.avant(), droite = c.droite(), haut = vect(av, droite);
    float f = 1 / std::tan(c.champ * 3.14159265f / 360), ra = float(largeur) / hauteur;
    float zn = c.proche, zf = ciel_ ? 16000.f : c.loin;         // le ciel et les rives sont bien au-delà de la ville affichée
    float pr[16] = {f / ra, 0, 0, 0, 0, f, 0, 0, 0, 0, (zf + zn) / (zf - zn), 1, 0, 0, -2 * zf * zn / (zf - zn), 0};
    float vu[16] = {droite.x, haut.x, av.x, 0, droite.y, haut.y, av.y, 0, droite.z, haut.z, av.z, 0,
                    -scal(droite, c.oeil), -scal(haut, c.oeil), -scal(av, c.oeil), 1};
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(pr);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(vu);

    const PlanVue* plans = plans_;
    if (!prevu_) prevoir(c, largeur, hauteur);
    prevu_ = false;
    compte.caches = caches_;

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    if (!dessous_) {
    passe_ciel(c, LotCiel::DOME, LotCiel::RAYONS, brume, 0, 1);
    passe_ciel(c, LotCiel::OCEAN, LotCiel::OCEAN, brume, brume_debut, EAU_BRUME);
    passe_ciel(c, LotCiel::RIVE, LotCiel::RIVE, brume, brume_debut, RIVES_BRUME);
    }
    glFogf(GL_FOG_START, brume_debut);
    glFogf(GL_FOG_END, brume_fin);
    static const Melange ORDRE[] = {Melange::OPAQUE, Melange::FENETRES, Melange::DECOUPE, Melange::TRANSPARENT, Melange::ADDITIF};
    const bool nuit = ciel_ && ciel_->lumiere.nuit;
    for (const Melange m : ORDRE) {
        const bool passe = m != Melange::OPAQUE;               // vrai après la première
        if (m == Melange::FENETRES && nuit) vitres(true);
        if (m == Melange::DECOUPE) {                       // murs de ruelle, affiches : posés à même la façade, ils clignotaient avec elle
            if (nuit) vitres(false);
            glEnable(GL_ALPHA_TEST);
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1, -4);
        }
        if (m == Melange::TRANSPARENT) { glDisable(GL_POLYGON_OFFSET_FILL); glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glDepthMask(GL_FALSE); }
        if (m == Melange::ADDITIF) {
            const float noir[4] = {0, 0, 0, 1};
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            glFogfv(GL_FOG_COLOR, noir);
            glEnable(GL_POLYGON_OFFSET_FILL);                  // les taches de lumière sont posées à même le trottoir
            glPolygonOffset(-2, -8);
        }
        for (auto& q : quartiers_) {
            if (!q.second.vu) continue;
            if (!passe) compte.quartiers++;
            const bool plan_lointain = ciel_ && q.first == "HORIZON";      // même brume que l'eau qui l'entoure
            if (plan_lointain) glFogf(GL_FOG_END, EAU_BRUME);
            for (LotGl& l : q.second.lots) {
                if (l.melange != m || l.moment == (nuit ? 1 : 2) || hors_vue(l.boite, plans, 5)) continue;
                if (l.colle) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(-1, -4); }      // ombre ou salissure posée à même le sol
                dessiner_cases(l, q.second.groupes, c.oeil, q.second.salle);
                if (l.colle) glDisable(GL_POLYGON_OFFSET_FILL);
            }
            if (plan_lointain) glFogf(GL_FOG_END, brume_fin);
        }
        if (!passe || m == Melange::TRANSPARENT)
            for (auto& q : mobiles_) {
                if (hors_vue(q.second.boite, plans, 5) || cachee(q.second.boite)) continue;
                if (passe && std::none_of(q.second.lots.begin(), q.second.lots.end(), [](const LotGl& l) { return l.melange == Melange::TRANSPARENT; })) continue;
                if (q.second.deplace) { glPushMatrix(); glMultMatrixf(&q.second.place.m[0][0]); }
                for (const LotGl& l : q.second.lots) if (passe ? l.melange == Melange::TRANSPARENT : l.melange < Melange::TRANSPARENT) {
                    if (l.melange == Melange::DECOUPE) glEnable(GL_ALPHA_TEST);
                    dessiner(l);
                    if (l.melange == Melange::DECOUPE) glDisable(GL_ALPHA_TEST);
                }
                if (q.second.deplace) glPopMatrix();
            }
        if (m == Melange::DECOUPE) ephemeres(c);
    }
    { glDisable(GL_POLYGON_OFFSET_FILL); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glFogfv(GL_FOG_COLOR, brume); }
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    if (!dessous_) passe_ciel(c, LotCiel::FEUX, LotCiel::FEUX, brume, brume_debut, RIVES_BRUME);
    if (!dessous_) passe_ciel(c, LotCiel::CIRCULATION, LotCiel::CIRCULATION, brume, brume_debut, brume_fin);
    planches();
    halos(c);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

}  // namespace sm2
