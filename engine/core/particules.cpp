#include "particules.hpp"
#include "texture.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <mutex>

namespace sm2 {

namespace {
constexpr uint32_t PFPL = 0x4C504650, PFTR = 0x52544650, PEDY = 0x59444550;
constexpr float SIGNE = 1 / 128.f;                 // presque tous les nombres d'un émetteur
constexpr float POSITION = 1 / 8.f;                // coins des trajectoires, mètres
constexpr float PRES = 0.5f, LOIN = 150;           // un grain contre l'œil couvrirait l'écran ; au-delà, on ne le voit plus
float norme(V3 v) { return std::sqrt(scal(v, v)); }
float borner(float v, float a, float b) { return std::min(b, std::max(a, v)); }
int signe(uint32_t v, int bits) { return v >> (bits - 1) & 1 ? int(v) - (1 << bits) : int(v); }
V3 coin(uint32_t w) { return V3{float(signe(w & 0x7FF, 11)), float(signe(w >> 11 & 0x3FF, 10)), float(signe(w >> 21, 11))} * POSITION; }
uint32_t melanger(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; return h ^ h >> 16; }
struct Des { uint32_t g; float tirer(const float b[2]) { g = melanger(g + 0x9E3779B9u); return b[0] + (b[1] - b[0]) * float(g & 0xFFFF) / 65535.f; } };
}  // namespace

// En-tête : nombre à +0x1C, début de la table à +0x20, coins à +0x14. Table : naissance, mort, nombre de clés, leur place.
// Les naissances enregistrées ne servent pas : le système a son propre débit.
bool Trajectoires::lire(Vue v) {
    trajets.clear(); cles.clear();
    const uint32_t n = v.u32(0x1C), t = v.u32(0x20);
    if (v.u32(0) != PFTR || !n || n > 20000 || !v.contient(t, size_t(n) * 12)) return false;
    haut = coin(v.u32(0x14)); bas = coin(v.u32(0x18));
    for (float V3::*a : {&V3::x, &V3::y, &V3::z}) if (haut.*a < bas.*a) haut.*a += 2048 * POSITION / (a == &V3::y ? 2 : 1);        // une grande salle déborde du signe
    const uint32_t pas = std::max<uint32_t>(1, n / 256);                          // 256 trajets différents suffisent à l'œil
    for (uint32_t i = 0; i < n; i += pas) {
        const size_t e = t + size_t(i) * 12;
        const uint32_t k = v.u32(e + 4), ou = v.u32(e + 8);
        const int vie = int(v.u16(e + 2)) - int(v.u16(e));
        if (vie <= 0 || !k || k > 4000 || !v.contient(ou, size_t(k) * 4)) continue;
        trajets.push_back({uint16_t(vie), uint32_t(cles.size()), k});
        for (uint32_t c = 0; c < k; c++) cles.push_back(v.u32(ou + c * 4));
    }
    return !trajets.empty();
}

V3 Trajectoires::place(const Trajet& t, float u) const {
    const float x = borner(u, 0, 1) * float(t.cles - 1);
    const uint32_t i = std::min(uint32_t(x), t.cles - 1), j = std::min(i + 1, t.cles - 1);
    const float f = x - float(i);
    auto lire = [&](uint32_t k) { const uint32_t w = cles[t.debut + k]; return V3{float(w & 0x7FF) / 2047, float(w >> 11 & 0x3FF) / 1023, float(w >> 21) / 2047}; };
    const V3 a = lire(i), b = lire(j), p = a + (b - a) * f;
    return {bas.x + (haut.x - bas.x) * p.x, bas.y + (haut.y - bas.y) * p.y, bas.z + (haut.z - bas.z) * p.z};
}

// En-tête : nombre à +0x24, places des émetteurs à +0x28. Un émetteur « PEDY » : trois rampes de seize couleurs à +0xC, deux de seize
// tailles à +0xCC, puis ses bornes, en 128es.
bool Systeme::lire(Vue v) {
    emetteurs.clear();
    const uint32_t n = v.u32(0x24), t = v.u32(0x28);
    if (v.u32(0) != PFPL || !n || n > 64 || !v.contient(t, size_t(n) * 4)) return false;
    for (uint32_t i = 0; i < n; i++) {
        const size_t p = v.u32(t + i * 4);
        if (v.u32(p) != PEDY || !v.contient(p, 0x1F0)) continue;                  // « PEDI » : un émetteur vide
        auto u = [&](size_t o) { return float(v.u16(p + o)); };
        auto s = [&](size_t o) { return float(int16_t(v.u16(p + o))); };
        Emetteur e;
        for (int k = 0; k < 16; k++) {
            for (int c = 0; c < 4; c++) { e.teintes[k][c] = v.u8(p + 0xC + size_t(k * 4 + c)); e.vie[k][c] = v.u8(p + 0x4C + size_t(k * 4 + c)); }
            // Les éclats les plus forts sont verts dans le fichier, jaune pâle à l'écran (vidéo, 9963 s) : la puce de la PS2 les sature.
            if ((v.u16(p + 0x190) >= 512 || !std::strncmp(v.texte(v.u32(p + 0x158), 32).c_str(), "fx_yellow", 9)) && e.teintes[k][1] > e.teintes[k][0] + e.teintes[k][0] / 2) e.teintes[k][0] = uint8_t(e.teintes[k][1] * 9 / 10);
            for (int c = 0; c < 2; c++) e.ampleur[k][c] = u(0xCC + size_t(k * 4 + c * 2)) * SIGNE;
        }
        for (size_t c = 0; c < 2; c++) {
            e.taille[c] = u(0x14C + c * 2) * SIGNE; e.large[c] = u(0x150 + c * 2) * SIGNE; e.haute[c] = u(0x154 + c * 2) * SIGNE;
            e.tour[c] = s(0x178 + c * 2); e.rotation[c] = s(0x17C + c * 2);
            e.rythme[c] = float(v.u8(p + 0x16C + c));
            e.ancre[c] = u(0x1E4 + c * 2) * SIGNE;
        }
        e.balance[0] = std::fabs(s(0x160)) * SIGNE; e.balance[1] = std::fabs(s(0x164)) * SIGNE;
        if (!e.rythme[0]) e.balance[0] = e.balance[1] = 0;
        e.additif = v.u8(p + 0x171) != 1 && v.u8(p + 0x171) != 3;
        e.force = u(0x190) * SIGNE;
        e.attente = u(0x194) * SIGNE;
        e.nombre = std::max(1, int(u(0x198)));
        e.debit = std::max(0.05f, u(0x19C) / 16);
        e.vitesse = std::max(0.05f, u(0x1A4) * SIGNE);
        e.pendant = u(0x1D0) * SIGNE;
        e.a_plat = v.u32(p + 0x1E8) & 0x20000;
        e.dans_le_plan = v.u32(p + 0x1E8) & 0x10000000;
        e.avance = u(0x1EE) * SIGNE;
        e.texture = majuscules(v.texte(v.u32(p + 0x158), 32));
        e.trajectoires = majuscules(v.texte(v.u32(p + 0x1D8), 32));
        if (!e.texture.empty() && !e.trajectoires.empty()) emetteurs.push_back(e);
    }
    return !emetteurs.empty();
}

float Systeme::duree() const {
    float d = 0;
    for (const Emetteur& e : emetteurs) {
        const auto t = trajectoires.find(e.trajectoires);
        float vie = 0;
        if (t != trajectoires.end()) for (const auto& x : t->second->trajets) vie = std::max(vie, float(x.vie) / 60 / e.vitesse);
        d = std::max(d, e.attente + e.pendant + vie);
    }
    return d;
}

std::shared_ptr<const Systeme> Systeme::charger(Archive& a, const std::string& nom, const std::vector<std::string>& paquets) {
    auto s = std::make_shared<Systeme>();
    std::vector<std::shared_ptr<const Paquet>> l;
    auto trouver = [&](const std::string& n, uint8_t type, const std::function<bool(Vue)>& lire) {
        for (size_t k = 0; k < paquets.size(); k++) {
            if (k >= l.size()) l.push_back(a.existe(paquets[k]) ? a.partage(paquets[k]) : nullptr);
            if (const Ressource* r = l[k] ? l[k]->trouver(n, type) : nullptr) if (lire(l[k]->vue(*r))) return true;
        }
        return false;
    };
    s->nom = nom;
    if (!trouver(nom, R_SYSTEME, [&](Vue v) { return s->lire(v); })) return nullptr;
    for (const Emetteur& e : s->emetteurs) {
        if (!s->trajectoires.count(e.trajectoires)) {
            auto t = std::make_shared<Trajectoires>();
            if (trouver(e.trajectoires, R_TRAJECTOIRES, [&](Vue v) { return t->lire(v); })) s->trajectoires[e.trajectoires] = t;
        }
        if (std::none_of(s->images.begin(), s->images.end(), [&](const auto& x) { return x.first == e.texture; })) {
            static std::mutex verrou;                                             // la même image sert à plusieurs effets
            static std::map<std::string, std::weak_ptr<const Image>> connues;
            std::shared_ptr<const Image> deja;
            { std::lock_guard<std::mutex> g(verrou); const auto i = connues.find(e.texture); if (i != connues.end()) deja = i->second.lock(); }
            auto im = std::make_shared<Image>();
            if (!deja && trouver(e.texture, R_TEXTURE, [&](Vue v) { return lire_texture(v, *im) == Lecture::OK; })) { deja = im; std::lock_guard<std::mutex> g(verrou); connues[e.texture] = im; }
            if (deja) s->images.push_back({e.texture, deja});
        }
    }
    s->emetteurs.erase(std::remove_if(s->emetteurs.begin(), s->emetteurs.end(), [&](const Emetteur& e) {
        return !s->trajectoires.count(e.trajectoires) || std::none_of(s->images.begin(), s->images.end(), [&](const auto& x) { return x.first == e.texture; }); }), s->emetteurs.end());
    return s->emetteurs.empty() ? nullptr : s;
}

// ------------------------------------------------------------------ en jeu

void Particules::montrer(uint64_t cle, const std::shared_ptr<const Systeme>& s, const M4& place, float force, const float* teinte, const float* coupe) {
    if (!s) return;
    Instance& i = attaches_[cle];
    if (i.s != s) { i = Instance(); i.s = s; i.graine = melanger(suivante_++); i.debut = temps_ - (s->sans_fin() ? 4 : 0); }       // une brume est déjà là quand on arrive
    if (coupe) { i.coupe[0] = coupe[0]; i.coupe[1] = coupe[1]; }
    for (int k = 0; k < 3; k++) i.teinte[k] = teinte ? teinte[k] : 1;
    i.place = place; i.force = force; i.vue = image_ + 1;
}

void Particules::lancer(const std::shared_ptr<const Systeme>& s, const M4& place, float pendant, float age) {
    if (!s || libres_.size() > 40) return;
    Instance i;
    i.s = s; i.place = place; i.graine = melanger(suivante_++); i.debut = temps_ - age; i.pendant = pendant;
    libres_.push_back(i);
}

size_t Particules::dessiner(V3 oeil, V3 avant, V3 droite, V3 haut) {
    image_++;
    n_ = 0;
    if (couverture > ECRANS * 1.15f && saut_ < 6) saut_++;
    else if (saut_ > 1 && couverture * float(saut_) < ECRANS * 0.9f * float(saut_ - 1)) saut_--;
    couverture = 0;
    grains = 0;
    for (auto i = attaches_.begin(); i != attaches_.end();) i = i->second.vue < image_ ? attaches_.erase(i) : std::next(i);
    libres_.erase(std::remove_if(libres_.begin(), libres_.end(), [&](const Instance& i) { return temps_ - i.debut > std::min(12.f, i.s->sans_fin() ? (i.pendant > 0 ? i.pendant + 1 : 3.f) : i.s->duree()); }), libres_.end());
    std::vector<std::pair<float, const Instance*>> l;
    for (const auto& i : attaches_) l.push_back({0, &i.second});
    for (const Instance& i : libres_) l.push_back({0, &i});
    for (auto& x : l) { const M4& m = x.second->place; x.first = norme(V3{m.m[3][0], m.m[3][1], m.m[3][2]} - oeil); }
    std::sort(l.begin(), l.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    size_t premier = 0;
    while (premier < l.size() && l[premier].first > LOIN) premier++;
    for (size_t k = premier; k < l.size(); k++) poser(*l[k].second, oeil, avant, droite, haut);
    return n_;
}

void Particules::poser(const Instance& ici, V3 oeil, V3 avant, V3 droite, V3 haut) {
    const Systeme& s = *ici.s;
    const float t = temps_ - ici.debut;
    for (size_t n = 0; n < s.emetteurs.size(); n++) {
        const Emetteur& e = s.emetteurs[n];
        const Trajectoires& tr = *s.trajectoires.at(e.trajectoires);
        if (t < e.attente || grains >= GRAINS) continue;
        float longue = 0, somme = 0;
        for (const auto& x : tr.trajets) { longue = std::max(longue, float(x.vie)); somme += float(x.vie); }
        const float unite_ = 1 / (60 * e.vitesse), vie_max = longue * unite_, vie_moyenne = somme / float(tr.trajets.size()) * unite_;
        // Un émetteur qui tient mille grains presque transparents en montre moins, un peu plus denses.
        const int tenus = std::min(e.nombre, PAR_EMETTEUR);
        const float periode = std::max(1 / e.debit, vie_moyenne / float(tenus));
        const float serre = std::min(4.f, std::max(1.f, std::min(float(e.nombre), vie_moyenne * e.debit) / float(tenus)));
        const float ecoule = t - e.attente;
        int de = std::max(0, int(std::ceil((ecoule - vie_max) / periode))), a = int(ecoule / periode);
        if (e.pendant > 0) a = std::min(a, std::min(e.nombre, int(e.pendant / periode) + 1) - 1);
        else if (ici.pendant > 0) a = std::min(a, int(ici.pendant / periode));
        Planche* p = nullptr;
        for (size_t k = 0; k < n_; k++) if (planches_[k].texture == e.texture && planches_[k].additif == e.additif) p = &planches_[k];
        if (!p || (!e.additif && p != &planches_[n_ - 1])) {
            if (n_ == planches_.size()) planches_.push_back({});
            p = &planches_[n_++];
            p->texture = p->lot.texture = e.texture; p->additif = e.additif; p->systeme = &s;
            p->lot.sommets.clear(); p->lot.indices.clear();
        }
        for (int k = de; k <= a && grains < GRAINS && couverture < 3 * ECRANS; k++) {
            if (saut_ > 1 && a - de > 3 && k % saut_) continue;
            Des des{melanger(ici.graine + uint32_t(n) * 7919u) + uint32_t(k)};
            const float un[2] = {0, 1};
            const auto& trajet = tr.trajets[std::min(tr.trajets.size() - 1, size_t(des.tirer(un) * float(tr.trajets.size())))];
            const float age = ecoule - float(k) * periode, vie = float(trajet.vie) * unite_, u = age / vie;
            const float taille = des.tirer(e.taille), large = des.tirer(e.large), haute = des.tirer(e.haute), tour = des.tirer(e.tour), rotation = des.tirer(e.rotation);
            const int teinte = std::min(15, int(des.tirer(un) * 16));
            const float phase = des.tirer(un), balance = des.tirer(e.balance), rythme = des.tirer(e.rythme);
            if (u < 0 || u >= 1) continue;
            const float r = u * 15;
            const int i = std::min(14, int(r));
            const float f = r - float(i);
            float c[4];
            for (int q = 0; q < 4; q++) c[q] = float(e.teintes[teinte][q]) * SIGNE * (float(e.vie[i][q]) + (float(e.vie[i + 1][q]) - float(e.vie[i][q])) * f) * SIGNE;
            const V3 chez_lui = tr.place(trajet, u);
            const float reste = ici.coupe[0] > 1e8f ? 1.f : borner((ici.coupe[1] - chez_lui.y) / std::max(0.01f, ici.coupe[1] - ici.coupe[0]), 0, 1);      // un faisceau s'arrête au mur
            if (reste <= 0) continue;
            V3 ou = ici.place.point(chez_lui);
            const V3 vers = oeil - ou;
            const float loin = norme(vers), devant = -scal(vers, avant);
            const float w = taille * large * (e.ampleur[i][0] + (e.ampleur[i + 1][0] - e.ampleur[i][0]) * f);
            const float h = taille * haute * (e.ampleur[i][1] + (e.ampleur[i + 1][1] - e.ampleur[i][1]) * f);
            if (devant < -w || loin > LOIN || w <= 0 || h <= 0) continue;
            float alpha = c[3] * e.force * ici.force * reste;
            const float dense = serre * (saut_ > 1 && a - de > 3 ? float(saut_) : 1.f);
            if (!e.additif && dense > 1) alpha = 1 - std::pow(std::max(0.f, 1 - alpha), dense);
            else if (dense > 1) alpha *= dense;
            alpha *= borner((devant - PRES) / std::max(0.8f, w * 0.5f), 0, 1);            // il s'efface avant de couvrir l'écran
            if (alpha < 0.004f) continue;
            const float eclat = e.additif ? std::max(1.f, std::min(alpha, 2.f)) : 1;
            alpha = std::min(alpha, 1.f);
            if (e.avance > 0 && loin > 0.01f) ou = ou + vers * (std::min(e.avance, loin * 0.6f) / loin);
            float angle = tour + rotation * age;
            if (balance > 0) angle += balance * std::sin((age * rythme * 0.1f + phase) * 6.2831853f);
            angle *= 0.0174533f;
            const float ca = std::cos(angle), sa = std::sin(angle);
            V3 x = droite, y = haut;
            if (e.a_plat) { x = {1, 0, 0}; y = {0, 0, 1}; }
            else if (e.dans_le_plan) { x = unite(ici.place.direction({1, 0, 0})); y = unite(ici.place.direction({0, 1, 0})); }
            const V3 ax = (x * ca + y * sa) * w, ay = (y * ca - x * sa) * h;
            const V3 coin0 = ou - ax * e.ancre[0] + ay * e.ancre[1];                     // en haut à gauche
            uint8_t k4[4];
            for (int q = 0; q < 3; q++) k4[q] = uint8_t(borner(c[q] * ici.teinte[q] * 128 * eclat, 0, 255));
            k4[3] = uint8_t(alpha * 255);
            Lot& lot = p->lot;
            if (lot.sommets.size() > 60000) break;
            const uint16_t b = uint16_t(lot.sommets.size());
            auto sommet = [&](V3 q, float su, float sv) { lot.sommets.push_back({q.x, q.y, q.z, su, sv, {k4[0], k4[1], k4[2], k4[3]}}); };
            sommet(coin0, 0, 0); sommet(coin0 + ax, 1, 0); sommet(coin0 - ay, 0, 1); sommet(coin0 + ax - ay, 1, 1);
            for (int q : {0, 1, 2, 2, 1, 3}) lot.indices.push_back(uint16_t(b + q));
            grains++;
            const float champ = 0.9f * std::max(0.3f, devant);                           // hauteur de l'écran à cette distance
            couverture += std::min(w, champ * 1.76f) * std::min(h, champ) / (champ * champ * 1.76f);
        }
    }
}

}  // namespace sm2
