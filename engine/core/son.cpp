#include "son.hpp"
#include <algorithm>

namespace sm2 {

namespace {
constexpr uint32_t TRANCHE = 0x800;                      // alternance des canaux en stéréo
struct Verrou {                                          // tenu quelques instructions, par le jeu et le lecteur seulement
    std::atomic_flag& f;
    explicit Verrou(std::atomic_flag& x) : f(x) { while (f.test_and_set(std::memory_order_acquire)) {} }
    ~Verrou() { f.clear(std::memory_order_release); }
};
}  // namespace

void Adpcm::bloc(const uint8_t* p, int16_t* s) {
    static const int K1[5] = {0, 60, 115, 98, 122}, K2[5] = {0, 0, -52, -55, -60};
    const int decalage = std::min(p[0] & 15, 12), filtre = std::min(p[0] >> 4, 4);
    for (int i = 0; i < 28; i++) {
        int n = p[2 + i / 2] >> (i & 1 ? 4 : 0) & 15;
        if (n > 7) n -= 16;
        const int v = (n * 4096 >> decalage) + ((a * K1[filtre] + b * K2[filtre] + 32) >> 6);
        b = a;
        a = std::min(32767, std::max(-32768, v));
        s[i] = int16_t(a);
    }
}

// ------------------------------------------------------------------ paquet

PaquetSons::~PaquetSons() { if (f_) std::fclose(f_); }

size_t PaquetSons::lire(uint64_t p, uint8_t* s, size_t n) {
    if (!f_ || std::fseek(f_, long(p), SEEK_SET)) return 0;
    return std::fread(s, 1, n, f_);
}

bool PaquetSons::ouvrir(const std::string& chemin) {
    f_ = std::fopen(chemin.c_str(), "rb");
    if (!f_) return false;
    std::setvbuf(f_, nullptr, _IONBF, 0);                // on lit déjà par gros morceaux
    Octets t(0x8000);
    t.resize(lire(0, t.data(), t.size()));
    size_t base = 0;                                     // les banques commencent au premier secteur marqué
    for (size_t p = 0x800; p + 8 <= t.size() && !base; p += 0x800) if (!std::memcmp(&t[p], "WAVEBK11", 8)) base = p;
    if (!base) return false;
    const Vue r(t);
    for (size_t e = 0x258; e + 0x28 <= base; e += 0x28) {
        const std::string nom = r.texte(e, 0x1C);
        if (nom.empty()) break;
        const uint64_t debut = base + uint64_t(r.u32(e + 0x20));
        Octets h(0x80);
        if (lire(debut, h.data(), h.size()) != h.size() || std::memcmp(h.data(), "WAVEBK11", 8)) continue;
        const uint32_t taille = Vue(h).u32(0x10);
        if (taille < 0x80 || taille > 4 * 1024 * 1024) continue;
        h.resize(taille);
        if (lire(debut, h.data(), taille) != taille) continue;
        const Vue v(h);
        const uint32_t n = v.u32(0x40), table = v.u32(0x44), noms = v.u32(0x64);
        for (uint32_t i = 0; i < n; i++) {
            const size_t q = table + size_t(i) * 0x28;
            if (!v.contient(q, 0x28)) break;
            const uint8_t codec = v.u8(q + 4), drapeaux = v.u8(q + 5);
            Son s;
            s.banque = nom;
            s.canaux = v.u8(q + 6) == 3 ? 2 : 1;
            s.octets = v.u32(q + 8);
            s.echantillons = std::min(v.u32(q + 0xC), s.octets / uint32_t(16 * s.canaux) * 28);
            s.taux = int(v.u32(q + 0x20));
            s.boucle = drapeaux & 8;
            s.position = debut + (drapeaux & 2 ? 0 : taille) + v.u32(q + 0x1C);
            if (codec == 4 && s.taux >= 4000 && s.taux <= 96000 && s.echantillons) sons_.emplace(v.texte(noms + v.u32(q), 64), s);
        }
    }
    return !sons_.empty();
}

const Son* PaquetSons::trouver(const std::string& nom) const {
    auto i = sons_.find(nom);
    return i == sons_.end() ? nullptr : &i->second;
}

std::vector<std::string> PaquetSons::noms(const std::string& debut) const {
    std::vector<std::string> r;
    for (auto i = sons_.lower_bound(debut); i != sons_.end() && i->first.compare(0, debut.size(), debut) == 0; ++i) r.push_back(i->first);
    return r;
}

size_t PaquetSons::retenir(const std::string& banque, uint32_t max, const std::string& debut) {
    size_t total = 0;
    for (auto& s : sons_) {
        Son& x = s.second;
        if (x.banque != banque || x.donnees || x.canaux != 1 || x.octets > max || s.first.compare(0, debut.size(), debut)) continue;
        auto o = std::make_shared<Octets>(x.octets);
        if (lire(x.position, o->data(), o->size()) != o->size()) continue;
        x.donnees = o;
        total += x.octets;
    }
    return total;
}

std::shared_ptr<const Octets> PaquetSons::preter(const std::string& nom) {
    for (size_t i = 0; i < prets_.size(); i++) if (prets_[i].first == nom) { std::rotate(prets_.begin() + long(i), prets_.begin() + long(i) + 1, prets_.end()); return prets_.back().second; }
    const Son* s = trouver(nom);
    if (!s) return nullptr;
    size_t total = s->octets;
    for (const auto& x : prets_) total += x.second->size();
    while (total > PRETS && !prets_.empty()) { total -= prets_.front().second->size(); prets_.erase(prets_.begin()); }
    auto o = std::make_shared<Octets>(s->octets);
    if (lire(s->position, o->data(), o->size()) != o->size()) return nullptr;
    prets_.push_back({nom, o});
    return o;
}

// ------------------------------------------------------------------ fil du jeu

int Melangeur::jouer(const std::string& nom, float volume, float cote, float hauteur, bool boucle) {
    const Son* s = paquet_.trouver(nom);
    if (!s || s->canaux != 1 || (!s->donnees && s->octets > COURT)) return -1;
    for (int i = 0; i < VOIX; i++) {
        Voix& v = voix_[size_t(i)];
        if (v.etat.load(std::memory_order_acquire)) continue;
        v.donnees = s->donnees;
        v.echantillons = s->echantillons;
        v.boucle = boucle;
        v.malgre = gel.load();
        v.taux = float(s->taux);
        v.d = Adpcm();
        v.lus = 0;
        v.fraction = 1;
        v.avant = v.apres = 0;
        v.generation++;
        const int numero = i | int(v.generation & 0xFFFFF) << 8;
        regler(numero, volume, cote, hauteur);
        v.g = v.gauche; v.dr = v.droite;
        if (!s->donnees) v.nom = nom;                    // le fil de lecture l'apporte : quelques centièmes de seconde
        v.etat.store(s->donnees ? 1 : 3, std::memory_order_release);
        return numero;
    }
    return -1;
}

void Melangeur::regler(int n, float volume, float cote, float hauteur) {
    if (n < 0 || (n & 0xFF) >= VOIX) return;
    Voix& v = voix_[size_t(n & 0xFF)];
    if (int(v.generation & 0xFFFFF) != n >> 8) return;
    const float c = std::min(1.f, std::max(-1.f, cote));
    v.gauche = volume * std::sqrt(0.5f * (1 - c));       // puissance constante
    v.droite = volume * std::sqrt(0.5f * (1 + c));
    v.hauteur = std::min(4.f, std::max(0.1f, hauteur));
}

void Melangeur::couper(int n) {
    if (n < 0 || (n & 0xFF) >= VOIX) return;
    Voix& v = voix_[size_t(n & 0xFF)];
    if (int(v.generation & 0xFFFFF) != n >> 8) return;
    int joue = 1, attend = 3;
    if (!v.etat.compare_exchange_strong(joue, 2) && !v.etat.compare_exchange_strong(attend, 4)) { joue = 1; v.etat.compare_exchange_strong(joue, 2); }
}

void Melangeur::lancer(Piste p, const std::string& nom, float volume, float fondu, const std::string& suite) {
    Flux& f = flux_[p];
    {
        Verrou v(f.verrou);
        f.nom = nom;
        f.suite = suite;
        f.hauteur = 1;
        f.demande.fetch_add(1, std::memory_order_release);
    }
    this->volume(p, volume, fondu);
}

void Melangeur::volume(Piste p, float v, float fondu) {
    flux_[p].vitesse = 1 / std::max(0.01f, fondu);
    flux_[p].cible = v;
}

void Melangeur::arreter(Piste p, float fondu) {
    Flux& f = flux_[p];
    if (!f.actif()) return;
    f.vitesse = 1 / std::max(0.01f, fondu);
    f.cible = -1;                                        // sous zéro : couper une fois le silence atteint
}

// ------------------------------------------------------------------ fil de lecture

bool Melangeur::remplir(Flux& f) {
    int d = f.demande.load(std::memory_order_acquire);
    if (d != f.vue.load(std::memory_order_relaxed)) {
        std::string nom, suite;
        { Verrou v(f.verrou); nom = f.nom; suite = f.suite; d = f.demande.load(std::memory_order_acquire); }
        f.son = paquet_.trouver(nom);
        f.apres = suite.empty() ? nullptr : paquet_.trouver(suite);
        if (!f.son) f.son = f.apres;
        f.place = f.rendus = 0;
        f.d[0] = f.d[1] = Adpcm();
        f.fini.store(!f.son, std::memory_order_release);
        if (f.son) f.taux = float(f.son->taux);
        f.vider.store(true, std::memory_order_release);
        f.vue.store(d, std::memory_order_release);
        return true;
    }
    if (!f.son || f.vider.load(std::memory_order_acquire) || f.fini.load(std::memory_order_acquire) || !f.actif()) return false;
    const uint32_t e = f.ecrits.load(std::memory_order_relaxed);
    const uint32_t morceau = sizeof f.lecture / uint32_t(f.son->canaux) / 16 * 28;
    if (Flux::RESERVE - (e - f.joues.load(std::memory_order_acquire)) < morceau + 28) return false;

    const Son& s = *f.son;
    const uint32_t voulu = std::min(uint32_t(sizeof f.lecture), s.octets - f.place);
    const uint32_t lu = voulu ? uint32_t(paquet_.lire(s.position + f.place, f.lecture, voulu)) : 0;
    const uint32_t utile = s.canaux == 2 ? lu / (2 * TRANCHE) * (TRANCHE / 16) : lu / 16;              // blocs par canal
    const uint32_t n = std::min(utile * 28, s.echantillons - f.rendus);
    int16_t b[28];
    for (uint32_t i = 0; i * 28 < n; i++)
        for (int c = 0; c < 2; c++) {
            const uint32_t p = s.canaux == 1 ? i * 16 : (i / (TRANCHE / 16) * 2 + uint32_t(c)) * TRANCHE + i % (TRANCHE / 16) * 16;
            if (c < s.canaux) f.d[c].bloc(f.lecture + p, b);
            for (uint32_t k = 0; k < 28 && i * 28 + k < n; k++) f.r[c][(e + i * 28 + k) & (Flux::RESERVE - 1)] = b[k];
        }
    f.ecrits.store(e + n, std::memory_order_release);
    f.place += lu;
    f.rendus += n;
    if (!n || f.rendus >= s.echantillons || f.place >= s.octets) {
        const Son* suivant = f.apres ? f.apres : s.boucle ? f.son : nullptr;
        if (!suivant || (!n && !f.place)) f.fini.store(true, std::memory_order_release);
        else {
            f.son = suivant;
            f.place = f.rendus = 0;
            f.d[0] = f.d[1] = Adpcm();
        }
    }
    return true;
}

bool Melangeur::alimenter() {
    bool travail = false;
    for (Flux& f : flux_) travail |= remplir(f);
    for (Voix& v : voix_) {                              // un seul à la fois : les flux d'abord
        const int etat = v.etat.load(std::memory_order_acquire);
        if (etat == 4) { v.etat.store(0, std::memory_order_release); continue; }
        if (etat != 3) continue;
        v.donnees = paquet_.preter(v.nom);
        int attend = 3;
        if (!v.donnees || !v.etat.compare_exchange_strong(attend, 1)) v.etat.store(0, std::memory_order_release);
        return true;
    }
    return travail;
}

// ------------------------------------------------------------------ fil de la carte son

bool Melangeur::suivant(Voix& v) {
    if (v.lus >= v.echantillons) {
        if (!v.boucle) return false;
        v.lus = 0;
        v.d = Adpcm();
    }
    const uint32_t k = v.lus % 28;
    if (!k) {
        const size_t p = size_t(v.lus / 28) * 16;
        if (p + 16 > v.donnees->size()) return false;
        v.d.bloc(v.donnees->data() + p, v.bloc.data());
    }
    v.avant = v.apres;
    v.apres = v.bloc[k];
    v.lus++;
    return true;
}

void Melangeur::melanger(int16_t* sortie, int images) {
    constexpr int PAQUET = 256;
    float m[PAQUET * 2];
    for (int fait = 0; fait < images; fait += PAQUET) {
        const int n = std::min(PAQUET, images - fait);
        std::fill(m, m + n * 2, 0.f);
        const bool gele = gel.load();
        for (Voix& v : voix_) {
            const int etat = v.etat.load(std::memory_order_acquire);
            if (!etat || etat > 2) continue;
            const bool tait = etat == 2 || (gele && !v.malgre);
            if (etat == 1 && tait && v.g <= 0 && v.dr <= 0) continue;
            const float e = effets.load(), g1 = tait ? 0 : v.gauche.load() * e, d1 = tait ? 0 : v.droite.load() * e;
            const float pg = (g1 - v.g) / float(n), pd = (d1 - v.dr) / float(n);
            const double pas = double(v.taux * v.hauteur.load()) / TAUX;
            bool vit = true;
            for (int i = 0; i < n && vit; i++) {
                while (v.fraction >= 1 && vit) { vit = suivant(v); v.fraction -= 1; }
                if (!vit) break;
                const float x = float(v.avant) + float(v.apres - v.avant) * float(v.fraction);
                v.g += pg; v.dr += pd;
                m[i * 2] += x * v.g;
                m[i * 2 + 1] += x * v.dr;
                v.fraction += pas;
            }
            v.g = g1; v.dr = d1;
            if (!vit || etat == 2) v.etat.store(0, std::memory_order_release);
        }
        for (Flux& f : flux_) {
            const int servie = f.vue.load(std::memory_order_acquire);         // lu avant tout le reste
            if (f.vider.load(std::memory_order_acquire)) {
                f.joues.store(f.ecrits.load(std::memory_order_acquire), std::memory_order_release);
                f.fraction = 0;
                f.v = 0;
                f.vider.store(false, std::memory_order_release);
            }
            if (f.terminee.load(std::memory_order_relaxed) == servie) continue;
            if (gele && f.ampli <= 0) continue;
            const float da = ((gele ? 0.f : 1.f) - f.ampli) / float(n);
            uint32_t j = f.joues.load(std::memory_order_relaxed);
            const uint32_t e = f.ecrits.load(std::memory_order_acquire);
            const bool fini = f.fini.load(std::memory_order_acquire);
            const float cible = f.cible.load(), but = std::max(0.f, cible), dv = f.vitesse.load() / TAUX;
            const double pas = double(f.taux.load() * f.hauteur.load()) / TAUX;
            const float reglage = (&f == &flux_[MUSIQUE] ? musique : effets).load();
            bool vide = false;
            for (int i = 0; i < n; i++) {
                if (e - j < 2) { vide = true; break; }
                const uint32_t a = j & (Flux::RESERVE - 1), b = (j + 1) & (Flux::RESERVE - 1);
                f.v = f.v < but ? std::min(but, f.v + dv) : std::max(but, f.v - dv);
                const float w = float(f.fraction);
                f.ampli += da;
                m[i * 2] += (float(f.r[0][a]) + float(f.r[0][b] - f.r[0][a]) * w) * f.v * f.ampli * reglage;
                m[i * 2 + 1] += (float(f.r[1][a]) + float(f.r[1][b] - f.r[1][a]) * w) * f.v * f.ampli * reglage;
                f.fraction += pas;
                const uint32_t k = std::min(uint32_t(f.fraction), e - j - 1);
                j += k;
                f.fraction -= double(k);
            }
            f.ampli = gele ? 0 : 1;
            f.joues.store(j, std::memory_order_release);
            if (vide && !fini && f.v > 0) manques.fetch_add(1);
            if ((vide && fini) || (cible < 0 && f.v <= 0)) f.terminee.store(servie, std::memory_order_release);
        }
        const float general_v = general.load();
        for (int i = 0; i < n * 2; i++) {
            float x = m[i] * general_v / 32768;
            if (x > 0.7f) x = 0.7f + 0.3f * std::tanh((x - 0.7f) / 0.3f);          // limite douce
            else if (x < -0.7f) x = -0.7f - 0.3f * std::tanh((-x - 0.7f) / 0.3f);
            sortie[fait * 2 + i] = int16_t(std::lrintf(x * 32767));
        }
    }
}

}  // namespace sm2
