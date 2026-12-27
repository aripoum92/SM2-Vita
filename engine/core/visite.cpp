#include <new>
#include "visite.hpp"
#include <algorithm>
#include <cstdio>

namespace sm2 {

std::vector<Emprise> lire_emprises(Ville& v, const std::string& cache) {
    std::vector<Emprise> r;
    const std::vector<std::string> noms = v.quartiers();
    if (FILE* f = std::fopen(cache.c_str(), "r")) {
        char nom[32];
        Emprise e;
        while (std::fscanf(f, "%31s %f %f %f %f", nom, &e.x0, &e.z0, &e.x1, &e.z1) == 5) { e.nom = nom; r.push_back(e); }
        std::fclose(f);
        if (r.size() == noms.size()) return r;
        r.clear();
    }
    for (const std::string& n : noms) {
        Emprise e{n, 0, 0, 0, 0};
        if (v.emprise(n, e.x0, e.z0, e.x1, e.z1)) r.push_back(e);
    }
    if (FILE* f = std::fopen(cache.c_str(), "w")) {
        for (const Emprise& e : r) std::fprintf(f, "%s %.1f %.1f %.1f %.1f\n", e.nom.c_str(), e.x0, e.z0, e.x1, e.z1);
        std::fclose(f);
    }
    return r;
}

std::vector<Salle> lire_salles(Ville& v, const std::string& cache) {
    std::vector<Salle> r;
    const std::vector<std::string> noms = v.salles();
    if (FILE* f = std::fopen(cache.c_str(), "r")) {
        char nom[32];
        Boite b;
        while (std::fscanf(f, "%31s %f %f %f %f %f %f", nom, &b.min.x, &b.min.y, &b.min.z, &b.max.x, &b.max.y, &b.max.z) == 7) r.push_back({nom, b});
        std::fclose(f);
        if (r.size() == noms.size()) return r;
        r.clear();
    }
    for (const std::string& n : noms) {
        Salle s{n, {}};
        if (!v.etendue(n, s.boite)) s.boite = Boite();
        if (s.boite.vide()) { s.boite.ajouter({0, 1e6f, 0}); }      // rien à montrer : jamais proche, mais comptée
        r.push_back(s);
    }
    if (FILE* f = std::fopen(cache.c_str(), "w")) {
        for (const Salle& s : r) std::fprintf(f, "%s %.1f %.1f %.1f %.1f %.1f %.1f\n", s.nom.c_str(), s.boite.min.x, s.boite.min.y, s.boite.min.z, s.boite.max.x, s.boite.max.y, s.boite.max.z);
        std::fclose(f);
    }
    return r;
}

void Visite::avancer(const Commandes& c, float dt) {
    struct Lieu { const char* nom; V3 p; float cap, pente; };
    static const Lieu LIEUX[] = {
        {"MIDTOWN", {-350, 260, -150}, 1.2f, -0.35f},
        {"THEATRE", {-60, 8, -200}, 3.49f, 0.03f},
        {"HOTEL PLAZA", {-60, 55, -430}, 0.1f, -0.05f},
        {"CENTRAL PARK", {-1500, 160, 0}, 1.4f, -0.25f},
        {"VUE DU FLEUVE", {-1900, 420, -1150}, 1.13f, -0.3f},
        {"SUD DE MANHATTAN", {2700, 300, -500}, 0.4f, -0.3f},
    };
    dt = std::min(dt, 0.1f);
    if (c.lieu_suivant) {
        rang_ = (rang_ + 1) % int(sizeof LIEUX / sizeof *LIEUX);
        oeil = LIEUX[rang_].p; cap = LIEUX[rang_].cap; pente = LIEUX[rang_].pente; lieu = LIEUX[rang_].nom;
        return;
    }
    cap += c.tourne * 1.9f * dt;
    pente = std::max(-1.45f, std::min(1.45f, pente + c.incline * 1.4f * dt));
    float v = (c.rapide ? 160.f : 35.f) * dt;
    V3 av{std::sin(cap) * std::cos(pente), std::sin(pente), std::cos(cap) * std::cos(pente)}, droite{std::cos(cap), 0, -std::sin(cap)};
    oeil = oeil + av * (c.avance * v) + droite * (c.cote * v) + V3{0, c.monte * v, 0};
    oeil.y = std::max(1.7f, std::min(900.f, oeil.y));
}

float Visite::distance(const Emprise& e, V3 o) const {
    float dx = std::max({e.x0 - o.x, o.x - e.x1, 0.f}), dz = std::max({e.z0 - o.z, o.z - e.z1, 0.f});
    return std::sqrt(dx * dx + dz * dz);
}

float Visite::part_prete(const std::vector<Emprise>& e, V3 de, float rayon) const {
    int n = 0, la = 0;
    for (const Emprise& q : e) if (distance(q, de) < std::min(rayon, visible_a)) { n++; la += presents.count(q.nom) != 0; }
    return n ? float(la) / float(n) : 1.f;
}

bool Visite::pret(const std::vector<Emprise>& e, V3 de, float rayon) const {
    for (const Emprise& q : e) if (!presents.count(q.nom) && distance(q, de) < std::min(rayon, visible_a)) return false;
    return true;
}

bool Visite::prochain(const std::vector<Emprise>& e, std::string& nom, bool& detail) const {
    for (const Salle& s : salles)
        if (!presents.count(s.nom) && besoin(s, SEUIL)) { nom = s.nom; detail = true; return true; }
    if (!trajet.empty()) {
        float tot = 1e30f;
        for (const Etape& q : trajet) {
            const auto i = presents.find(q.nom);
            const bool la = i != presents.end();
            if (q.fin < horloge || (la && (i->second || !q.detail))) continue;
            const float rang = q.debut + (la ? 4 : 0);             // un quartier sans ses détails peut attendre un peu
            if (rang < tot) { tot = rang; nom = q.nom; detail = q.detail; }
        }
        return tot < 1e30f;
    }
    // Les détails servent près du sol ; de haut, la version lointaine suffit plus vite.
    float pres = std::max(0.f, detail_a - std::max(0.f, oeil.y - 150) * 0.5f);
    float mieux = 1e30f;
    for (const Emprise& q : e) {
        float d = distance(q);
        if (d > visible_a) continue;
        auto i = presents.find(q.nom);
        bool veut = d <= pres, manque = i == presents.end();
        const bool refaire = !manque && a_refaire.count(q.nom);
        if (!manque && !refaire && i->second == veut) continue;
        if (!manque && !refaire && i->second && d <= pres + MARGE) continue;       // on garde un détail encore proche
        if (refaire && i->second && d <= pres + MARGE) veut = true;
        // Combler les trous d'abord ; à distance égale, ce qui est devant la caméra passe avant ce qu'elle ne montre pas.
        const V3 vers{(q.x0 + q.x1) / 2 - oeil.x, 0, (q.z0 + q.z1) / 2 - oeil.z};
        const float devant = d > 1 && (regard.x != 0 || regard.z != 0) ? (vers.x * regard.x + vers.z * regard.z) / std::max(1.f, std::hypot(vers.x, vers.z)) : 1;
        float rang = manque ? d * (devant > 0.3f ? 1 : 1.8f) : veut || refaire ? d + 60 : d + 5000;
        if (rang < mieux) { mieux = rang; nom = q.nom; detail = veut; }
    }
    return mieux < 1e30f;
}

void Visite::suivre(const std::vector<Emprise>& e, const std::vector<V3>& points, float pas) {
    constexpr float VUE = 650, PRES = 50, HAUT = 110;
    trajet.clear();
    horloge = 0;
    // Au-dessus de l'eau, la ligne des toits se voit de loin et les quartiers proches sont rares : on en prend davantage.
    constexpr float LARGE = 1100;
    std::vector<float> vue(points.size(), VUE);
    for (size_t k = 0; k < points.size(); k++) {
        int n = 0;
        for (const Emprise& q : e) n += distance(q, points[k]) < VUE;
        if (n < 9) vue[k] = LARGE;
    }
    for (const Emprise& q : e) {
        Etape x{q.nom, 1e9f, -1, false};
        for (size_t k = 0; k < points.size(); k++) {
            const V3 p = points[k];
            const float d = distance(q, p), t = float(k) * pas;
            if (p.y < -50 || d > std::min(vue[k], visible_a)) continue;
            const V3 a = points[k ? k - 1 : 0], b = points[std::min(k + 1, points.size() - 1)];
            const bool vite = std::hypot(b.x - a.x, b.z - a.z) > 30 * pas * 2;       // à cette allure, seuls les murs que l'on frôle se détaillent
            if (d < (vite ? PRES : detail_a) && p.y < HAUT + (vite ? 0 : 60)) x.detail = true;
            x.debut = std::min(x.debut, t); x.fin = std::max(x.fin, t + pas);
        }
        if (x.fin >= 0) trajet.push_back(x);
    }
}

float Visite::avance(float secondes) const {
    int n = 0, la = 0;
    for (const Etape& q : trajet) {
        if (q.debut > horloge + secondes || q.fin < horloge) continue;
        n++;
        const auto i = presents.find(q.nom);
        la += i != presents.end() && (i->second || !q.detail);
    }
    return n ? float(la) / float(n) : 1.f;
}

std::vector<std::string> Visite::a_retirer(const std::vector<Emprise>& e) const {
    std::vector<std::string> r;
    if (!trajet.empty()) {
        for (const auto& p : presents) {
            const auto i = std::find_if(trajet.begin(), trajet.end(), [&](const Etape& q) { return q.nom == p.first; });
            if (i != trajet.end() && i->fin >= horloge - 1) continue;
            const auto q = std::find_if(e.begin(), e.end(), [&](const Emprise& x) { return x.nom == p.first; });
            if (q != e.end() && distance(*q, ancre) > 500) r.push_back(p.first);
        }
        return r;
    }
    for (const Emprise& q : e)
        if (presents.count(q.nom) && distance(q) > visible_a + MARGE) r.push_back(q.nom);
    for (const Salle& s : salles) if (presents.count(s.nom) && !besoin(s, SEUIL * 4)) r.push_back(s.nom);
    return r;
}

bool Atelier::travailler(Ville& v) {
    int s = etat.load(std::memory_order_acquire);
    if (s == FIN) return false;
    if (s == DEMANDE) {
        bool bon = false;
        try { bon = nom == "HORIZON" ? v.charger_horizon(q) : v.charger(nom, detail, q); }
        catch (const std::bad_alloc&) { q = Quartier(); a_court = true; }
        int attendu = DEMANDE;
        etat.compare_exchange_strong(attendu, bon ? PRET : ECHEC, std::memory_order_acq_rel);
    }
    return true;
}

}  // namespace sm2
