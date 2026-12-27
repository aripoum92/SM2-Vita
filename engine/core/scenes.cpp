#include "scenes.hpp"
#include "composes.hpp"
#include <algorithm>

namespace sm2 {

namespace {
constexpr uint32_t MAGIE = 0x00B5B728, MAGIE_ANCIENNE = 0x00A9B728;   // la seconde : un seul plan du disque
constexpr int IMAGES_MAX = 2000;                                      // 151 au plus sur le disque

// Squelette « camera » : canal 0 la trajectoire, 1 le champ, 2 les coupes, 3 à 6 les vibrations.
enum { CANAL_COUPE = 2, CANAL_VIBRE = 3 };

int decalage(const Squelette& s, Squelette::Codec c) {
    for (const Squelette::Groupe& g : s.groupes) if (g.codec == c && g.nombre > 0) return g.decalage;
    return -1;
}

M4 place_de(const float* t) { return matrice({t[0], t[1], t[2], t[3]}, {t[4], t[5], t[6]}); }

// Le regard saute-t-il entre les images n et n + 1 ? Vrai si le pas est bien plus grand que ses voisins. Une vingtaine de
// coupes ne sont pas notées dans le fichier, ou le sont à deux images près.
bool saute(const Animation& x, int d, int n) {
    if (n < 0 || n + 1 >= x.images) return false;
    auto pas = [&](int i) {
        if (i < 0 || i + 1 >= x.images) return 0.f;
        const float *a = x.image(i) + d, *b = x.image(i + 1) + d;
        const V3 e{b[4] - a[4], b[5] - a[5], b[6] - a[6]};
        const float c = std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]);
        return std::sqrt(scal(e, e)) + 4 * std::acos(std::fmin(c, 1.f));      // un tour d'un demi-radian compte comme un mètre
    };
    const float ici = pas(n);
    return ici > 0.5f && ici > 4 * std::fmax(pas(n - 1), pas(n + 1));
}

bool fini(const float* t, size_t n) {
    for (size_t i = 0; i < n; i++) if (!std::isfinite(t[i])) return false;
    return true;
}
}  // namespace

int PlanScene::role(const std::string& n) const {
    for (size_t i = 0; i < roles.size(); i++) if (roles[i] == n) return int(i);
    return -1;
}

bool PlanScene::lire(const std::string& n, Vue f) {
    nom = majuscules(n);
    squelettes.clear(); roles.clear(); morceaux.clear(); octets.clear();
    const uint32_t nb_squelettes = f.u32(0xC), nb_morceaux = f.u32(0x30);
    size_t o = f.u32(0x34);
    duree = f.f32(0x3C);
    if (f.n < 0x60 || nb_squelettes > 64 || !nb_morceaux || nb_morceaux > 1000 || !(duree > 0 && duree < 3600)) return false;
    if (!f.contient(0x50, size_t(nb_squelettes) * 0x20)) return false;
    for (uint32_t i = 0; i < nb_squelettes; i++) squelettes.push_back(f.texte(0x54 + i * 0x20, 28));

    float debut = 0;
    size_t fin = 0;
    for (uint32_t k = 0; k < nb_morceaux; k++) {
        // En-tête de morceau : taille (0 pour le dernier), nombre d'animations, place de la première.
        if (o % 16 || !f.contient(o, 0x10)) return false;
        const uint32_t taille = f.u32(o), nombre = f.u32(o + 4), premiere = f.u32(o + 8);
        if (nombre > 256 || premiere < 0x10 || premiere % 16 || (!taille && k + 1 < nb_morceaux) || taille % 16) return false;
        fin = taille ? o + taille : f.n;
        if (fin > f.n) return false;
        Morceau m;
        m.debut = debut;
        m.bouts.resize(roles.size());
        size_t p = o + premiere;
        for (uint32_t i = 0; i < nombre; i++) {
            // Animation : signature, taille (0 pour la dernière), nom du rôle ; le reste comme dans un .t01.
            if (!f.contient(p, 0x90)) return false;
            const uint32_t magie = f.u32(p), t = f.u32(p + 4);
            const int images = f.lire<int32_t>(p + 0x44);
            const float ips = f.f32(p + 0x40);
            if ((magie != MAGIE && magie != MAGIE_ANCIENNE) || images < 1 || images > IMAGES_MAX || !(ips >= 1 && ips <= 240)) return false;
            if ((!t && i + 1 < nombre) || t % 16 || (t && t < 0x90) || p + t > fin) return false;
            const std::string r = majuscules(f.texte(p + 0xC, 28));
            int j = role(r);
            if (j < 0) { j = int(roles.size()); roles.push_back(r); m.bouts.resize(roles.size()); }
            Bout& b = m.bouts[size_t(j)];
            // Peter devant le professeur a deux mouvements, le premier presque vide : le vrai est le plus gros.
            if (const uint32_t place = uint32_t((t ? p + t : fin) - p); place > b.taille) b = {uint32_t(p), place};
            m.images = std::max(m.images, images);
            m.duree = std::fmax(m.duree, float(images - 1) / ips);
            p += t;
        }
        debut += m.duree;
        morceaux.push_back(std::move(m));
        o = fin;
    }
    for (Morceau& m : morceaux) m.bouts.resize(roles.size());
    octets.assign(f.d, f.d + fin);
    return true;
}

