#include "archive.hpp"
#include <mutex>

namespace sm2 {

namespace {
constexpr uint32_t PAS_TABLE = 0x38, PAS_RESSOURCE = 0x28, LONGUEUR_NOM = 0x1C;

// Nom de ressource : majuscules, chiffres, _ - . puis des zéros jusqu'au bout du champ.
bool nom_valable(Vue v, size_t p, std::string& nom) {
    if (!v.contient(p, LONGUEUR_NOM)) return false;
    nom = v.texte(p, LONGUEUR_NOM);
    if (nom.size() < 2 || nom.size() >= LONGUEUR_NOM) return false;
    for (char c : nom)
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
    for (size_t i = nom.size(); i < LONGUEUR_NOM; i++) if (v.d[p + i]) return false;
    return true;
}
}  // namespace

const Ressource* Paquet::trouver(const std::string& n, uint8_t type) const {
    for (const Ressource& r : ressources) if (r.type == type && r.nom == n) return &r;
    return nullptr;
}

Archive::~Archive() { if (f_) std::fclose(f_); }

bool Archive::ouvrir(const std::string& chemin) {
    chemin_ = chemin;
    f_ = std::fopen(chemin.c_str(), "rb");
    if (!f_) { erreur_ = "fichier introuvable : " + chemin; return false; }
    Octets tete(0x30);
    if (std::fread(tete.data(), 1, tete.size(), f_) != tete.size()) { erreur_ = "fichier trop court"; return false; }
    uint32_t base = Vue(tete).u32(0x10);
    if (base < 0x100 || base > 0x100000) { erreur_ = "ce n'est pas AMALGA.PAK"; return false; }
    Octets table(base - 0x30);
    if (std::fread(table.data(), 1, table.size(), f_) != table.size()) { erreur_ = "table coupée"; return false; }
    Vue v(table);
    for (size_t p = 0; v.contient(p, PAS_TABLE); p += PAS_TABLE) {
        std::string nom = v.texte(p, LONGUEUR_NOM);
        if (nom.empty()) break;
        if (v.u32(p + 0x1C) == 0x13000000) table_[nom] = {base + v.u32(p + 0x20), v.u32(p + 0x24)};
    }
    if (table_.empty()) { erreur_ = "aucun paquet dans l'archive"; return false; }
    return true;
}

std::vector<std::string> Archive::noms() const {
    std::vector<std::string> r;
    for (auto& e : table_) r.push_back(e.first);
    return r;
}

bool Archive::charger(const std::string& nom, Paquet& p) {
    auto e = table_.find(nom);
    if (e == table_.end()) { erreur_ = "paquet absent : " + nom; return false; }
    p.nom = nom;
    p.octets.resize(e->second.taille);
    p.ressources.clear();
    {
        std::lock_guard<std::mutex> l(lecture_);
        if (std::fseek(f_, long(e->second.debut), SEEK_SET) || std::fread(p.octets.data(), 1, p.octets.size(), f_) != p.octets.size()) {
            erreur_ = "lecture coupée : " + nom;
            return false;
        }
    }
    Vue v(p.octets);
    uint32_t base = v.u32(0x18);
    std::string n;
    for (size_t q = 0x30; q + PAS_RESSOURCE <= base;) {
        uint32_t type = v.u32(q + 0x1C), debut = v.u32(q + 0x20), taille = v.u32(q + 0x24);
        if (taille && nom_valable(v, q, n) && v.contient(size_t(base) + debut, taille)) {
            p.ressources.push_back({n, uint8_t(type >> 24), base + debut, taille});
            q += PAS_RESSOURCE;
        } else {
            q += 4;
        }
    }
    return true;
}

std::shared_ptr<const Paquet> Archive::partage(const std::string& nom) {
    static std::mutex verrou;
    static std::map<std::string, std::weak_ptr<const Paquet>> tenus;
    const std::string cle = chemin_ + '|' + nom;
    {
        std::lock_guard<std::mutex> l(verrou);
        auto i = tenus.find(cle);
        if (i != tenus.end()) { if (auto p = i->second.lock()) return p; tenus.erase(i); }
    }
    auto p = std::make_shared<Paquet>();           // lu hors du verrou : deux fils peuvent le lire à la fois, l'un des deux exemplaires part aussitôt
    if (!charger(nom, *p)) return nullptr;
    std::lock_guard<std::mutex> l(verrou);
    auto& t = tenus[cle];
    if (auto q = t.lock()) return q;
    t = p;
    return p;
}

}  // namespace sm2
