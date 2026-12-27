#include "partie.hpp"
#include "monde.hpp"
#include <algorithm>
#include <cstdio>

namespace sm2 {

namespace {
constexpr uint32_t MARQUE = 0x56324D53, VERSION = 1;           // « SM2V »
constexpr uint32_t MARQUE_CONTENU = 0x31504D53;                // « SMP1 », celle de Monde::garder
constexpr size_t ENTETE = 0x60, GRAND = 8 * 1024 * 1024;
constexpr size_t LISTE_TACHES = 0xD88;                         // variable de la partie (notes/histoire.md)

uint32_t crc(uint32_t c, const uint8_t* p, size_t n) {
    static uint32_t table[256];
    if (!table[1]) for (uint32_t i = 0; i < 256; i++) {
        uint32_t x = i;
        for (int k = 0; k < 8; k++) x = x & 1 ? 0xEDB88320u ^ (x >> 1) : x >> 1;
        table[i] = x;
    }
    c = ~c;
    while (n--) c = table[(c ^ *p++) & 255] ^ (c >> 8);
    return ~c;
}

template <class T> void poser(Octets& o, size_t p, T v) { std::memcpy(&o[p], &v, sizeof v); }

// 0 : pas de fichier ; 1 : lu ; -1 : présent mais illisible.
int ouvrir(const std::string& chemin, Octets& o) {
    FILE* f = std::fopen(chemin.c_str(), "rb");
    if (!f) return 0;
    o.clear();
    uint8_t bloc[4096];
    for (size_t n; (n = std::fread(bloc, 1, sizeof bloc, f)) > 0 && o.size() <= GRAND;) o.insert(o.end(), bloc, bloc + n);
    const bool ok = !std::ferror(f) && o.size() <= GRAND;
    std::fclose(f);
    return ok ? 1 : -1;
}

bool comprendre(const Octets& o, EntetePartie& e) {
    const Vue v(o);
    if (v.u32(0) != MARQUE || v.u32(4) != VERSION || v.u32(8) != ENTETE || !v.contient(ENTETE, v.u32(12)) || o.size() != ENTETE + v.u32(12)) return false;
    Octets tete(o.begin(), o.begin() + long(ENTETE));
    poser<uint32_t>(tete, 16, 0);
    if (crc(crc(0, tete.data(), ENTETE), o.data() + ENTETE, o.size() - ENTETE) != v.u32(16)) return false;
    e.etat = EntetePartie::PRETE;
    e.numero = v.u32(20);
    e.points = v.lire<int32_t>(24); e.chapitre = v.lire<int32_t>(28);
    e.temps = v.lire<double>(32); e.date = v.lire<int64_t>(40);
    e.heure = v.f32(48); e.pose = v.u32(52) != 0;
    e.ou = {v.f32(56), v.f32(60), v.f32(64)}; e.cap = v.f32(68);
    for (size_t i = 72; i < 72 + 16 && o[i] >= 32 && o[i] < 127; i++) e.nom += char(o[i]);      // rien avant la 00.18
    const float p = e.ou.x + e.ou.y + e.ou.z + e.cap;
    if (!(std::fabs(p) < 1e6f)) e.pose = false;
    if (!(e.heure >= 0 && e.heure <= 24)) e.heure = 12;
    if (!(e.temps >= 0 && e.temps < 1e9)) e.temps = 0;
    return true;
}

bool contenu_valable(Vue v) {
    if (v.u32(0) != MARQUE_CONTENU || v.n < 16 || v.u32(4) != v.n - 16) return false;
    uint32_t s = 0;
    for (size_t i = 16; i < v.n; i++) s = s * 31 + v.d[i];
    return s == v.u32(12);
}
}  // namespace

std::string Sauvegardes::chemin(int k) const { return dossier_ + (k == AUTO ? "partie_auto.sav" : "partie_" + std::to_string(k) + ".sav"); }

bool Sauvegardes::charger(int k, EntetePartie& e, Octets& contenu) const {
    if (k < 0 || k >= NOMBRE) return false;
    bool vu = false;
    // Le « .neuf » ne reste que si la console s'est éteinte entre l'effacement de l'ancien fichier et le renommage.
    for (const std::string& c : {chemin(k), chemin(k) + ".neuf"}) {
        Octets o;
        EntetePartie lue;
        const int r = ouvrir(c, o);
        vu = vu || r != 0;
        if (r != 1 || !comprendre(o, lue)) continue;
        e = lue;
        contenu.assign(o.begin() + long(ENTETE), o.end());
        return true;
    }
    e = EntetePartie();
    e.etat = vu ? EntetePartie::ABIMEE : EntetePartie::VIDE;
    return false;
}

void Sauvegardes::relire() {
    Octets c;
    for (int k = 0; k < NOMBRE; k++) charger(k, entetes_[k], c);
    if (derniere() >= 0) return;
    for (const char* nom : {"partie.bin", "partie.bin.neuf"}) {
        Octets o;
        if (ouvrir(dossier_ + nom, o) != 1 || !contenu_valable(o)) continue;
        EntetePartie e;
        e.points = Vue(o).lire<int32_t>(8);
        if (garder(AUTO, e, o)) return;
    }
}

int Sauvegardes::derniere() const {
    int m = -1;
    for (int k = 0; k < NOMBRE; k++)
        if (entetes_[k].etat == EntetePartie::PRETE && (m < 0 || entetes_[k].numero > entetes_[m].numero)) m = k;
    return m;
}

bool Sauvegardes::garder(int k, EntetePartie e, const Octets& contenu) {
    if (k < 0 || k >= NOMBRE || contenu.size() > GRAND) return false;
    e.etat = EntetePartie::PRETE;
    e.numero = 1;
    for (const EntetePartie& x : entetes_) if (x.etat == EntetePartie::PRETE) e.numero = std::max(e.numero, x.numero + 1);
    Octets o(ENTETE);
    poser(o, 0, MARQUE); poser(o, 4, VERSION); poser(o, 8, uint32_t(ENTETE)); poser(o, 12, uint32_t(contenu.size()));
    poser(o, 20, e.numero); poser(o, 24, int32_t(e.points)); poser(o, 28, int32_t(e.chapitre)); poser(o, 32, e.temps); poser(o, 40, e.date);
    poser(o, 48, e.heure); poser(o, 52, uint32_t(e.pose)); poser(o, 56, e.ou.x); poser(o, 60, e.ou.y); poser(o, 64, e.ou.z); poser(o, 68, e.cap);
    for (size_t i = 0; i < e.nom.size() && i < 15; i++) o[72 + i] = uint8_t(e.nom[i]);
    poser(o, 16, crc(crc(0, o.data(), ENTETE), contenu.data(), contenu.size()));
    const std::string c = chemin(k), neuf = c + ".neuf";
    FILE* f = std::fopen(neuf.c_str(), "wb");
    if (!f) { erreur_ = "écriture refusée : " + neuf; return false; }
    bool ok = std::fwrite(o.data(), 1, o.size(), f) == o.size() && std::fwrite(contenu.data(), 1, contenu.size(), f) == contenu.size();
    ok = !std::fflush(f) && ok;
    ok = !std::fclose(f) && ok;
    // Relue avant de remplacer l'ancienne : une carte pleine ou fatiguée ne doit rien faire perdre.
    Octets relue;
    EntetePartie verif;
    ok = ok && ouvrir(neuf, relue) == 1 && comprendre(relue, verif);
    if (!ok) { std::remove(neuf.c_str()); erreur_ = "écriture incomplète : " + neuf; return false; }
    std::remove(c.c_str());
    if (std::rename(neuf.c_str(), c.c_str())) { erreur_ = "renommage refusé : " + c; return false; }
    entetes_[k] = e;
    return true;
}

bool Sauvegardes::effacer(int k) {
    if (k < 0 || k >= NOMBRE) return false;
    std::remove((chemin(k) + ".neuf").c_str());
    std::remove(chemin(k).c_str());
    Octets o;
    if (ouvrir(chemin(k), o) || ouvrir(chemin(k) + ".neuf", o)) return false;
    entetes_[k] = EntetePartie();
    return true;
}

Octets emballer(Monde& m) {
    const Octets& v = m.machine.partage(1);
    Octets o(16);
    uint32_t s = 0;
    for (uint8_t x : v) s = s * 31 + x;
    poser(o, 0, MARQUE_CONTENU); poser(o, 4, uint32_t(v.size())); poser(o, 8, int32_t(m.points)); poser(o, 12, s);
    o.insert(o.end(), v.begin(), v.end());
    return o;
}

bool deballer(Monde& m, Vue v) {
    Octets& ici = m.machine.partage(1);
    if (!contenu_valable(v) || v.n - 16 != ici.size()) return false;
    std::copy(v.d + 16, v.d + v.n, ici.begin());
    m.points = v.lire<int32_t>(8);
    return true;
}

int chapitre(Monde& m) {
    const Vue v(m.machine.partage(1));
    if (!v.contient(LISTE_TACHES, 4)) return 0;
    const float n = v.f32(LISTE_TACHES);
    return n >= 0 && n <= 16 && n == std::floor(n) ? int(n) + 1 : 0;
}

}  // namespace sm2
