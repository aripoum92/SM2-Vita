// Les voix : passants, malfrats, commerçants, Spider-Man. Chaque personnage du disque porte la liste de ses groupes de répliques ; les scripts
// demandent un groupe (« VMA_PAIN_INFORMANT_MALE ») ou une réplique précise (« SMVME001 »). Au combat, le moment où ils parlent est à nous.
#include "voix.hpp"
#include "bruiteur.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cmath>

namespace sm2 {

namespace {
std::string capitales(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 32); return s; }
}  // namespace

// Fiche d'un groupe : 0x38 octets, le nom à +0 (longueur 0x18 à +1F), le nombre de répliques à +2C, un repère à +30 et +34.
// Puis, dans le même ordre, une table par groupe non vide : sa taille, un repère, et 0x30 octets par réplique, nom en tête.
FicheVoix lire_voix(Vue v) {
    FicheVoix fiche;
    auto& l = fiche.groupes;
    // Huit nombres après un repère ; celui d'un personnage a un numéro de voix, entier et non nul.
    for (size_t p = 0; p < 0x4000 && v.contient(p, 36); p += 4) {
        if (v.u32(p) != 0xCDCDCD01u) continue;
        std::array<float, 8> x;
        bool entiers = true;
        for (size_t k = 0; k < 8; k++) { x[k] = v.f32(p + 4 + 4 * k); entiers = entiers && std::fabs(x[k]) < 1000 && x[k] == std::floor(x[k]); }
        if (entiers && x[4] > 0) { fiche.nombres = x; break; }
    }
    std::vector<std::pair<std::string, int>> g;
    size_t fin = 0;
    for (size_t p = 0; v.contient(p, 0x38);) {
        if (v.u8(p + 0x1F) != 0x18 || v.u32(p + 0x34) != 0xA1A1A1A1u || v.u32(p + 0x2C) >> 8 != 0x010100u || v.u8(p) < 'A' || v.u8(p) > 'Z') { p += 4; continue; }
        g.emplace_back(v.texte(p, 0x1C), int(v.u8(p + 0x2C)));
        p += 0x38;
        fin = p;
    }
    size_t q = fin;
    for (const auto& x : g) {
        std::vector<std::string>& noms = l[x.first];
        if (!x.second) continue;
        const uint32_t taille = uint32_t(x.second) * 0x30;
        while (v.contient(q, 16 + taille) && !(v.u32(q + 4) == taille && v.u32(q + 8) == 0xE3E3E3E3u)) q += 4;
        if (!v.contient(q, 16 + taille)) break;
        q += 16;
        for (int k = 0; k < x.second; k++, q += 0x30) { const std::string n = v.u8(q) >= 'A' && v.u8(q) <= 'Z' ? v.texte(q, 0x18) : ""; if (n.size() > 3 && n != "NULL_SOUND") noms.push_back(n); }
    }
    return fiche;
}

std::string prefixe_voix(const FicheVoix& g) {
    for (const auto& x : g.groupes) for (const std::string& n : x.second) if (n.size() > 5 && (!n.compare(2, 3, "AIV") || !n.compare(2, 3, "KOD") || !n.compare(2, 3, "HIT"))) return n.substr(0, 2);
    return "";
}

// ------------------------------------------------------------------ dans la ville

float Monde::vie_de(const Entite& e) const {
    if (e.numero == heros_) return Combat::VIE_HEROS;
    const auto v = e.variables.find("MAX_HIT_POINTS");
    if (v != e.variables.end() && v->second > 0) return v->second;
    if (e.acteur && e.acteur->modele && e.acteur->modele->combat.vie) return float(e.acteur->modele->combat.vie);
    if (e.voyou && combat) { const auto k = combat->vies.find(e.modele); if (k != combat->vies.end()) return k->second; }
    return 100;
}

const FicheVoix* Monde::voix_de(const Entite& e) const {
    if (e.numero == heros_) return &voix_heros_;
    if (e.acteur && e.acteur->modele && !e.acteur->modele->voix.vide()) return &e.acteur->modele->voix;
    auto i = voix_lues_.find(e.modele);
    if (i == voix_lues_.end()) {
        if (const auto m = coulisses.modele(e.modele)) if (!m->voix.vide()) i = voix_lues_.emplace(e.modele, m->voix).first;
    }
    if (i != voix_lues_.end()) return &i->second;
    if (combat) { const auto k = combat->voix.find(e.modele); if (k != combat->voix.end()) return &k->second; }
    if (!e.modele.compare(0, 4, "PED_")) return &voix_passants_;
    if (e.voyou && combat && !combat->voix.empty()) return &combat->voix.begin()->second;
    return nullptr;
}