void Scene::Vision::angles(float& cap, float& pente, float& roulis) const {
    // À la verticale, le cap se lit sur le haut de l'image.
    const bool droit = avant.x * avant.x + avant.z * avant.z < 1e-8f;
    const V3 a = droit ? haut * (avant.y > 0 ? -1.f : 1.f) : avant;
    cap = std::atan2(a.x, a.z);
    pente = std::asin(std::fmin(std::fmax(avant.y, -1.f), 1.f));
    const V3 d0{std::cos(cap), 0, -std::sin(cap)}, h0 = vect(avant, d0), d = vect(haut, avant);
    roulis = std::atan2(scal(d, h0), scal(d, d0));
}

bool Scene::situer(float t, int& plan, int& morceau) const {
    if (plans.empty()) return false;
    plan = 0;
    while (plan + 1 < int(plans.size()) && t >= debuts[size_t(plan) + 1]) plan++;
    const auto& m = plans[size_t(plan)].morceaux;
    const float u = t - debuts[size_t(plan)];
    morceau = 0;
    while (morceau + 1 < int(m.size()) && u >= m[size_t(morceau) + 1].debut) morceau++;
    return true;
}

bool Scene::deplier(Deplie& d, size_t n) const {
    const PlanScene& p = plans[size_t(d.plan)];
    const PlanScene::Morceau& m = p.morceaux[size_t(d.morceau)];
    d.mouvements.resize(p.roles.size());
    for (; d.faits < p.roles.size() && n; d.faits++) {
        Animation& x = d.mouvements[d.faits];
        x.images = 0;
        const PlanScene::Bout b = m.bouts[d.faits];
        const int r = place_[size_t(d.plan)][d.faits];
        const Squelette* s = p.roles[d.faits] == "CAMERA" ? camera_.get() : r >= 0 ? roles[size_t(r)].squelette.get() : nullptr;
        if (!b.taille || !s) continue;
        if (!x.lire_corps(Vue(p.octets).sous(b.debut, b.taille), 0, *s)) x.images = 0;
        n--;
    }
    return d.faits < p.roles.size();
}

bool Scene::preparer(float t, int n) {
    int p, m;
    if (!situer(t, p, m)) return false;
    if (++m >= int(plans[size_t(p)].morceaux.size())) { m = 0; if (++p >= int(plans.size())) return false; }
    if (apres_.plan != p || apres_.morceau != m) {
        if (ici_.plan == p && ici_.morceau == m) return false;
        apres_.plan = p; apres_.morceau = m; apres_.faits = 0;
    }
    return deplier(apres_, size_t(std::max(n, 0)));
}

