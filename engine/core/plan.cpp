#include "plan.hpp"
#include <algorithm>

namespace sm2 {

namespace {
constexpr uint32_t MARQUE = 0x314C5053;        // « SPL1 »
uint32_t somme(const std::vector<SommetCarte>& s) {
    uint32_t n = 2166136261u;
    const uint8_t* o = reinterpret_cast<const uint8_t*>(s.data());
    for (size_t i = 0; i < s.size() * sizeof(SommetCarte); i++) n = (n ^ o[i]) * 16777619u;
    return n;
}
}  // namespace

void PlanVille::ajouter(const TuileCarte& t) {
    for (uint16_t i : t.indices) if (i < t.sommets.size()) sommets.push_back(t.sommets[i]);
}

void PlanVille::mesurer() {
    if (sommets.empty()) return;
    x0 = z0 = 1e9f; x1 = z1 = -1e9f;
    for (const SommetCarte& s : sommets) { x0 = std::min(x0, s.x); x1 = std::max(x1, s.x); z0 = std::min(z0, s.z); z1 = std::max(z1, s.z); }
}

bool PlanVille::etape(Archive& a) {
    if (prochain_ >= noms_.size()) return false;
    const std::string nom = noms_[prochain_++];
    Paquet p;
    Modele m;
    TuileCarte t;
    if (a.charger(nom, p))
        if (const Ressource* r = p.trouver("MINIMAP_" + nom, R_MODELE))
            if (lire_modele(r->nom, p.vue(*r), m) && fabriquer_tuile(nom, m, t)) ajouter(t);
    mesurer();
    return prochain_ < noms_.size();
}

bool PlanVille::ecrire(const std::string& chemin) const {
    const std::string neuf = chemin + ".neuf";
    FILE* f = std::fopen(neuf.c_str(), "wb");
    if (!f) return false;
    const uint32_t e[4] = {MARQUE, uint32_t(sommets.size()), uint32_t(sizeof(SommetCarte)), somme(sommets)};
    bool ok = std::fwrite(e, 4, 4, f) == 4 && std::fwrite(sommets.data(), sizeof(SommetCarte), sommets.size(), f) == sommets.size();
    ok = !std::fclose(f) && ok;
    if (ok) { std::remove(chemin.c_str()); ok = !std::rename(neuf.c_str(), chemin.c_str()); }
    return ok;
}

bool PlanVille::lire(const std::string& chemin) {
    FILE* f = std::fopen(chemin.c_str(), "rb");
    if (!f) return false;
    uint32_t e[4] = {};
    std::vector<SommetCarte> s;
    bool ok = std::fread(e, 4, 4, f) == 4 && e[0] == MARQUE && e[1] && e[1] % 3 == 0 && e[1] < 3000000 && e[2] == sizeof(SommetCarte);
    if (ok) {
        s.resize(e[1]);
        ok = std::fread(s.data(), sizeof(SommetCarte), s.size(), f) == s.size() && somme(s) == e[3];
    }
    std::fclose(f);
    if (!ok) return false;
    *this = PlanVille();
    sommets.swap(s);
    commence_ = true;
    mesurer();
    return true;
}

}  // namespace sm2