// Le nom complet d'une réplique dépend de la voix de celui qui parle : « VME001 » devient IMWYVME001.
std::string Monde::replique_de(const Entite& e, const std::string& groupe) {
    const FicheVoix* g = voix_de(e);
    if (!g || !bruiteur) return "";
    const auto l = g->groupes.find(capitales(groupe));
    if (l == g->groupes.end() || l->second.empty()) return "";
    const std::string p = capitales(e.prefixe), q = p.empty() ? prefixe_voix(*g) : "";
    const size_t n = l->second.size(), debut = size_t(std::rand()) % n;
    for (size_t k = 0; k < n; k++) {
        const std::string& s = l->second[(debut + k) % n];
        for (const std::string& essai : {p + s, s, q + s}) if (essai != e.derniere && bruiteur->duree(essai) > 0) return essai;
    }
    return "";
}

void Monde::dire(uint32_t n, const std::string& nom) {
    const std::string N = capitales(nom);
    // Une réplique finit par son numéro. Le reste (sirène, crissement) est un bruit, là où il se passe : il n'interrompt personne.
    if (N.size() < 4 || N.find_first_not_of("0123456789", N.size() - 3) != std::string::npos) { if (const V3 p = position(n); bruiteur) bruiteur->jouer(N, 1, &p, false); return; }
    parleur_ = n;
    dit_ = N;
    dits_++;
    parole_ = bruiteur ? bruiteur->duree(N) : 1.5f;
    if (bruiteur && parole_ > 0) {
        const float d = n == heros_ || !entites_.count(n) || !scene.empty() || marky_vue_.active ? 0 : norme(position(n) - pieds_);      // en scène, tout le monde s'entend
        const float k = d < 8 ? 1 : d > 45 ? 0 : 1 - (d - 8) / 37;
        if (k > 0) bruiteur->parler(N, 1.4f * k * k);
    }
    if (parole_ <= 0) parole_ = 2;                        // voix absente du fichier de sons : la scène garde un rythme lisible
}

// Une réplique au hasard d'un groupe. Faux s'il n'a rien à dire. `presse` : les cris du combat ne coupent la parole à personne.
bool Monde::dire_groupe(uint32_t n, const std::string& groupe, bool presse) {
    if (!presse && parole_ > 0) return false;
    Entite* e = n == heros_ ? &heros_voix_ : entite(n);
    if (!e) return false;
    if (n == heros_) e->numero = heros_;
    const std::string s = replique_de(*e, groupe);
    if (s.empty()) return false;
    e->derniere = s;
    dire(n, s);
    return true;
}

// Au combat : ils se préviennent, provoquent, se plaignent ; Spider-Man répond.
void Monde::brailler(float dt) {
    cri_ = std::max(0.f, cri_ - dt);
    if (!combat || !bruiteur) return;
    bool lutte = false;
    for (Adversaire& a : combat->groupe) {
        const bool nouveau = a.etat != a.etat_dit;
        const auto avant = a.etat_dit;
        a.etat_dit = a.etat;
        if (a.mene || a.gele || !a.visible || (a.passif && avant == Adversaire::GUETTE) || norme(a.pieds - pieds_) > 30) continue;
        lutte = lutte || (a.debout() && a.etat != Adversaire::GUETTE);
        if (!nouveau || parole_ > 0) continue;
        const char* g = nullptr;
        float chance = 0;
        switch (a.etat) {
        case Adversaire::APPROCHE: if (avant == Adversaire::GUETTE) { g = combat->restants() > 1 ? "SPOT_SPIDEY" : "NOTICED_SPIDEY_ALONE"; chance = 0.7f; } break;
        case Adversaire::TOUCHE: g = a.cote > 2 ? "DISARM" : "PAIN"; chance = a.cote > 2 ? 0.8f : 0.35f; break;
        case Adversaire::ENGLUE: g = a.ligote ? "WEB_TIED" : "BLINDED"; chance = 0.6f; break;
        case Adversaire::PROJETE: g = "PAIN"; chance = 0.5f; break;
        case Adversaire::HORS_COMBAT: g = "DEATH"; chance = 0.7f; break;
        default: break;
        }
        if (g && float(std::rand() % 1000) < chance * 1000) dire_groupe(a.id, g, false);
        if (a.etat == Adversaire::HORS_COMBAT) cri_ = std::min(cri_, 1.5f);
    }
    if (!lutte || cri_ > 0 || parole_ > 0 || !scene.empty() || !permis().bouger) return;
    cri_ = 5 + float(std::rand() % 50) * 0.1f;
    // Une fois sur trois c'est lui qui les provoque ; et l'on répond à une provocation.
    if (std::rand() % 3 == 0 && costume != "peter_parker") { dire_groupe(heros_, provoque_ ? "TAUNT_RESP" : "TAUNT", false); provoque_ = false; return; }
    std::vector<uint32_t> l;
    for (const Adversaire& a : combat->groupe) if (!a.mene && !a.gele && a.visible && a.debout() && a.etat != Adversaire::GUETTE && norme(a.pieds - pieds_) < 25) l.push_back(a.id);
    if (!l.empty()) provoque_ = dire_groupe(l[size_t(std::rand()) % l.size()], "TAUNT", false);
}

}  // namespace sm2