bool Scene::a(float t, Instant& i) {
    int p, m;
    i.fini = t >= duree;
    t = std::fmin(std::fmax(t, 0.f), duree);
    if (!situer(t, p, m)) return false;
    if (ici_.plan != p || ici_.morceau != m) {
        if (apres_.plan == p && apres_.morceau == m) std::swap(ici_, apres_);
        else ici_.plan = p, ici_.morceau = m, ici_.faits = 0;
    }
    deplier(ici_, size_t(-1));
    const PlanScene& plan = plans[size_t(p)];
    i.plan = p;
    i.t = t - debuts[size_t(p)];
    float u = std::fmax(0.f, i.t - plan.morceaux[size_t(m)].debut);
    i.poses.resize(roles.size());
    const bool suite = i.t >= 0 && i.poses.size() == roles.size();
    for (size_t r = 0; r < roles.size(); r++) i.poses[r].role = int(r), i.poses[r].tenue = suite && (i.poses[r].present || i.poses[r].tenue), i.poses[r].present = false;

    // Une coupe est notée par deux instants, l'image d'avant et celle d'après : entre les deux on ne mélange pas.
    const int c = plan.role("CAMERA");
    if (c >= 0) {
        const Animation& x = ici_.mouvements[size_t(c)];
        const float n = std::floor(u * x.ips + 1e-3f);
        bool avant = false, apres = false;
        for (const Animation::Signal& s : x.signaux) if (s.canal == CANAL_COUPE) {
            avant |= std::fabs(s.t * x.ips - n) < 0.5f;
            apres |= std::fabs(s.t * x.ips - n - 1) < 0.5f;
        }
        const int tr = decalage(*camera_, Squelette::TRAJECTOIRE), ch = decalage(*camera_, Squelette::REEL1);
        if ((avant && apres) || (tr >= 0 && saute(x, tr, int(n)))) u = n / x.ips;
        if (x.images > 0 && tr >= 0) {
            std::vector<float> trame(size_t(x.pas));
            x.echantillon(*camera_, u, false, trame.data());
            if (fini(&trame[size_t(tr)], 7)) {
                const M4 v = place_de(&trame[size_t(tr)]);
                i.vision.oeil = {v.m[3][0], v.m[3][1], v.m[3][2]};
                i.vision.avant = {v.m[2][0], v.m[2][1], v.m[2][2]};
                i.vision.haut = {v.m[1][0], v.m[1][1], v.m[1][2]};
                if (ch >= 0 && trame[size_t(ch)] > 0.01f && trame[size_t(ch)] < 3.1f) i.vision.champ = trame[size_t(ch)];
            }
        }
    }
    for (size_t k = 0; k < plan.roles.size(); k++) {
        const int r = place_[size_t(p)][k];
        const Animation& x = ici_.mouvements[k];
        if (r < 0 || x.images <= 0) continue;
        const Squelette& s = *roles[size_t(r)].squelette;
        Pose& o = i.poses[size_t(r)];
        // Un plan peut n'écrire aucun os d'un personnage hors champ, ou qui ne bouge plus : il reste comme au plan d'avant.
        bool ecrit = true;
        for (const Squelette::Groupe& g : s.groupes) if (g.codec == Squelette::QUATERNION && g.nombre > 1) ecrit = false;      // un objet n'a que sa trajectoire
        for (const Squelette::Groupe& g : s.groupes) if (g.codec == Squelette::POSITION_ORIENTATION || g.codec == Squelette::QUATERNION) for (int q = 0; q < g.nombre; q++) ecrit = ecrit || x.present(g.premier + q);
        if (!ecrit && !s.groupes.empty()) { o.present = o.tenue; continue; }
        o.trame.resize(size_t(x.pas));
        x.echantillon(s, u, false, o.trame.data());
        const int tr = decalage(s, Squelette::TRAJECTOIRE);
        o.place = tr >= 0 ? place_de(&o.trame[size_t(tr)]) : M4();
        o.present = tr < 0 || fini(&o.trame[size_t(tr)], 7);
        for (float& f : o.trame) if (!std::isfinite(f)) f = 0;      // canaux jamais écrits : restes de la trame par défaut
    }
    return true;
}

std::vector<std::pair<Scene::Vibration, float>> Scene::vibrations(float t0, float t1) const {
    std::vector<std::pair<Vibration, float>> l;
    if (ici_.plan < 0) return l;
    const PlanScene& p = plans[size_t(ici_.plan)];
    const int c = p.role("CAMERA");
    if (c < 0 || size_t(c) >= ici_.faits) return l;
    const float base = debuts[size_t(ici_.plan)] + p.morceaux[size_t(ici_.morceau)].debut;
    for (const Animation::Signal& s : ici_.mouvements[size_t(c)].signaux)
        if (s.canal >= CANAL_VIBRE && s.canal <= CANAL_VIBRE + ARRET && base + s.t > t0 && base + s.t <= t1) l.push_back({Vibration(s.canal - CANAL_VIBRE), base + s.t});
    return l;
}

size_t Scene::octets() const {
    size_t n = 0;
    for (const PlanScene& p : plans) n += p.octets.size();
    for (const Deplie* d : {&ici_, &apres_}) for (const Animation& x : d->mouvements) n += x.trames.capacity() * sizeof(float);
    return n;
}

bool lire_scene(const std::vector<const Paquet*>& paquets, const std::vector<std::string>& noms, Scene& s) {
    s = Scene();
    std::map<std::string, std::shared_ptr<const Squelette>> connus;
    auto squelette = [&](const std::string& nom) {
        auto i = connus.find(nom);
        if (i != connus.end()) return i->second;
        std::shared_ptr<const Squelette> r;
        for (const Paquet* p : paquets) {
            for (const Ressource& x : p->ressources) {
                if (r || x.type != R_SQUELETTE || p->vue(x).texte(0xC, 32) != nom) continue;
                auto q = std::make_shared<Squelette>();
                if (q->lire(p->vue(x))) r = q;
            }
            if (r) break;
        }
        return connus[nom] = r;
    };
    s.camera_ = squelette("camera");
    if (!s.camera_) return false;

    std::map<std::pair<std::string, uint32_t>, int> places;       // un rôle garde son rang d'un plan à l'autre
    for (std::string n : noms) {
        n = majuscules(n.substr(n.find_last_of("\\/") + 1));      // npos + 1 = 0
        PlanScene p;
        bool lu = false;
        for (const Paquet* q : paquets) if (const Ressource* r = q->trouver(n, R_SCENE)) if ((lu = p.lire(n, q->vue(*r)))) break;
        if (!lu || p.role("CAMERA") < 0) continue;
        std::vector<int> place(p.roles.size(), -1);
        for (size_t k = 0; k < p.roles.size(); k++) {
            if (p.roles[k] == "CAMERA") continue;
            const PlanScene::Bout* b = nullptr;
            for (const auto& m : p.morceaux) if (m.bouts[k].taille) { b = &m.bouts[k]; break; }
            if (!b) continue;
            // L'animation ne nomme pas son squelette, elle n'en porte qu'une empreinte (+0x30). On garde celui de la liste
            // du plan avec lequel les données se lisent au bit près.
            const Vue v = Vue(p.octets).sous(b->debut, b->taille);
            const auto cle = std::make_pair(p.roles[k], v.u32(0x30));
            auto i = places.find(cle);
            if (i == places.end()) {
                std::shared_ptr<const Squelette> choix;
                for (const std::string& c : p.squelettes) {
                    if (c == "camera") continue;
                    auto q = squelette(c);
                    Animation x;
                    if (!q || !x.lire_corps(v, 0, *q) || x.groupes_exacts != x.groupes_lus || x.octets_blocs - x.octets_lus > 15 || x.octets_blocs < x.octets_lus) continue;
                    choix = q;
                    break;
                }
                int rang = -1;
                if (choix) rang = int(s.roles.size()), s.roles.push_back({p.roles[k], choix});
                else if (std::find(s.manques.begin(), s.manques.end(), p.roles[k]) == s.manques.end()) s.manques.push_back(p.roles[k]);
                i = places.emplace(cle, rang).first;
            }
            place[k] = i->second;
        }
        s.debuts.push_back(s.duree);
        s.duree += p.duree;
        s.place_.push_back(std::move(place));
        s.plans.push_back(std::move(p));
    }
    return !s.plans.empty();
}

// ------------------------------------------------------------------ objets rigides à pièces

bool Marionnette::charger(const std::vector<const Paquet*>& paquets, const std::string& nom, std::shared_ptr<const Squelette> s, const Lumiere& lum) {
    pieces.clear(); images.clear(); sans_os = 0;
    squelette = std::move(s);
    const Paquet* chez = nullptr;
    for (const Paquet* p : paquets) if (!chez && p->trouver(nom, R_MODELE)) chez = p;
    Modele m;
    if (!chez || !squelette || !lire_modele(nom, chez->vue(*chez->trouver(nom, R_MODELE)), m)) return false;

    // L'entité du même nom porte une étiquette par partie, qui a le nom de son os, puis les noms des sous-modèles, dans
    // l'ordre des parties visibles (29 pour 29 sur les bras d'Octopus ; l'hélicoptère finit par une partie sans modèle).
    std::map<std::string, int> os_de;
    if (const Ressource* r = chez->trouver(nom, R_ENTITE)) {
        const Vue v = chez->vue(*r);
        const std::vector<Etiquette> e = lire_etiquettes(v, true);
        const size_t n = e.empty() ? 0 : std::min(size_t(v.u16(e[0].p + 0xD4)), e.size() - 1);
        const std::string debut = majuscules(nom);
        std::vector<std::string> modeles;
        for (size_t p = n ? e[n].p : v.n; p + debut.size() + 4 <= v.n; p++) {
            size_t k = 0;
            while (k < debut.size() && (v.u8(p + k) | 32) == (uint8_t(debut[k]) | 32)) k++;
            if (k < debut.size() || v.u8(p) < 'a' || v.u8(p + k + 3)) continue;
            const std::string s3 = v.texte(p + k, 3);
            if (s3.size() == 3 && s3.find_first_not_of("0123456789") == std::string::npos) modeles.push_back(debut + s3);
        }
        size_t rang = 0;
        for (size_t i = 1; i <= n && rang < modeles.size(); i++) {
            if (!e[i].partie() || !e[i].visible()) continue;
            std::string o = e[i].nom;
            for (char& x : o) if (x >= 'A' && x <= 'Z') x += 32;
            os_de.emplace(modeles[rang++], squelette->trouver(o));
        }
    }
    for (const Morceau& o : m.morceaux) {
        if (o.sommets.empty() || o.sommets.size() > 65000 || !o.attaches.empty()) continue;
        const auto i = os_de.find(majuscules(o.sous_modele));
        const int os = i == os_de.end() ? -1 : i->second;
        if (os < 0) sans_os++;
        auto d = std::find_if(pieces.begin(), pieces.end(), [&](const Piece& x) { return x.os == os; });
        if (d == pieces.end()) { pieces.push_back({}); d = pieces.end() - 1; d->os = os; }
        Lot l;
        l.texture = majuscules(o.texture);
        auto im = std::find_if(images.begin(), images.end(), [&](const auto& x) { return x.first == l.texture; });
        for (const Paquet* p : paquets) {
            if (im != images.end() || l.texture.empty()) break;
            const Ressource* q = p->trouver(l.texture, R_TEXTURE);
            auto x = std::make_shared<Image>();
            if (q && lire_texture(p->vue(*q), *x) == Lecture::OK) { images.push_back({l.texture, x}); im = images.end() - 1; }
        }
        const bool verre = o.programme == "smtranslucent" || o.programme == "smglass";
        l.melange = verre ? Melange::TRANSPARENT : im != images.end() && im->second->decoupee ? Melange::DECOUPE : Melange::OPAQUE;
        for (const Sommet& v : o.sommets) {
            d->rayon = std::fmax(d->rayon, std::sqrt(scal(v.p, v.p)));
            // Éclairage posé une fois, dans le repère de la pièce : un choix du portage, pour ne rien renvoyer à l'écran ensuite.
            const float haut = 0.8f + 0.2f * v.n.y;
            const V3 e = (lum.ambiant + lum.direct * 0.5f) * haut;
            auto c = [&](int k, float f) { return uint8_t(std::fmin(255.f, float(v.c[k]) * f)); };
            l.sommets.push_back({v.p.x, v.p.y, v.p.z, v.u, v.v, {c(0, e.x), c(1, e.y), c(2, e.z), verre ? uint8_t(std::min(255, v.c[3] * 2)) : uint8_t(255)}});
        }
        for (uint32_t k : o.indices) l.indices.push_back(uint16_t(k));
        d->lots.push_back(std::move(l));
    }
    for (Piece& x : pieces) decoller_les_faces(x.lots);

    // Tubes : dans l'entité, « os de départ » et « os d'arrivée » (32 octets chacun) précèdent le nom de l'image.
    tubes.clear();
    clarte_ = lum.ambiant + lum.direct * 0.5f;
    if (const Ressource* r = chez->trouver(nom, R_ENTITE)) {
        const Vue v = chez->vue(*r);
        const std::string cle = "DOC_OCK_TENTACLE";
        for (size_t p = 64; p + 64 <= v.n; p++) {
            if (v.u8(p) != 'D' || v.texte(p, 32) != cle) continue;
            auto bas = [&](size_t q) { std::string t = v.texte(q, 31); for (char& c : t) if (c >= 'A' && c <= 'Z') c += 32; return t; };
            const std::string de = bas(p - 64), a = bas(p - 32);
            const int i = squelette->trouver(de), j = squelette->trouver(de + "2"), k = squelette->trouver(a);
            Tube t;
            if (i < 0 || j < 0 || k <= j) continue;
            t.os.push_back(i);
            for (int o = j; o <= k; o++) t.os.push_back(o);
            t.texture = cle;
            t.rayon = v.f32(p + 36);
            t.tours = v.f32(p + 40);
            t.decalage = v.f32(p + 52);
            if (!(t.rayon > 0.01f && t.rayon < 1) || !(t.tours >= 1 && t.tours < 100)) continue;
            tubes.push_back(t);
        }
        if (!tubes.empty()) for (const Paquet* p : paquets) {
            const Ressource* q = p->trouver(cle, R_TEXTURE);
            auto x = std::make_shared<Image>();
            if (q && lire_texture(p->vue(*q), *x) == Lecture::OK) { images.push_back({cle, x}); break; }
        }
    }
    return !pieces.empty();
}

void Marionnette::tendre(const std::vector<M4>& os, const M4& place, std::vector<Lot>& lots) const {
    constexpr int COTES = 6, PAS = 4;
    lots.resize(1);
    Lot& l = lots[0];
    l.texture = tubes.empty() ? "" : tubes[0].texture;
    l.sommets.clear(); l.indices.clear();
    for (const Tube& t : tubes) {
        std::vector<V3> p;
        for (int k : t.os) if (size_t(k) < os.size()) { const M4 m = os[size_t(k)] * place; p.push_back({m.m[3][0], m.m[3][1], m.m[3][2]}); }
        if (p.size() < 2) continue;
        const int n = int(p.size() - 1) * PAS;
        V3 cote{0, 1, 0}, avant_;
        const size_t base = l.sommets.size();
        for (int k = 0; k <= n; k++) {
            const int i = std::min(k / PAS, int(p.size()) - 2);
            const float u = float(k - i * PAS) / PAS, u2 = u * u, u3 = u2 * u;
            const V3 &b = p[size_t(i)], &c = p[size_t(i) + 1], a = i ? p[size_t(i) - 1] : b * 2 - c, d = size_t(i) + 2 < p.size() ? p[size_t(i) + 2] : c * 2 - b;
            const V3 q = (b * 2 + (c - a) * u + (a * 2 - b * 5 + c * 4 - d) * u2 + (b * 3 - a - c * 3 + d) * u3) * 0.5f;
            const V3 dir = (c - a) + (a * 2 - b * 5 + c * 4 - d) * (2 * u) + (b * 3 - a - c * 3 + d) * (3 * u2);
            const V3 t0 = scal(dir, dir) > 1e-8f ? unite(dir) : avant_;
            avant_ = t0;
            V3 x = cote - t0 * scal(cote, t0);                // le repère suit la courbe sans se tordre
            if (scal(x, x) < 1e-4f) x = V3{1, 0, 0} - t0 * t0.x;
            cote = unite(x);
            const V3 y = vect(t0, cote);
            for (int s = 0; s <= COTES; s++) {
                const float g = 6.2831853f * float(s) / COTES;
                const V3 r = cote * std::cos(g) + y * std::sin(g), v = q + r * t.rayon;
                const float e = 128 * (0.62f + 0.38f * r.y);
                auto c8 = [&](float f) { return uint8_t(std::max(0.f, std::min(255.f, e * f))); };
                l.sommets.push_back({v.x, v.y, v.z, float(s) / COTES, t.decalage + t.tours * float(k) / float(n), {c8(clarte_.x), c8(clarte_.y), c8(clarte_.z), 255}});
            }
        }
        for (int k = 0; k < n; k++) for (int s = 0; s < COTES; s++) {
            const uint16_t a = uint16_t(base + size_t(k * (COTES + 1) + s)), b = uint16_t(a + COTES + 1);
            for (uint16_t z : {a, b, uint16_t(a + 1), uint16_t(a + 1), b, uint16_t(b + 1)}) l.indices.push_back(z);
        }
    }
}

void Marionnette::placer(const float* trame, const M4& place) {
    squelette->poser(trame, pose_);
    for (Piece& p : pieces) p.place = p.os >= 0 && size_t(p.os) < pose_.size() ? pose_[size_t(p.os)] * place : place;
    if (!tubes.empty()) { tendre(pose_, place, fils); version++; }
}

}  // namespace sm2
